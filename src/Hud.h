#pragma once
#include <glm/glm.hpp>
#include <string>
#include <vector>

class Shader;
class Level;

// ---------------------------------------------------------------------------
//  Two-dimensional overlay: FPS / position read-out, top-right minimap and a
//  soft vignette.  Everything is drawn as coloured triangles with a 12x24
//  bitmap font baked into FontBits.h, so the HUD also shows up in the
//  framebuffer screenshots.
// ---------------------------------------------------------------------------
class Hud {
public:
    struct Vtx {
        glm::vec2 pos;
        glm::vec2 uv;
        glm::vec4 col;
    };

    Hud() = default;
    ~Hud();

    bool init(const std::string& shaderDir);
    void shutdown();

    void begin(int screenW, int screenH);
    void addRect(float x, float y, float w, float h, const glm::vec4& c);
    void addQuad(const glm::vec2& a, const glm::vec2& b, const glm::vec2& c,
                 const glm::vec2& d, const glm::vec4& col);
    void addLine(const glm::vec2& a, const glm::vec2& b, float thickness, const glm::vec4& col);
    void addText(float x, float y, float scale, const glm::vec4& col, const std::string& text);
    float textWidth(float scale, const std::string& text) const;
    void addMinimap(const Level& level, const glm::vec3& playerPos, float yaw, int screenW);
    void addVignette();
    void end();

private:
    void flush(const std::vector<Vtx>& verts, int mode, float strength);

    Shader* shader = nullptr;
    unsigned int vao = 0, vbo = 0;
    std::vector<Vtx> verts;
    std::vector<Vtx> vignette;
    int screenW = 0, screenH = 0;
};
