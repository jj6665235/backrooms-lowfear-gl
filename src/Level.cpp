#include "Level.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <queue>

const int Level::DX[4] = {1, 0, -1, 0};
const int Level::DZ[4] = {0, 1, 0, -1};
static const int OPP[4] = {2, 3, 0, 1};

// ---------------------------------------------------------------------------
//  small helpers
// ---------------------------------------------------------------------------
static inline float frand(std::mt19937& rng) {
    return (float)(rng() & 0x00FFFFFF) / (float)0x01000000;
}
static inline bool chance(std::mt19937& rng, float p) { return frand(rng) < p; }

void Level::addQuad(std::vector<Vertex>& out, const glm::vec3& p0, const glm::vec3& p1,
                    const glm::vec3& p2, const glm::vec3& p3, const glm::vec3& n,
                    float mat, float baseY, float ao0, float ao1, float ao2, float ao3) {
    Vertex v;
    v.nrm = n;
    v.mat = mat;
    v.baseY = baseY;
    v.pos = p0; v.ao = ao0; out.push_back(v);
    v.pos = p1; v.ao = ao1; out.push_back(v);
    v.pos = p2; v.ao = ao2; out.push_back(v);
    v.pos = p0; v.ao = ao0; out.push_back(v);
    v.pos = p2; v.ao = ao2; out.push_back(v);
    v.pos = p3; v.ao = ao3; out.push_back(v);
}

void Level::addBoxFaces(std::vector<Vertex>& out, const glm::vec3& mn, const glm::vec3& mx,
                        float mat, float baseY, float ao) {
    const float x0 = mn.x, y0 = mn.y, z0 = mn.z;
    const float x1 = mx.x, y1 = mx.y, z1 = mx.z;
    // +X
    addQuad(out, {x1, y0, z0}, {x1, y0, z1}, {x1, y1, z1}, {x1, y1, z0}, {1, 0, 0}, mat, baseY, ao, ao, ao, ao);
    // -X
    addQuad(out, {x0, y0, z1}, {x0, y0, z0}, {x0, y1, z0}, {x0, y1, z1}, {-1, 0, 0}, mat, baseY, ao, ao, ao, ao);
    // +Y
    addQuad(out, {x0, y1, z0}, {x1, y1, z0}, {x1, y1, z1}, {x0, y1, z1}, {0, 1, 0}, mat, baseY, ao, ao, ao, ao);
    // -Y
    addQuad(out, {x0, y0, z1}, {x1, y0, z1}, {x1, y0, z0}, {x0, y0, z0}, {0, -1, 0}, mat, baseY, ao, ao, ao, ao);
    // +Z
    addQuad(out, {x0, y0, z1}, {x1, y0, z1}, {x1, y1, z1}, {x0, y1, z1}, {0, 0, 1}, mat, baseY, ao, ao, ao, ao);
    // -Z
    addQuad(out, {x1, y0, z0}, {x0, y0, z0}, {x0, y1, z0}, {x1, y1, z0}, {0, 0, -1}, mat, baseY, ao, ao, ao, ao);
}

// ---------------------------------------------------------------------------
//  maze  (randomised depth-first search on the cell grid -> perfect maze,
//         then a few walls are removed again to create loops / branches)
// ---------------------------------------------------------------------------
void Level::buildMaze(std::mt19937& rng) {
    cells.assign((size_t)N * N, Cell());
    for (int j = 0; j < N; ++j)
        for (int i = 0; i < N; ++i) {
            Cell& c = at(i, j);
            c.i = i; c.j = j;
            for (int d = 0; d < 4; ++d) c.conn[d] = false;
        }

    std::vector<char> visited((size_t)N * N, 0);
    std::vector<int> stack;
    int si = N / 2, sj = N / 2;
    stack.push_back(sj * N + si);
    visited[(size_t)sj * N + si] = 1;

    while (!stack.empty()) {
        int cur = stack.back();
        int ci = cur % N, cj = cur / N;
        int cand[4], nc = 0;
        for (int d = 0; d < 4; ++d) {
            int ni = ci + DX[d], nj = cj + DZ[d];
            if (inside(ni, nj) && !visited[(size_t)nj * N + ni]) cand[nc++] = d;
        }
        if (nc == 0) { stack.pop_back(); continue; }
        int d = cand[rng() % (unsigned)nc];
        int ni = ci + DX[d], nj = cj + DZ[d];
        at(ci, cj).conn[d] = true;
        at(ni, nj).conn[OPP[d]] = true;
        visited[(size_t)nj * N + ni] = 1;
        stack.push_back(nj * N + ni);
    }

    // re-open some walls: loops, T junctions and dead ends all appear here
    for (int j = 0; j < N; ++j)
        for (int i = 0; i < N; ++i)
            for (int d = 0; d < 2; ++d) {  // only +X and +Z to avoid duplicates
                int ni = i + DX[d], nj = j + DZ[d];
                if (!inside(ni, nj)) continue;
                if (at(i, j).conn[d]) continue;
                if (chance(rng, 0.14f)) {
                    at(i, j).conn[d] = true;
                    at(ni, nj).conn[OPP[d]] = true;
                }
            }

    for (int j = 0; j < N; ++j)
        for (int i = 0; i < N; ++i) {
            Cell& c = at(i, j);
            c.connCount = 0;
            for (int d = 0; d < 4; ++d) c.connCount += c.conn[d] ? 1 : 0;
        }
}

