#include "Hud.h"

#include <glad/glad.h>

#include <algorithm>
#include <cstddef>
#include <cmath>

#include "FontBits.h"
#include "Level.h"
#include "Shader.h"

Hud::~Hud() { shutdown(); }

bool Hud::init(const std::string& shaderDir) {
    shader = new Shader((shaderDir + "/hud.vert").c_str(), (shaderDir + "/hud.frag").c_str());
    if (shader->ID == 0) return false;  // link failure would have printed the reason

    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, 0, nullptr, GL_STREAM_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vtx), (void*)offsetof(Vtx, pos));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(Vtx), (void*)offsetof(Vtx, uv));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, sizeof(Vtx), (void*)offsetof(Vtx, col));
    glBindVertexArray(0);
    return true;
}

void Hud::shutdown() {
    if (vbo) { glDeleteBuffers(1, &vbo); vbo = 0; }
    if (vao) { glDeleteVertexArrays(1, &vao); vao = 0; }
    delete shader;
    shader = nullptr;
}

void Hud::begin(int w, int h) {
    screenW = w;
    screenH = h;
    verts.clear();
    vignette.clear();
}

void Hud::addQuad(const glm::vec2& a, const glm::vec2& b, const glm::vec2& c,
                  const glm::vec2& d, const glm::vec4& col) {
    Vtx v;
    v.col = col;
    v.uv = {0.0f, 0.0f};
    v.pos = a; verts.push_back(v);
    v.pos = b; verts.push_back(v);
    v.pos = c; verts.push_back(v);
    v.pos = a; verts.push_back(v);
    v.pos = c; verts.push_back(v);
    v.pos = d; verts.push_back(v);
}

void Hud::addRect(float x, float y, float w, float h, const glm::vec4& c) {
    addQuad({x, y}, {x + w, y}, {x + w, y + h}, {x, y + h}, c);
}

void Hud::addLine(const glm::vec2& a, const glm::vec2& b, float thickness,
                  const glm::vec4& col) {
    glm::vec2 d = b - a;
    float len = glm::length(d);
    if (len < 1e-4f) return;
    d /= len;
    glm::vec2 n(-d.y * thickness * 0.5f, d.x * thickness * 0.5f);
    addQuad(a + n, b + n, b - n, a - n, col);
}

float Hud::textWidth(float scale, const std::string& text) const {
    return (float)text.size() * fontbits::CELL_W * scale;
}

void Hud::addText(float x, float y, float scale, const glm::vec4& col,
                  const std::string& text) {
    float cx = x;
    for (char raw : text) {
        int code = (unsigned char)raw;
        if (code < fontbits::FIRST || code >= fontbits::FIRST + fontbits::COUNT) {
            cx += fontbits::CELL_W * scale;
            continue;
        }
        const unsigned short* glyph = fontbits::GLYPHS[code - fontbits::FIRST];
        for (int row = 0; row < fontbits::CELL_H; ++row) {
            unsigned short bits = glyph[row];
            if (!bits) continue;
            // merge horizontal runs into single quads
            int runStart = -1;
            for (int c = 0; c <= fontbits::CELL_W; ++c) {
                bool on = (c < fontbits::CELL_W) &&
                          ((bits >> (fontbits::CELL_W - 1 - c)) & 1);
                if (on && runStart < 0) runStart = c;
                if (!on && runStart >= 0) {
                    addRect(cx + runStart * scale, y + row * scale,
                            (float)(c - runStart) * scale, scale, col);
                    runStart = -1;
                }
            }
        }
        cx += fontbits::CELL_W * scale;
    }
}

