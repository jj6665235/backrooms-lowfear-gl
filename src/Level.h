#pragma once
#include <glm/glm.hpp>
#include <cstdint>
#include <random>
#include <string>
#include <vector>

// ---------------------------------------------------------------------------
//  One interleaved vertex: position, normal, material id, "base" height of the
//  enclosing room (used for base boards / height-relative texturing) and a
//  baked ambient-occlusion term.
// ---------------------------------------------------------------------------
struct Vertex {
    glm::vec3 pos{0.0f, 0.0f, 0.0f};
    glm::vec3 nrm{0.0f, 1.0f, 0.0f};
    float mat = 1.0f;
    float baseY = 0.0f;
    float ao = 1.0f;
};

enum MaterialId {
    MAT_WALL = 1,
    MAT_FLOOR = 2,
    MAT_CEIL = 3,
    MAT_LAMP = 4,
    MAT_DOOR = 5,
    MAT_METAL = 6,
    MAT_EXIT = 7,
    MAT_PAPER = 8,
    MAT_WET = 9,
    MAT_CARDBOARD = 10,
    MAT_SILHOUETTE = 11
};

struct WallSeg {           // 2-D collision segment, normal points into the room
    glm::vec2 a{0.0f}, b{0.0f};
    glm::vec2 n{0.0f};
};

struct Box3 {
    glm::vec3 mn{0.0f}, mx{0.0f};
};

struct LightSrc {
    glm::vec3 pos{0.0f};
    glm::vec3 color{1.0f};
    float intensity = 1.0f;
    float flicker = 0.0f;   // 0 = steady, 1 = badly dying tube
    float phase = 0.0f;
};

struct Viewpoint {
    std::string name;
    glm::vec3 pos{0.0f};    // eye position
    float yaw = -90.0f;
    float pitch = 0.0f;
};

// ---------------------------------------------------------------------------
//  Procedural "Backrooms" level: a random maze of 3.2 m corridors on a 6.4 m
//  grid, with per-cell floor heights so that the layout contains flat areas,
//  uphill ramps and downhill ramps.  Everything is generated from code; there
//  are no meshes, textures or models loaded from disk.
// ---------------------------------------------------------------------------
class Level {
public:
    static constexpr float P = 6.4f;       // cell pitch (m)
    static constexpr float HALF = 1.6f;    // corridor half width (m)
    static constexpr float CEIL_H = 3.0f;  // floor-to-ceiling height (m)
    static constexpr float STEP = 0.9f;    // height of one floor level (m)
    static constexpr float EYE = 1.66f;    // eye height (m)

    // neighbour order: 0=+X(east) 1=+Z(south) 2=-X(west) 3=-Z(north)
    static const int DX[4];
    static const int DZ[4];

    struct Cell {
        int i = 0, j = 0;
        int level = 0;
        float floorY = 0.0f;
        bool conn[4] = {false, false, false, false};
        int connCount = 0;
        bool panel = false;
        bool door = false;
        int doorSide = -1;
        bool exitSign = false;
        bool prop = false;
    };

    int N = 11;
    uint32_t seed = 0;
    std::vector<Cell> cells;
    std::vector<Vertex> mesh;
    std::vector<Vertex> silhouetteMesh;
    std::vector<WallSeg> walls;
    std::vector<Box3> obstacles;
    std::vector<LightSrc> lights;
    std::vector<glm::vec3> panels;

    glm::vec3 spawnPos{0.0f};
    float spawnYaw = -90.0f;
    glm::vec3 silhouettePos{0.0f};
    bool hasSilhouette = false;

    // statistics (used by the console report / documentation)
    int statCorridors = 0;
    int statCorners = 0;
    int statBranches = 0;
    int statRampsUp = 0;
    int statRampsDown = 0;

    void generate(uint32_t seed);

    bool inside(int i, int j) const { return i >= 0 && j >= 0 && i < N && j < N; }
    const Cell& at(int i, int j) const { return cells[j * N + i]; }
    Cell& at(int i, int j) { return cells[j * N + i]; }
    const Cell& atIdx(int idx) const { return cells[idx]; }

    glm::vec3 cellCenter(int i, int j, float dy = 0.0f) const {
        return glm::vec3(i * P, at(i, j).floorY + dy, j * P);
    }
    float floorHeightAt(float x, float z) const;
    float worldSize() const { return N * P; }

    std::vector<Viewpoint> viewpoints() const;

private:
    void buildMaze(std::mt19937& rng);
    void assignLevels(std::mt19937& rng);
    void placeLights(std::mt19937& rng);
    void buildGeometry(std::mt19937& rng);
    void buildSilhouette(std::mt19937& rng);

    void addQuad(std::vector<Vertex>& out, const glm::vec3& p0, const glm::vec3& p1,
                 const glm::vec3& p2, const glm::vec3& p3, const glm::vec3& n, float mat,
                 float baseY, float ao0, float ao1, float ao2, float ao3);
    void addBoxFaces(std::vector<Vertex>& out, const glm::vec3& mn, const glm::vec3& mx,
                     float mat, float baseY, float ao);
    void addWallSeg(const glm::vec2& a, const glm::vec2& b, const glm::vec2& n) {
        WallSeg s; s.a = a; s.b = b; s.n = glm::normalize(n); walls.push_back(s);
    }
    void addCellWall(int i, int j, int d, std::mt19937& rng);
    void addConnector(int i, int j, int d, std::mt19937& rng);
};