// ---------------------------------------------------------------------------
//  floor levels: breadth-first walk over the maze, every step keeps the
//  current level or moves one level up / down.  Neighbouring cells therefore
//  never differ by more than one step (0.9 m), which keeps the connectors
//  walkable ramps instead of walls.
// ---------------------------------------------------------------------------
void Level::assignLevels(std::mt19937& rng) {
    std::vector<char> seen((size_t)N * N, 0);
    std::queue<int> q;
    int si = N / 2, sj = N / 2;
    int startIdx = sj * N + si;
    at(si, sj).level = 0;
    seen[(size_t)startIdx] = 1;
    q.push(startIdx);

    while (!q.empty()) {
        int cur = q.front(); q.pop();
        int ci = cur % N, cj = cur / N;
        int lv = at(ci, cj).level;
        for (int d = 0; d < 4; ++d) {
            if (!at(ci, cj).conn[d]) continue;
            int ni = ci + DX[d], nj = cj + DZ[d];
            if (!inside(ni, nj)) continue;
            int nidx = nj * N + ni;
            if (seen[(size_t)nidx]) continue;
            float r = frand(rng);
            int delta = 0;
            if (r < 0.17f) delta = 1;
            else if (r < 0.34f) delta = -1;
            int nl = std::min(2, std::max(0, lv + delta));
            at(ni, nj).level = nl;
            seen[(size_t)nidx] = 1;
            q.push(nidx);
        }
    }

    // break any remaining connection that would need a two-step jump
    for (int j = 0; j < N; ++j)
        for (int i = 0; i < N; ++i)
            for (int d = 0; d < 4; ++d) {
                if (!at(i, j).conn[d]) continue;
                int ni = i + DX[d], nj = j + DZ[d];
                if (!inside(ni, nj)) continue;
                if (std::abs(at(i, j).level - at(ni, nj).level) > 1) {
                    at(i, j).conn[d] = false;
                    at(ni, nj).conn[OPP[d]] = false;
                }
            }
    for (int j = 0; j < N; ++j)
        for (int i = 0; i < N; ++i) {
            Cell& c = at(i, j);
            c.connCount = 0;
            for (int d = 0; d < 4; ++d) c.connCount += c.conn[d] ? 1 : 0;
            c.floorY = c.level * STEP;
        }
}

// ---------------------------------------------------------------------------
//  lights: one fluorescent panel per ~2.4 cells, each panel is an emissive
//  quad *and* a point light at exactly that position.
// ---------------------------------------------------------------------------
void Level::placeLights(std::mt19937& rng) {
    lights.clear();
    panels.clear();
    for (int j = 0; j < N; ++j)
        for (int i = 0; i < N; ++i) {
            Cell& c = at(i, j);
            c.panel = chance(rng, 0.52f);
        }
    // the spawn area is always lit, so the first seconds are readable
    at(N / 2, N / 2).panel = true;

    for (int j = 0; j < N; ++j)
        for (int i = 0; i < N; ++i) {
            Cell& c = at(i, j);
            if (!c.panel) continue;
            glm::vec3 p((float)i * P, c.floorY + CEIL_H - 0.30f, (float)j * P);
            LightSrc l;
            l.pos = p;
            float h = frand(rng);
            if (h < 0.16f) {
                l.color = glm::vec3(0.78f, 0.86f, 0.72f);   // sickly green tube
                l.intensity = 1.45f;
            } else {
                l.color = glm::vec3(1.0f, 0.955f, 0.80f);   // warm fluorescent
                l.intensity = 1.85f;
            }
            l.flicker = chance(rng, 0.22f) ? (0.35f + 0.65f * frand(rng)) : 0.0f;
            l.phase = frand(rng) * 6.283f;
            lights.push_back(l);
            panels.push_back(glm::vec3((float)i * P, c.floorY + CEIL_H - 0.01f, (float)j * P));
        }
}