void Hud::addMinimap(const Level& lv, const glm::vec3& playerPos, float yaw, int sw) {
    const float box = 232.0f;
    const float margin = 18.0f;
    const float x0 = (float)sw - box - margin;
    const float y0 = margin;

    // panel background + frame
    addRect(x0, y0, box, box, {0.015f, 0.016f, 0.014f, 0.62f});
    glm::vec4 frame(0.78f, 0.75f, 0.58f, 0.75f);
    addRect(x0, y0, box, 2.0f, frame);
    addRect(x0, y0 + box - 2.0f, box, 2.0f, frame);
    addRect(x0, y0, 2.0f, box, frame);
    addRect(x0 + box - 2.0f, y0, 2.0f, box, frame);

    const float pad = 12.0f;
    const float area = box - 2.0f * pad;
    const float minX = -Level::HALF;
    const float span = (float)(lv.N - 1) * Level::P + 2.0f * Level::HALF;
    const float s = area / span;
    auto map = [&](float wx, float wz) {
        return glm::vec2(x0 + pad + (wx - minX) * s, y0 + pad + (wz - minX) * s);
    };

    // floor plan
    glm::vec4 roomCol(0.86f, 0.82f, 0.58f, 0.50f);
    glm::vec4 connCol(0.86f, 0.82f, 0.58f, 0.36f);
    for (int j = 0; j < lv.N; ++j) {
        for (int i = 0; i < lv.N; ++i) {
            const Level::Cell& c = lv.at(i, j);
            glm::vec2 a = map((float)i * Level::P - Level::HALF,
                              (float)j * Level::P - Level::HALF);
            addRect(a.x, a.y, 2.0f * Level::HALF * s, 2.0f * Level::HALF * s, roomCol);
            if (c.conn[0]) {
                glm::vec2 b = map((float)i * Level::P + Level::HALF,
                                  (float)j * Level::P - Level::HALF);
                addRect(b.x, b.y, (Level::P - 2.0f * Level::HALF) * s,
                        2.0f * Level::HALF * s, connCol);
            }
            if (c.conn[1]) {
                glm::vec2 b = map((float)i * Level::P - Level::HALF,
                                  (float)j * Level::P + Level::HALF);
                addRect(b.x, b.y, 2.0f * Level::HALF * s,
                        (Level::P - 2.0f * Level::HALF) * s, connCol);
            }
        }
    }

    // lamps
    for (const auto& p : lv.panels) {
        glm::vec2 m = map(p.x, p.z);
        addRect(m.x - 1.5f, m.y - 1.5f, 3.0f, 3.0f, {1.0f, 0.95f, 0.62f, 0.95f});
    }

    // player: dot + facing tick
    glm::vec2 pm = map(playerPos.x, playerPos.z);
    float rad = glm::radians(yaw);
    glm::vec2 dir(std::cos(rad), std::sin(rad));
    addLine(pm, pm + dir * 13.0f, 2.5f, {1.0f, 0.30f, 0.25f, 1.0f});
    addRect(pm.x - 2.5f, pm.y - 2.5f, 5.0f, 5.0f, {1.0f, 0.42f, 0.34f, 1.0f});

    // label
    addText(x0 + 12.0f, y0 + box - 34.0f, 0.62f, {0.82f, 0.80f, 0.66f, 0.85f}, "LEVEL 0  MAP");
}

void Hud::addVignette() {
    Vtx v;
    v.col = glm::vec4(1.0f);
    v.pos = {0.0f, 0.0f}; v.uv = {0.0f, 0.0f}; vignette.push_back(v);
    v.pos = {(float)screenW, 0.0f}; v.uv = {1.0f, 0.0f}; vignette.push_back(v);
    v.pos = {(float)screenW, (float)screenH}; v.uv = {1.0f, 1.0f}; vignette.push_back(v);
    v.pos = {0.0f, 0.0f}; v.uv = {0.0f, 0.0f}; vignette.push_back(v);
    v.pos = {(float)screenW, (float)screenH}; v.uv = {1.0f, 1.0f}; vignette.push_back(v);
    v.pos = {0.0f, (float)screenH}; v.uv = {0.0f, 1.0f}; vignette.push_back(v);
}

void Hud::flush(const std::vector<Vtx>& data, int mode, float strength) {
    if (data.empty()) return;
    shader->use();
    shader->setVec2("uScreen", (float)screenW, (float)screenH);
    shader->setInt("uMode", mode);
    shader->setFloat("uStrength", strength);

    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(data.size() * sizeof(Vtx)), data.data(),
                 GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)data.size());
    glBindVertexArray(0);
}

void Hud::end() {
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    flush(vignette, 1, 0.55f);   // vignette first, so the read-out stays readable
    flush(verts, 0, 1.0f);
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
}
