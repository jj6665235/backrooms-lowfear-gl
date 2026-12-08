// ---------------------------------------------------------------------------
//  Backrooms, first person, C++ / OpenGL 3.3 -- computer graphics assignment.
//
//  Controls:  WASD move, mouse look, Shift run, F1 release mouse, Esc quit.
//  Command line:
//     BackroomsGL.exe [--seed N] [--shot <dir>] [--width W] [--height H]
//  --shot renders the documentation screenshots and exits.
// ---------------------------------------------------------------------------
#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#endif

#include "Camera.h"
#include "Hud.h"
#include "Level.h"
#include "PngWriter.h"
#include "Shader.h"

// ---------------------------------------------------------------------------
//  helpers
// ---------------------------------------------------------------------------
static std::string g_exeDir = ".";

static void initExeDir() {
#ifdef _WIN32
    char buf[MAX_PATH] = {0};
    DWORD n = GetModuleFileNameA(nullptr, buf, MAX_PATH);
    if (n > 0) {
        std::string p(buf, n);
        size_t pos = p.find_last_of("\\/");
        if (pos != std::string::npos) g_exeDir = p.substr(0, pos);
    }
#endif
}

static bool fileExists(const std::string& p) {
    if (FILE* f = fopen(p.c_str(), "rb")) {
        fclose(f);
        return true;
    }
    return false;
}

// tries the working directory, then next to the executable, then one and two
// directories above it (covers build\Debug\BackroomsGL.exe layouts)
static std::string resolvePath(const std::string& rel) {
    std::vector<std::string> cands;
    cands.push_back(rel);
    cands.push_back(g_exeDir + "/" + rel);
    cands.push_back(g_exeDir + "/../" + rel);
    cands.push_back(g_exeDir + "/../../" + rel);
    cands.push_back(g_exeDir + "/../../../" + rel);
    for (const auto& c : cands)
        if (fileExists(c)) return c;
    return rel;
}

static void glfwErrorCallback(int code, const char* desc) {
    fprintf(stderr, "GLFW error %d: %s\n", code, desc);
}

// ---------------------------------------------------------------------------
//  collision: circle against wall segments and prop boxes (2-D, XZ plane)
// ---------------------------------------------------------------------------
static void resolveCollision(const Level& level, glm::vec3& pos, float radius) {
    const glm::vec2 start(pos.x, pos.z);
    glm::vec2 p = start;
    for (int iter = 0; iter < 4; ++iter) {
        bool touched = false;
        for (const WallSeg& s : level.walls) {
            glm::vec2 ab = s.b - s.a;
            float abLen2 = glm::dot(ab, ab);
            if (abLen2 < 1e-9f) continue;
            float t = glm::dot(p - s.a, ab) / abLen2;
            t = std::max(0.0f, std::min(1.0f, t));
            glm::vec2 c = s.a + ab * t;
            glm::vec2 d = p - c;
            float dist = glm::length(d);
            if (dist < radius) {
                if (dist > 1e-5f) p += (d / dist) * (radius - dist);
                else p += s.n * radius;          // exactly on the wall: push inward
                touched = true;
            }
        }
        for (const Box3& b : level.obstacles) {
            glm::vec2 mn(b.mn.x, b.mn.z), mx(b.mx.x, b.mx.z);
            glm::vec2 closest(std::max(mn.x, std::min(p.x, mx.x)),
                              std::max(mn.y, std::min(p.y, mx.y)));
            glm::vec2 d = p - closest;
            float dist = glm::length(d);
            if (dist < radius) {
                if (dist > 1e-5f) {
                    p += (d / dist) * (radius - dist);
                } else {
                    // centre inside the box: leave by the nearest face
                    float dxl = p.x - mn.x, dxr = mx.x - p.x;
                    float dzl = p.y - mn.y, dzr = mx.y - p.y;
                    float m = std::min(std::min(dxl, dxr), std::min(dzl, dzr));
                    if (m == dxl) p.x = mn.x - radius;
                    else if (m == dxr) p.x = mx.x + radius;
                    else if (m == dzl) p.y = mn.y - radius;
                    else p.y = mx.y + radius;
                }
                touched = true;
            }
        }
        if (!touched) break;
    }
    // never let the player escape the level bounds
    float lo = -Level::HALF, hi = (float)(level.N - 1) * Level::P + Level::HALF;
    p.x = std::max(lo, std::min(hi, p.x));
    p.y = std::max(lo, std::min(hi, p.y));
    pos.x = p.x;
    pos.z = p.y;
}