// ---------------------------------------------------------------------------
//  walls of one walkable cell
// ---------------------------------------------------------------------------
void Level::addCellWall(int i, int j, int d, std::mt19937& rng) {
    (void)rng;
    const Cell& c = at(i, j);
    const float x0 = i * P - HALF, x1 = i * P + HALF;
    const float z0 = j * P - HALF, z1 = j * P + HALF;
    const float y0 = c.floorY, y1 = c.floorY + CEIL_H;

    glm::vec3 n(0.0f);
    glm::vec2 a(0.0f), b(0.0f);
    glm::vec3 p0, p1, p2, p3;

    if (d == 0) {          // east wall, normal -X
        n = {-1, 0, 0};
        a = {x1, z0}; b = {x1, z1};
        p0 = {x1, y0, z0}; p1 = {x1, y0, z1}; p2 = {x1, y1, z1}; p3 = {x1, y1, z0};
    } else if (d == 1) {   // south wall, normal -Z
        n = {0, 0, -1};
        a = {x0, z1}; b = {x1, z1};
        p0 = {x0, y0, z1}; p1 = {x1, y0, z1}; p2 = {x1, y1, z1}; p3 = {x0, y1, z1};
    } else if (d == 2) {   // west wall, normal +X
        n = {1, 0, 0};
        a = {x0, z1}; b = {x0, z0};
        p0 = {x0, y0, z1}; p1 = {x0, y0, z0}; p2 = {x0, y1, z0}; p3 = {x0, y1, z1};
    } else {               // north wall, normal +Z
        n = {0, 0, 1};
        a = {x1, z0}; b = {x0, z0};
        p0 = {x1, y0, z0}; p1 = {x0, y0, z0}; p2 = {x0, y1, z0}; p3 = {x1, y1, z0};
    }

    // two horizontal strips so that the texture rows do not stretch too far
    float ym = y0 + CEIL_H * 0.55f;
    addQuad(mesh, p0, p1, {p1.x, ym, p1.z}, {p0.x, ym, p0.z}, n, MAT_WALL, y0,
            0.68f, 0.68f, 0.93f, 0.93f);
    addQuad(mesh, {p0.x, ym, p0.z}, {p1.x, ym, p1.z}, p2, p3, n, MAT_WALL, y0,
            0.93f, 0.93f, 0.99f, 0.99f);

    addWallSeg(a, b, {n.x, n.z});
}

// ---------------------------------------------------------------------------
//  connector (the 3.2 m piece of corridor between two cell squares)
// ---------------------------------------------------------------------------
void Level::addConnector(int i, int j, int d, std::mt19937& rng) {
    const Cell& A = at(i, j);
    const int ni = i + DX[d], nj = j + DZ[d];
    const Cell& B = at(ni, nj);
    const float yA = A.floorY, yB = B.floorY;

    float x0, x1, z0, z1;
    if (d == 0) {          // east
        x0 = i * P + HALF; x1 = (i + 1) * P - HALF;
        z0 = j * P - HALF; z1 = j * P + HALF;
    } else if (d == 1) {   // south
        x0 = i * P - HALF; x1 = i * P + HALF;
        z0 = j * P + HALF; z1 = (j + 1) * P - HALF;
    } else {
        return;
    }
    const float y0a = (d == 0) ? yA : yA, y0b = (d == 0) ? yB : yB;

    // floor ramp -------------------------------------------------------------
    if (d == 0) {
        addQuad(mesh, {x0, y0a, z0}, {x1, y0b, z0}, {x1, y0b, z1}, {x0, y0a, z1},
                {0, 1, 0}, MAT_FLOOR, std::min(yA, yB), 0.80f, 0.80f, 0.80f, 0.80f);
        // ceiling (parallel to the floor so the corridor keeps its height)
        addQuad(mesh, {x0, y0a + CEIL_H, z1}, {x1, y0b + CEIL_H, z1},
                {x1, y0b + CEIL_H, z0}, {x0, y0a + CEIL_H, z0},
                {0, -1, 0}, MAT_CEIL, std::min(yA, yB), 0.80f, 0.80f, 0.80f, 0.80f);
        // side walls (trapezoids following the ramp)
        addQuad(mesh, {x0, y0a, z0}, {x1, y0b, z0}, {x1, y0b + CEIL_H, z0}, {x0, y0a + CEIL_H, z0},
                {0, 0, 1}, MAT_WALL, std::min(yA, yB), 0.62f, 0.62f, 0.88f, 0.88f);
        addQuad(mesh, {x1, y0b, z1}, {x0, y0a, z1}, {x0, y0a + CEIL_H, z1}, {x1, y0b + CEIL_H, z1},
                {0, 0, -1}, MAT_WALL, std::min(yA, yB), 0.62f, 0.62f, 0.88f, 0.88f);
        addWallSeg({x0, z0}, {x1, z0}, {0, 1});
        addWallSeg({x1, z1}, {x0, z1}, {0, -1});

        // occasionally a closed door on a side wall (liminal detail)
        if (chance(rng, 0.22f)) {
            float t = 0.35f + 0.30f * frand(rng);
            float dx = x0 + (x1 - x0) * t;
            float dy = yA + (yB - yA) * t;
            float dcz = (frand(rng) < 0.5f) ? z0 + 0.02f : z1 - 0.02f;
            float nz = (dcz < (z0 + z1) * 0.5f) ? 1.0f : -1.0f;
            float w = 0.48f, h = 2.05f;
            addQuad(mesh, {dx - w, dy + 0.01f, dcz}, {dx + w, dy + 0.01f, dcz},
                    {dx + w, dy + h, dcz}, {dx - w, dy + h, dcz},
                    {0, 0, nz}, MAT_DOOR, dy, 0.95f, 0.95f, 0.95f, 0.95f);
        }
    } else {
        addQuad(mesh, {x0, y0a, z0}, {x0, y0b, z1}, {x1, y0b, z1}, {x1, y0a, z0},
                {0, 1, 0}, MAT_FLOOR, std::min(yA, yB), 0.80f, 0.80f, 0.80f, 0.80f);
        addQuad(mesh, {x1, y0a + CEIL_H, z0}, {x1, y0b + CEIL_H, z1},
                {x0, y0b + CEIL_H, z1}, {x0, y0a + CEIL_H, z0},
                {0, -1, 0}, MAT_CEIL, std::min(yA, yB), 0.80f, 0.80f, 0.80f, 0.80f);
        addQuad(mesh, {x0, y0a, z0}, {x0, y0b, z1}, {x0, y0b + CEIL_H, z1}, {x0, y0a + CEIL_H, z0},
                {1, 0, 0}, MAT_WALL, std::min(yA, yB), 0.62f, 0.62f, 0.88f, 0.88f);
        addQuad(mesh, {x1, y0b, z1}, {x1, y0a, z0}, {x1, y0a + CEIL_H, z0}, {x1, y0b + CEIL_H, z1},
                {-1, 0, 0}, MAT_WALL, std::min(yA, yB), 0.62f, 0.62f, 0.88f, 0.88f);
        addWallSeg({x0, z0}, {x0, z1}, {1, 0});
        addWallSeg({x1, z1}, {x1, z0}, {-1, 0});

        if (chance(rng, 0.22f)) {
            float t = 0.35f + 0.30f * frand(rng);
            float dz = z0 + (z1 - z0) * t;
            float dy = yA + (yB - yA) * t;
            float dcx = (frand(rng) < 0.5f) ? x0 + 0.02f : x1 - 0.02f;
            float nx = (dcx < (x0 + x1) * 0.5f) ? 1.0f : -1.0f;
            float w = 0.48f, h = 2.05f;
            addQuad(mesh, {dcx, dy + 0.01f, dz - w}, {dcx, dy + 0.01f, dz + w},
                    {dcx, dy + h, dz + w}, {dcx, dy + h, dz - w},
                    {nx, 0, 0}, MAT_DOOR, dy, 0.95f, 0.95f, 0.95f, 0.95f);
        }
    }
}

// ---------------------------------------------------------------------------
//  geometry
// ---------------------------------------------------------------------------
void Level::buildGeometry(std::mt19937& rng) {
    mesh.clear();
    walls.clear();
    obstacles.clear();

    for (int j = 0; j < N; ++j) {
        for (int i = 0; i < N; ++i) {
            const Cell& c = at(i, j);
            const float x0 = i * P - HALF, x1 = i * P + HALF;
            const float z0 = j * P - HALF, z1 = j * P + HALF;
            const float y = c.floorY;

            // corner AO: darken where two walls meet
            auto aoCorner = [&](int dw, int dn) {
                int blocked = (c.conn[dw] ? 0 : 1) + (c.conn[dn] ? 0 : 1);
                return 1.0f - 0.17f * (float)blocked;
            };
            float ao00 = aoCorner(2, 3), ao10 = aoCorner(0, 3);
            float ao11 = aoCorner(0, 1), ao01 = aoCorner(2, 1);

            // floor
            addQuad(mesh, {x0, y, z0}, {x1, y, z0}, {x1, y, z1}, {x0, y, z1},
                    {0, 1, 0}, MAT_FLOOR, y, ao00, ao10, ao11, ao01);
            // ceiling
            addQuad(mesh, {x0, y + CEIL_H, z1}, {x1, y + CEIL_H, z1},
                    {x1, y + CEIL_H, z0}, {x0, y + CEIL_H, z0},
                    {0, -1, 0}, MAT_CEIL, y, 1.0f - 0.09f * (1.0f - ao00),
                    1.0f - 0.09f * (1.0f - ao10), 1.0f - 0.09f * (1.0f - ao11),
                    1.0f - 0.09f * (1.0f - ao01));

            // walls where there is no passage
            for (int d = 0; d < 4; ++d)
                if (!c.conn[d]) addCellWall(i, j, d, rng);

            // fluorescent panel
            if (c.panel) {
                float px0 = i * P - 0.55f, px1 = i * P + 0.55f;
                float pz0 = j * P - 0.28f, pz1 = j * P + 0.28f;
                float py = y + CEIL_H - 0.02f;
                addQuad(mesh, {px0, py, pz1}, {px1, py, pz1}, {px1, py, pz0}, {px0, py, pz0},
                        {0, -1, 0}, MAT_LAMP, y, 1, 1, 1, 1);
                // metal frame around the panel
                float fw = 0.05f;
                addBoxFaces(mesh, {px0 - fw, py + 0.002f, pz0 - fw},
                             {px1 + fw, py + 0.06f, pz1 + fw}, MAT_METAL, y, 0.85f);
                // keep the illuminated rectangle on top of the frame
                addQuad(mesh, {px0, py - 0.004f, pz1}, {px1, py - 0.004f, pz1},
                        {px1, py - 0.004f, pz0}, {px0, py - 0.004f, pz0},
                        {0, -1, 0}, MAT_LAMP, y, 1, 1, 1, 1);
            }

            // connectors to the east / south neighbours
            for (int d = 0; d < 2; ++d)
                if (c.conn[d]) addConnector(i, j, d, rng);
        }
    }

    // ---- dead ends: closed doors, exit signs, little props -----------------
    int deadEnds = 0;
    for (int j = 0; j < N; ++j) {
        for (int i = 0; i < N; ++i) {
            Cell& c = at(i, j);
            if (c.connCount != 1) continue;
            ++deadEnds;
            int inward = -1;
            for (int d = 0; d < 4; ++d)
                if (c.conn[d]) inward = d;
            int facing = OPP[inward];

            // a door on the wall we are facing
            if (chance(rng, 0.72f)) {
                c.door = true;
                c.doorSide = facing;
                const float y = c.floorY;
                float w = 0.52f, h = 2.06f;
                glm::vec3 n(0.0f);
                glm::vec3 center(0.0f);
                if (facing == 0) { center = {i * P + HALF - 0.015f, y, j * P}; n = {-1, 0, 0}; }
                else if (facing == 1) { center = {i * P, y, j * P + HALF - 0.015f}; n = {0, 0, -1}; }
                else if (facing == 2) { center = {i * P - HALF + 0.015f, y, j * P}; n = {1, 0, 0}; }
                else { center = {i * P, y, j * P - HALF + 0.015f}; n = {0, 0, 1}; }

                glm::vec3 right = glm::normalize(glm::cross(glm::vec3(0, 1, 0), n));
                glm::vec3 p0 = center - right * w;
                glm::vec3 p1 = center + right * w;
                addQuad(mesh, p0, p1, p1 + glm::vec3(0, h, 0), p0 + glm::vec3(0, h, 0),
                        n, MAT_DOOR, y, 0.95f, 0.95f, 0.95f, 0.95f);
                // simple frame
                float fw = 0.07f;
                addQuad(mesh, p0 - right * fw, p0, p0 + glm::vec3(0, h + fw, 0),
                        p0 + glm::vec3(0, h + fw, 0) - right * fw, n, MAT_METAL, y, 0.9f, 0.9f, 0.9f, 0.9f);
                addQuad(mesh, p1, p1 + right * fw, p1 + right * fw + glm::vec3(0, h + fw, 0),
                        p1 + glm::vec3(0, h + fw, 0), n, MAT_METAL, y, 0.9f, 0.9f, 0.9f, 0.9f);
                addQuad(mesh, p0, p1, p1 + glm::vec3(0, fw, 0), p0 + glm::vec3(0, fw, 0),
                        n, MAT_METAL, y, 0.9f, 0.9f, 0.9f, 0.9f);

                // green EXIT sign above the door
                if (chance(rng, 0.55f)) {
                    c.exitSign = true;
                    glm::vec3 sc = center + n * 0.10f + glm::vec3(0, 2.36f, 0);
                    glm::vec3 sr = right * 0.30f;
                    addQuad(mesh, sc - sr, sc + sr, sc + sr + glm::vec3(0, 0.20f, 0),
                            sc - sr + glm::vec3(0, 0.20f, 0), n, MAT_EXIT, y, 1, 1, 1, 1);
                    LightSrc l;
                    l.pos = sc + n * 0.4f;
                    l.color = glm::vec3(0.25f, 1.0f, 0.45f);
                    l.intensity = 0.85f;
                    l.flicker = 0.0f;
                    lights.push_back(l);
                }
            }

            // a prop inside the cell, always off to one side so the way stays clear
            if (chance(rng, 0.85f)) {
                c.prop = true;
                float y = c.floorY;
                float side = (frand(rng) < 0.5f) ? -1.0f : 1.0f;
                float ox = i * P + side * 0.95f;
                float oz = j * P + (frand(rng) * 0.8f - 0.4f);
                int kind = rng() % 3;
                if (kind == 0) {                       // filing cabinet
                    Box3 b;
                    b.mn = {ox - 0.28f, y, oz - 0.45f};
                    b.mx = {ox + 0.28f, y + 1.15f, oz + 0.45f};
                    addBoxFaces(mesh, b.mn, b.mx, MAT_METAL, y, 0.8f);
                    obstacles.push_back(b);
                } else if (kind == 1) {                // cardboard boxes
                    Box3 b1, b2;
                    b1.mn = {ox - 0.26f, y, oz - 0.26f};
                    b1.mx = {ox + 0.26f, y + 0.52f, oz + 0.26f};
                    b2.mn = {ox - 0.20f, y + 0.52f, oz - 0.18f};
                    b2.mx = {ox + 0.22f, y + 0.92f, oz + 0.22f};
                    addBoxFaces(mesh, b1.mn, b1.mx, MAT_CARDBOARD, y, 0.85f);
                    addBoxFaces(mesh, b2.mn, b2.mx, MAT_CARDBOARD, y, 0.9f);
                    obstacles.push_back(b1);
                } else {                               // tipped chair
                    Box3 seat, back;
                    seat.mn = {ox - 0.24f, y + 0.40f, oz - 0.24f};
                    seat.mx = {ox + 0.24f, y + 0.48f, oz + 0.24f};
                    back.mn = {ox - 0.24f, y + 0.48f, oz + 0.16f};
                    back.mx = {ox + 0.24f, y + 0.90f, oz + 0.24f};
                    addBoxFaces(mesh, seat.mn, seat.mx, MAT_METAL, y, 0.85f);
                    addBoxFaces(mesh, back.mn, back.mx, MAT_METAL, y, 0.85f);
                    // legs
                    for (float sx : {-0.20f, 0.20f})
                        for (float sz : {-0.20f, 0.20f}) {
                            Box3 leg;
                            leg.mn = {ox + sx - 0.025f, y, oz + sz - 0.025f};
                            leg.mx = {ox + sx + 0.025f, y + 0.40f, oz + sz + 0.025f};
                            addBoxFaces(mesh, leg.mn, leg.mx, MAT_METAL, y, 0.8f);
                        }
                    obstacles.push_back(seat);
                }
            }
        }
    }

    // ---- scattered paper scraps --------------------------------------------
    //  (damp patches are not geometry: the carpet shader derives soft-edged
    //   puddles from the world position, which avoids hard decal borders)
    for (int j = 0; j < N; ++j)
        for (int i = 0; i < N; ++i) {
            const Cell& c = at(i, j);
            float y = c.floorY + 0.006f;
            if (chance(rng, 0.26f)) {                  // paper scraps
                int n = 1 + (int)(rng() % 3);
                for (int k = 0; k < n; ++k) {
                    float cx = i * P + (frand(rng) - 0.5f) * 2.4f;
                    float cz = j * P + (frand(rng) - 0.5f) * 2.4f;
                    float a = 0.10f + frand(rng) * 0.16f;
                    addQuad(mesh, {cx - a, y + 0.002f, cz - a * 0.7f},
                            {cx + a, y + 0.002f, cz - a * 0.7f},
                            {cx + a, y + 0.002f, cz + a * 0.7f},
                            {cx - a, y + 0.002f, cz + a * 0.7f},
                            {0, 1, 0}, MAT_PAPER, c.floorY, 0.95f, 0.95f, 0.95f, 0.95f);
                }
            }
        }
}