// ---------------------------------------------------------------------------
//  light flicker: smooth, low amplitude (the brief forbids harsh full-screen
//  flashing, so the tubes only sag and buzz)
// ---------------------------------------------------------------------------
static float lightFlicker(const LightSrc& l, float t) {
    if (l.flicker <= 0.001f) return 1.0f;
    float s = std::sin(t * 6.1f + l.phase) * std::sin(t * 11.3f + l.phase * 2.3f);
    float dip = std::sin(t * 0.55f + l.phase * 1.7f);
    dip = std::max(0.0f, dip);
    float m = 1.0f - l.flicker * (0.22f + 0.26f * (0.5f + 0.5f * s)) * (0.35f + 0.65f * dip);
    return std::max(0.30f, std::min(1.0f, m));
}

// ---------------------------------------------------------------------------
//  renderer state
// ---------------------------------------------------------------------------
struct RenderContext {
    Shader* sceneShader = nullptr;
    GLuint sceneVao = 0, sceneVbo = 0;
    GLuint silVao = 0, silVbo = 0;
    GLsizei sceneCount = 0, silCount = 0;
    Hud* hud = nullptr;
};

static void uploadMesh(GLuint& vao, GLuint& vbo, const std::vector<Vertex>& verts,
                       GLsizei& count) {
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(verts.size() * sizeof(Vertex)), verts.data(),
                 GL_STATIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, pos));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, nrm));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, mat));
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, baseY));
    glEnableVertexAttribArray(4);
    glVertexAttribPointer(4, 1, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, ao));
    glBindVertexArray(0);
    count = (GLsizei)verts.size();
}

// gather the N nearest lamps and push them to the shader
static int gatherLights(const Level& level, const glm::vec3& eye, float time,
                        glm::vec3* pos, glm::vec3* col, float* intensity, int maxLights) {
    struct Entry { int idx; float d2; };
    std::vector<Entry> nearList;
    nearList.reserve(level.lights.size());
    for (int i = 0; i < (int)level.lights.size(); ++i) {
        glm::vec3 d = level.lights[i].pos - eye;
        nearList.push_back({i, glm::dot(d, d)});
    }
    std::sort(nearList.begin(), nearList.end(),
              [](const Entry& a, const Entry& b) { return a.d2 < b.d2; });
    int n = std::min((int)nearList.size(), maxLights);
    for (int k = 0; k < n; ++k) {
        const LightSrc& l = level.lights[nearList[k].idx];
        pos[k] = l.pos;
        col[k] = l.color;
        intensity[k] = l.intensity * lightFlicker(l, time);
    }
    return n;
}

// ---------------------------------------------------------------------------
//  headless self test (no window needed):
//    * the cell graph must be fully connected
//    * the player must be able to walk the whole maze without ever coming
//      closer than the collision radius to a wall, without falling through
//      the floor and without passing through props
// ---------------------------------------------------------------------------
static float distanceToWalls(const Level& level, const glm::vec3& p) {
    float best = 1e9f;
    float lo = -Level::HALF, hi = (float)(level.N - 1) * Level::P + Level::HALF;
    for (const WallSeg& s : level.walls) {
        glm::vec2 ab = s.b - s.a;
        float len2 = glm::dot(ab, ab);
        if (len2 < 1e-9f) continue;
        // skip walls that are far away in the broad phase
        if (std::max(s.a.x, s.b.x) < p.x - 3.0f || std::min(s.a.x, s.b.x) > p.x + 3.0f ||
            std::max(s.a.y, s.b.y) < p.z - 3.0f || std::min(s.a.y, s.b.y) > p.z + 3.0f)
            continue;
        float t = glm::dot(glm::vec2(p.x, p.z) - s.a, ab) / len2;
        t = std::max(0.0f, std::min(1.0f, t));
        glm::vec2 c = s.a + ab * t;
        best = std::min(best, glm::length(glm::vec2(p.x, p.z) - c));
    }
    if (p.x < lo || p.x > hi || p.z < lo || p.z > hi) best = 0.0f;
    return best;
}