// ---------------------------------------------------------------------------
//  a quiet figure standing at the end of one corridor (fades away if you get
//  close, never moves and never jumps at the camera)
// ---------------------------------------------------------------------------
void Level::buildSilhouette(std::mt19937& rng) {
    silhouetteMesh.clear();
    hasSilhouette = false;

    int bestI = -1, bestJ = -1, bestRun = 0;
    for (int j = 0; j < N; ++j)
        for (int i = 0; i < N; ++i) {
            const Cell& c = at(i, j);
            if (c.connCount != 1) continue;
            int inward = -1;
            for (int d = 0; d < 4; ++d)
                if (c.conn[d]) inward = d;
            // count how many cells are visible in a straight line backwards
            int run = 0, ci = i, cj = j;
            while (run < 6) {
                int ni = ci + DX[inward], nj = cj + DZ[inward];
                if (!inside(ni, nj) || !at(ci, cj).conn[inward]) break;
                ci = ni; cj = nj; ++run;
            }
            if (run > bestRun) { bestRun = run; bestI = i; bestJ = j; }
        }
    if (bestI < 0 || bestRun < 2) return;

    const Cell& c = at(bestI, bestJ);
    float x = bestI * P + (frand(rng) - 0.5f) * 0.4f;
    float z = bestJ * P;
    float y = c.floorY;
    silhouettePos = glm::vec3(x, y, z);

    std::vector<Vertex>& m = silhouetteMesh;
    auto box = [&](float cx, float cz, float y0, float y1, float sx, float sz) {
        addBoxFaces(m, {cx - sx, y + y0, cz - sz}, {cx + sx, y + y1, cz + sz},
                    MAT_SILHOUETTE, y, 0.55f);
    };
    box(x, z, 0.00f, 0.86f, 0.09f, 0.09f);          // legs
    box(x, z - 0.10f, 0.00f, 0.84f, 0.08f, 0.08f);
    box(x, z, 0.84f, 1.52f, 0.21f, 0.12f);           // torso
    box(x, z, 1.52f, 1.74f, 0.115f, 0.115f);         // head
    box(x - 0.235f, z, 0.86f, 1.44f, 0.055f, 0.055f); // arms
    box(x + 0.235f, z, 0.86f, 1.44f, 0.055f, 0.055f);
    hasSilhouette = true;
}

// ---------------------------------------------------------------------------
//  height queries (must exactly agree with the generated floor geometry)
// ---------------------------------------------------------------------------
float Level::floorHeightAt(float x, float z) const {
    int i = (int)std::lround(x / P);
    int j = (int)std::lround(z / P);
    if (!inside(i, j)) return 0.0f;
    float dx = x - (float)i * P;
    float dz = z - (float)j * P;
    if (std::fabs(dx) <= HALF && std::fabs(dz) <= HALF) return at(i, j).floorY;

    float run = P - 2.0f * HALF;
    if (std::fabs(dx) > HALF) {
        int d = dx > 0 ? 0 : 2;
        int ni = i + DX[d];
        if (!inside(ni, j)) return at(i, j).floorY;
        float t = (std::fabs(dx) - HALF) / run;
        t = std::min(1.0f, std::max(0.0f, t));
        return at(i, j).floorY * (1.0f - t) + at(ni, j).floorY * t;
    }
    int d = dz > 0 ? 1 : 3;
    int nj = j + DZ[d];
    if (!inside(i, nj)) return at(i, j).floorY;
    float t = (std::fabs(dz) - HALF) / run;
    t = std::min(1.0f, std::max(0.0f, t));
    return at(i, j).floorY * (1.0f - t) + at(i, nj).floorY * t;
}