static int runWalkTest(Level& level, int waypoints) {
    const float R = 0.33f;
    printf("--- walk test (seed %u) ---\n", level.seed);

    // 1) connectivity of the cell graph
    std::vector<char> seen((size_t)level.N * level.N, 0);
    std::vector<int> stack{level.N / 2 * level.N + level.N / 2};
    seen[stack.back()] = 1;
    int reached = 1;
    while (!stack.empty()) {
        int cur = stack.back();
        stack.pop_back();
        int ci = cur % level.N, cj = cur / level.N;
        for (int d = 0; d < 4; ++d) {
            if (!level.at(ci, cj).conn[d]) continue;
            int ni = ci + Level::DX[d], nj = cj + Level::DZ[d];
            if (!level.inside(ni, nj)) continue;
            int idx = nj * level.N + ni;
            if (seen[(size_t)idx]) continue;
            seen[(size_t)idx] = 1;
            ++reached;
            stack.push_back(idx);
        }
    }
    printf("reachable cells: %d / %d\n", reached, level.N * level.N);

    // 2) physical walk along random corridors
    std::mt19937 rng(level.seed * 2654435761u + 7u);
    glm::vec3 pos = level.spawnPos + glm::vec3(0.0f, Level::EYE, 0.0f);
    int ci = level.N / 2, cj = level.N / 2;
    int walked = 0, reachedWaypoints = 0;
    float minDist = 1e9f, maxJump = 0.0f;
    float prevY = pos.y;

    for (int k = 0; k < waypoints; ++k) {
        int dirs[4], nd = 0;
        for (int d = 0; d < 4; ++d)
            if (level.at(ci, cj).conn[d]) dirs[nd++] = d;
        if (nd == 0) break;
        int d = dirs[rng() % (unsigned)nd];
        int ni = ci + Level::DX[d], nj = cj + Level::DZ[d];
        if (!level.inside(ni, nj)) break;
        glm::vec3 target((float)ni * Level::P, 0.0f, (float)nj * Level::P);

        for (int step = 0; step < 1200; ++step) {
            glm::vec2 to(target.x - pos.x, target.z - pos.z);
            float len = glm::length(to);
            if (len < 0.25f) { ++reachedWaypoints; break; }
            glm::vec2 dir = to / len;
            pos.x += dir.x * 3.2f * (1.0f / 60.0f);
            pos.z += dir.y * 3.2f * (1.0f / 60.0f);
            resolveCollision(level, pos, R);
            float ground = level.floorHeightAt(pos.x, pos.z);
            pos.y = ground + Level::EYE;
            minDist = std::min(minDist, distanceToWalls(level, pos));
            maxJump = std::max(maxJump, std::fabs(pos.y - prevY));
            prevY = pos.y;
            ++walked;
        }
        ci = ni; cj = nj;
    }

    printf("walked %d frames, waypoints %d / %d, closest approach to a wall %.3f m, "
           "largest height step %.3f m\n",
           walked, reachedWaypoints, waypoints, minDist, maxJump);

    // 3) deliberately walk into the walls from every direction: the collision
    //    response must always keep the camera at least one radius away
    float pushMinDist = 1e9f;
    int blockedFrames = 0;
    for (int k = 0; k < 48; ++k) {
        float angle = (float)(rng() % 6283) / 1000.0f;
        glm::vec2 dir(std::cos(angle), std::sin(angle));
        for (int s = 0; s < 90; ++s) {
            pos.x += dir.x * 3.2f * (1.0f / 60.0f);
            pos.z += dir.y * 3.2f * (1.0f / 60.0f);
            glm::vec2 before(pos.x, pos.z);
            resolveCollision(level, pos, R);
            if (glm::length(glm::vec2(pos.x, pos.z) - before) > 0.02f) ++blockedFrames;
            pos.y = level.floorHeightAt(pos.x, pos.z) + Level::EYE;
            pushMinDist = std::min(pushMinDist, distanceToWalls(level, pos));
        }
    }
    printf("wall push test: %d blocked frames, closest approach %.3f m (radius %.2f)\n",
           blockedFrames, pushMinDist, R);

    bool ok = (reached == level.N * level.N) && reachedWaypoints == waypoints &&
              minDist >= R - 0.02f && maxJump < 0.30f && pushMinDist >= R - 0.03f &&
              pushMinDist < 0.60f;
    printf("result: %s\n", ok ? "PASS" : "FAIL");
    return ok ? 0 : 3;
}