// ---------------------------------------------------------------------------
//  generation entry point
// ---------------------------------------------------------------------------
void Level::generate(uint32_t s) {
    seed = s;
    std::mt19937 rng(s);

    buildMaze(rng);
    assignLevels(rng);
    placeLights(rng);
    buildGeometry(rng);
    buildSilhouette(rng);

    // spawn: the middle cell (always generated as level 0)
    const Cell& sc = at(N / 2, N / 2);
    spawnPos = glm::vec3((float)(N / 2) * P, sc.floorY, (float)(N / 2) * P);
    spawnYaw = -90.0f;
    for (int d = 0; d < 4; ++d)
        if (sc.conn[d]) { spawnYaw = (float)(d * 90) - 90.0f; break; }

    // statistics ------------------------------------------------------------
    statCorridors = 0;
    statCorners = 0;
    statBranches = 0;
    statRampsUp = 0;
    statRampsDown = 0;
    for (int j = 0; j < N; ++j)
        for (int i = 0; i < N; ++i) {
            const Cell& c = at(i, j);
            for (int d = 0; d < 4; ++d) {
                if (!c.conn[d]) continue;
                int ni = i + DX[d], nj = j + DZ[d];
                if (!inside(ni, nj)) continue;
                if (d == 0 || d == 1) {
                    ++statCorridors;
                    int dl = at(ni, nj).level - c.level;
                    if (dl > 0) ++statRampsUp;
                    if (dl < 0) ++statRampsDown;
                }
            }
            if (c.connCount >= 2) {
                bool turn = (c.conn[0] && (c.conn[1] || c.conn[3])) ||
                            (c.conn[2] && (c.conn[1] || c.conn[3]));
                if (turn) ++statCorners;
            }
            if (c.connCount >= 3) ++statBranches;
        }
}