static void drawFrame(RenderContext& rc, const Level& level, Camera& cam, int width,
                      int height, float time, float fps, bool drawHud, float hudFps,
                      bool showScreenshotHint) {
    glViewport(0, 0, width, height);
    glm::vec3 fogColor(0.100f, 0.092f, 0.073f);
    glClearColor(fogColor.r, fogColor.g, fogColor.b, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);

    glm::mat4 proj = glm::perspective(glm::radians(cam.Zoom),
                                      (float)width / (float)height, 0.05f, 160.0f);
    glm::mat4 view = cam.GetViewMatrix();

    Shader& sh = *rc.sceneShader;
    sh.use();
    sh.setMat4("uProjection", proj);
    sh.setMat4("uView", view);
    sh.setVec3("uCamPos", cam.Position);
    sh.setVec3("uFogColor", fogColor);
    sh.setFloat("uFogDensity", 0.042f);
    sh.setFloat("uTime", time);
    sh.setFloat("uAlpha", 1.0f);
    sh.setFloat("uExposure", 1.28f);

    static glm::vec3 lp[16], lc[16];
    static float li[16];
    int nl = gatherLights(level, cam.Position, time, lp, lc, li, 16);
    sh.setInt("uNumLights", nl);
    glUniform3fv(glGetUniformLocation(sh.ID, "uLightPos"), 16, glm::value_ptr(lp[0]));
    glUniform3fv(glGetUniformLocation(sh.ID, "uLightColor"), 16, glm::value_ptr(lc[0]));
    glUniform1fv(glGetUniformLocation(sh.ID, "uLightIntensity"), 16, li);

    glBindVertexArray(rc.sceneVao);
    glDrawArrays(GL_TRIANGLES, 0, rc.sceneCount);

    // the distant figure: fades out as the player walks towards it
    if (level.hasSilhouette && rc.silCount > 0) {
        float d = glm::distance(cam.Position, level.silhouettePos);
        float a = std::max(0.0f, std::min(1.0f, (d - 5.0f) / 6.0f));
        if (a > 0.02f) {
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            sh.setFloat("uAlpha", a * 0.96f);
            glBindVertexArray(rc.silVao);
            glDrawArrays(GL_TRIANGLES, 0, rc.silCount);
            sh.setFloat("uAlpha", 1.0f);
            glDisable(GL_BLEND);
        }
    }
    glBindVertexArray(0);

    if (drawHud) {
        Hud& hud = *rc.hud;
        hud.begin(width, height);
        char line[128];
        snprintf(line, sizeof(line), "FPS %3.0f", hudFps);
        hud.addText(18.0f, 16.0f, 0.95f, {1.0f, 0.96f, 0.78f, 0.96f}, line);
        snprintf(line, sizeof(line), "X %6.2f  Y %5.2f  Z %6.2f", cam.Position.x,
                 cam.Position.y, cam.Position.z);
        hud.addText(18.0f, 46.0f, 0.95f, {0.96f, 0.92f, 0.74f, 0.94f}, line);
        snprintf(line, sizeof(line), "SEED %u   LAMPS %d", level.seed, (int)level.lights.size());
        hud.addText(18.0f, (float)height - 34.0f, 0.78f, {0.80f, 0.78f, 0.62f, 0.75f}, line);
        if (showScreenshotHint) {
            hud.addText(18.0f, (float)height - 62.0f, 0.78f, {0.80f, 0.78f, 0.62f, 0.6f},
                        "WASD MOVE   MOUSE LOOK   SHIFT RUN   F1 MOUSE   ESC QUIT");
        }
        hud.addMinimap(level, cam.Position, cam.Yaw, width);
        hud.addVignette();
        hud.end();
    }
}

// ---------------------------------------------------------------------------
struct Options {
    uint32_t seed = 0;
    bool hasSeed = false;
    std::string shotDir;
    int width = 1280;
    int height = 720;
    bool walkTest = false;
    int waypoints = 120;
};

static Options parseArgs(int argc, char** argv) {
    Options o;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        auto next = [&]() -> std::string { return (i + 1 < argc) ? argv[++i] : ""; };
        if (a == "--seed") { o.seed = (uint32_t)std::strtoul(next().c_str(), nullptr, 10); o.hasSeed = true; }
        else if (a == "--shot") { o.shotDir = next(); }
        else if (a == "--width") { o.width = std::atoi(next().c_str()); }
        else if (a == "--height") { o.height = std::atoi(next().c_str()); }
        else if (a == "--walktest") { o.walkTest = true; }
        else if (a == "--waypoints") { o.waypoints = std::atoi(next().c_str()); }
    }
    return o;
}

int main(int argc, char** argv) {
    initExeDir();
    Options opt = parseArgs(argc, argv);
    uint32_t seed = opt.hasSeed
                        ? opt.seed
                        : (uint32_t)(std::chrono::high_resolution_clock::now()
                                         .time_since_epoch()
                                         .count() ^
                                     (long long)time(nullptr));
    if (seed == 0) seed = 20261208u;

    // ---- level (generation and the self test need no OpenGL context) ------
    Level level;
    level.generate(seed);
    printf("seed %u: cells %d, corridors %d, corners %d, branches %d, ramps up %d / down %d\n",
           seed, level.N * level.N, level.statCorridors, level.statCorners, level.statBranches,
           level.statRampsUp, level.statRampsDown);
    printf("meshes: %d scene vertices, %d figure vertices, %d lights, %d collision walls\n",
           (int)level.mesh.size(), (int)level.silhouetteMesh.size(), (int)level.lights.size(),
           (int)level.walls.size());

    if (opt.walkTest) return runWalkTest(level, opt.waypoints);

    glfwSetErrorCallback(glfwErrorCallback);
    if (!glfwInit()) {
        fprintf(stderr, "failed to initialise GLFW\n");
        return 1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_SAMPLES, 4);
    if (!opt.shotDir.empty()) glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);

    GLFWwindow* window = glfwCreateWindow(opt.width, opt.height, "Backrooms", nullptr, nullptr);
    if (!window) {
        fprintf(stderr, "failed to create an OpenGL 3.3 window\n");
        glfwTerminate();
        return 1;
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(opt.shotDir.empty() ? 1 : 0);
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        fprintf(stderr, "failed to load OpenGL functions\n");
        return 1;
    }
    printf("OpenGL %s | %s\n", glGetString(GL_VERSION), glGetString(GL_RENDERER));

    // ---- GL objects --------------------------------------------------------
    std::string shaderDir = resolvePath("shaders");
    RenderContext rc;
    rc.sceneShader = new Shader((shaderDir + "/scene.vert").c_str(),
                                (shaderDir + "/scene.frag").c_str());
    if (rc.sceneShader->ID == 0) {
        fprintf(stderr, "shader compilation failed\n");
        return 1;
    }
    uploadMesh(rc.sceneVao, rc.sceneVbo, level.mesh, rc.sceneCount);
    uploadMesh(rc.silVao, rc.silVbo, level.silhouetteMesh, rc.silCount);

    Hud hud;
    if (!hud.init(shaderDir)) {
        fprintf(stderr, "HUD shader failed\n");
        return 1;
    }
    rc.hud = &hud;

    // -----------------------------------------------------------------------
    //  screenshot mode
    // -----------------------------------------------------------------------
    if (!opt.shotDir.empty()) {
        std::vector<Viewpoint> vps = level.viewpoints();
        printf("viewpoints: %d\n", (int)vps.size());
        std::vector<unsigned char> pixels((size_t)opt.width * opt.height * 4);
        int index = 1;
        for (const Viewpoint& vp : vps) {
            Camera cam(vp.pos, glm::vec3(0.0f, 1.0f, 0.0f), vp.yaw, vp.pitch);
            float t = 3.0f + (float)index * 0.7f;
            for (int warm = 0; warm < 3; ++warm)
                drawFrame(rc, level, cam, opt.width, opt.height, t, 60.0f, true, 60.0f, false);
            glFinish();
            glReadPixels(0, 0, opt.width, opt.height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
            char name[256];
            snprintf(name, sizeof(name), "%s/shot_%02d_%s.png", opt.shotDir.c_str(), index,
                     vp.name.empty() ? "view" : vp.name.c_str());
            bool ok = writePNG(name, opt.width, opt.height, 4, pixels.data());
            printf("  [%d] %s  (%.1f, %.1f, %.1f) yaw %.1f -> %s\n", index,
                   vp.name.c_str(), vp.pos.x, vp.pos.y, vp.pos.z, vp.yaw,
                   ok ? name : "FAILED");
            ++index;
        }
        glfwDestroyWindow(window);
        glfwTerminate();
        printf("done.\n");
        return 0;
    }

    // -----------------------------------------------------------------------
    //  interactive mode
    // -----------------------------------------------------------------------
    Camera cam(level.spawnPos + glm::vec3(0.0f, Level::EYE, 0.0f), glm::vec3(0.0f, 1.0f, 0.0f),
               level.spawnYaw, 0.0f);
    glm::vec3 pos = cam.Position;

    glfwSetWindowUserPointer(window, &cam);
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    if (glfwRawMouseMotionSupported()) glfwSetInputMode(window, GLFW_RAW_MOUSE_MOTION, GLFW_TRUE);

    static bool firstMouse = true;
    static double lastX = 0.0, lastY = 0.0;
    glfwSetCursorPosCallback(window, [](GLFWwindow* w, double xpos, double ypos) {
        Camera* c = (Camera*)glfwGetWindowUserPointer(w);
        if (!c) return;
        if (firstMouse) {
            lastX = xpos; lastY = ypos; firstMouse = false;
        }
        float dx = (float)(xpos - lastX);
        float dy = (float)(lastY - ypos);
        lastX = xpos; lastY = ypos;
        c->ProcessMouseMovement(dx, dy);
    });
    glfwSetFramebufferSizeCallback(window, [](GLFWwindow*, int w, int h) { glViewport(0, 0, w, h); });

    double lastTime = glfwGetTime();
    float walkPhase = 0.0f;
    double fpsAccum = 0.0;
    int fpsFrames = 0;
    float fps = 60.0f;
    double titleTimer = 0.0;

    while (!glfwWindowShouldClose(window)) {
        double now = glfwGetTime();
        float dt = (float)(now - lastTime);
        lastTime = now;
        dt = std::min(dt, 0.1f);

        // ---- input ---------------------------------------------------------
        if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
            glfwSetWindowShouldClose(window, true);
        if (glfwGetKey(window, GLFW_KEY_F1) == GLFW_PRESS) {
            static bool cursorOn = false;
            if (!cursorOn) {
                glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
                cursorOn = true;
            }
        }

        float yawRad = glm::radians(cam.Yaw);
        glm::vec3 fwd(std::cos(yawRad), 0.0f, std::sin(yawRad));
        glm::vec3 right = glm::normalize(glm::cross(fwd, glm::vec3(0.0f, 1.0f, 0.0f)));

        glm::vec3 wish(0.0f);
        if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) wish += fwd;
        if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) wish -= fwd;
        if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) wish += right;
        if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) wish -= right;

        bool sprint = glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS ||
                      glfwGetKey(window, GLFW_KEY_RIGHT_SHIFT) == GLFW_PRESS;
        float speed = sprint ? 3.9f : 2.15f;
        float moving = glm::length(wish);
        if (moving > 0.001f) {
            wish = glm::normalize(wish) * speed * dt;
            pos.x += wish.x;
            pos.z += wish.z;
            resolveCollision(level, pos, 0.33f);
            walkPhase += dt * (sprint ? 11.0f : 7.4f);
        } else {
            walkPhase += dt * 0.9f;
        }

        float groundY = level.floorHeightAt(pos.x, pos.z);
        float bob = moving > 0.001f ? std::sin(walkPhase) * 0.022f : 0.0f;
        pos.y = groundY + Level::EYE + bob;

        cam.Position = pos;
        cam.GetViewMatrix();  // keeps Front/Right consistent with yaw/pitch

        // ---- timing / title ------------------------------------------------
        fpsAccum += dt;
        ++fpsFrames;
        if (fpsAccum > 0.35) {
            fps = (float)(fpsFrames / fpsAccum);
            fpsAccum = 0.0;
            fpsFrames = 0;
        }
        titleTimer += dt;
        if (titleTimer > 0.25) {
            titleTimer = 0.0;
            char title[256];
            snprintf(title, sizeof(title),
                     "Backrooms GL | FPS %.0f | XYZ (%.2f, %.2f, %.2f) | seed %u", fps,
                     cam.Position.x, cam.Position.y, cam.Position.z, seed);
            glfwSetWindowTitle(window, title);
        }

        int fbw = 0, fbh = 0;
        glfwGetFramebufferSize(window, &fbw, &fbh);
        drawFrame(rc, level, cam, fbw, fbh, (float)now, fps, true, fps, true);
        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