// ---------------------------------------------------------------------------
//  camera positions used for the documentation screenshots
// ---------------------------------------------------------------------------
std::vector<Viewpoint> Level::viewpoints() const {
    std::vector<Viewpoint> out;
    auto eye = [&](int i, int j) {
        return glm::vec3((float)i * P, at(i, j).floorY + EYE, (float)j * P);
    };
    auto make = [&](const char* name, const glm::vec3& from, const glm::vec3& to) {
        Viewpoint v;
        v.name = name;
        v.pos = from;
        glm::vec3 d = to - from;
        float len = std::max(1e-4f, glm::length(d));
        v.yaw = glm::degrees(std::atan2(d.z, d.x));
        v.pitch = glm::degrees(std::asin(std::max(-1.0f, std::min(1.0f, d.y / len))));
        return v;
    };
    auto push = [&](const Viewpoint& v) {
        for (const auto& e : out)
            if (glm::distance(e.pos, v.pos) < 3.0f) return;   // keep the views distinct
        out.push_back(v);
    };
    // how many cells can be walked from (i,j) in direction d
    auto runLen = [&](int i, int j, int d, int maxLen) {
        int n = 0, ci = i, cj = j;
        while (n < maxLen) {
            int ni = ci + DX[d], nj = cj + DZ[d];
            if (!inside(ni, nj) || !at(ci, cj).conn[d]) break;
            ci = ni; cj = nj; ++n;
        }
        return n;
    };
    auto dirOf = [&](int d) { return glm::vec3((float)DX[d], 0.0f, (float)DZ[d]); };
    auto cellAt = [&](int i, int j, int d, int k) { return std::pair<int, int>(i + DX[d] * k, j + DZ[d] * k); };

    // 1) long straight corridor, at least one ceiling panel in view
    for (int j = 1; j < N - 1 && out.empty(); ++j)
        for (int i = 1; i < N - 1 && out.empty(); ++i)
            for (int d = 0; d < 4 && out.empty(); ++d) {
                if (runLen(i, j, d, 4) < 3) continue;
                bool lit = at(i, j).panel;
                for (int k = 1; k <= 2; ++k) {
                    auto c = cellAt(i, j, d, k);
                    if (inside(c.first, c.second) && at(c.first, c.second).panel) lit = true;
                }
                if (!lit) continue;
                push(make("corridor", eye(i, j), eye(i, j) + dirOf(d) * 17.0f + glm::vec3(0, -0.75f, 0)));
            }

    // 2) downhill ramp, seen from two cells above it
    for (int j = 1; j < N - 1 && out.size() < 2; ++j)
        for (int i = 1; i < N - 1 && out.size() < 2; ++i)
            for (int d = 0; d < 4; ++d) {
                if (runLen(i, j, d, 4) < 3) continue;
                auto a = cellAt(i, j, d, 2);
                auto b = cellAt(i, j, d, 3);
                if (!inside(a.first, a.second) || !inside(b.first, b.second)) continue;
                if (at(b.first, b.second).level - at(a.first, a.second).level != -1) continue;
                push(make("ramp_down", eye(i, j), eye(i, j) + dirOf(d) * 15.0f + glm::vec3(0, -2.3f, 0)));
            }

    // 3) T junction / branch
    for (int j = 1; j < N - 1 && out.size() < 4; ++j)
        for (int i = 1; i < N - 1 && out.size() < 4; ++i) {
            const Cell& c = at(i, j);
            if (c.connCount < 3) continue;
            int bestD = -1, bestRun = 0;
            for (int d = 0; d < 4; ++d) {
                if (!c.conn[d]) continue;
                int run = runLen(i, j, d, 3);
                if (run > bestRun) { bestRun = run; bestD = d; }
            }
            if (bestD < 0 || bestRun < 2) continue;
            auto cam = cellAt(i, j, bestD, 2);
            if (!inside(cam.first, cam.second)) continue;
            glm::vec3 target = eye(i, j) + glm::vec3(0, -0.35f, 0);
            push(make("junction", eye(cam.first, cam.second), target));
        }

    // 4) dead end with a closed door and a green EXIT sign
    for (int j = 1; j < N - 1 && out.size() < 5; ++j)
        for (int i = 1; i < N - 1 && out.size() < 5; ++i) {
            const Cell& c = at(i, j);
            if (c.connCount != 1 || !c.door) continue;
            int inward = -1;
            for (int d = 0; d < 4; ++d)
                if (c.conn[d]) inward = d;
            auto cam = cellAt(i, j, inward, 1);
            if (!inside(cam.first, cam.second)) continue;
            float dy = c.exitSign ? 0.35f : -0.15f;
            push(make("dead_end", eye(cam.first, cam.second), eye(i, j) + glm::vec3(0, dy, 0)));
        }

    // 5) unlit stretch of corridor (the lights have given up here)
    for (int j = 1; j < N - 1 && out.size() < 6; ++j)
        for (int i = 1; i < N - 1 && out.size() < 6; ++i)
            for (int d = 0; d < 4 && out.size() < 6; ++d) {
                if (runLen(i, j, d, 4) < 3) continue;
                bool lit = false;
                for (int k = -1; k <= 2; ++k) {
                    auto c = cellAt(i, j, d, k);
                    if (!inside(c.first, c.second)) continue;
                    if (at(c.first, c.second).panel) lit = true;
                }
                if (lit) continue;
                push(make("dark", eye(i, j), eye(i, j) + dirOf(d) * 16.0f + glm::vec3(0, -0.5f, 0)));
            }

    // 6) the corridor where the figure is standing
    if (hasSilhouette) {
        int si = (int)std::lround(silhouettePos.x / P);
        int sj = (int)std::lround(silhouettePos.z / P);
        int bestD = -1, bestRun = 0;
        for (int d = 0; d < 4; ++d)
            if (at(si, sj).conn[d]) {
                int run = runLen(si, sj, d, 4);
                if (run > bestRun) { bestRun = run; bestD = d; }
            }
        if (bestD >= 0 && bestRun >= 2) {
            auto cam = cellAt(si, sj, bestD, 2);
            if (inside(cam.first, cam.second))
                push(make("figure", eye(cam.first, cam.second),
                          silhouettePos + glm::vec3(0, 1.05f, 0)));
        }
    }

    // 7) an uphill ramp
    for (int j = 1; j < N - 1 && out.size() < 7; ++j)
        for (int i = 1; i < N - 1 && out.size() < 7; ++i)
            for (int d = 0; d < 4 && out.size() < 7; ++d) {
                if (runLen(i, j, d, 3) < 2) continue;
                auto a = cellAt(i, j, d, 1);
                auto b = cellAt(i, j, d, 2);
                if (!inside(a.first, a.second) || !inside(b.first, b.second)) continue;
                if (at(b.first, b.second).level - at(a.first, a.second).level != 1) continue;
                push(make("ramp_up", eye(i, j), eye(i, j) + dirOf(d) * 14.0f + glm::vec3(0, 0.2f, 0)));
            }

    // 8) second corridor view, different area and lighting
    for (int j = N - 2; j >= 1 && out.size() < 8; --j)
        for (int i = N - 2; i >= 1 && out.size() < 8; --i)
            for (int d = 0; d < 4 && out.size() < 8; ++d) {
                if (runLen(i, j, d, 3) < 2) continue;
                push(make("corridor_2", eye(i, j), eye(i, j) + dirOf(d) * 15.0f + glm::vec3(0, -0.8f, 0)));
            }

    return out;
}
