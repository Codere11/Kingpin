// BlockProject native top-face mesher.
// Input: one byte block id per cell.  Output: two triangles per exposed top
// face.  This is deliberately a separate, game-independent prototype.
#include <cstdint>
#include <vector>

extern "C" int mesh_top(const uint8_t *ids, int w, int d, float *out,
                        int max_vertices) {
    if (!ids || !out || w <= 0 || d <= 0) return 0;
    std::vector<uint8_t> used((std::size_t)w * d, 0);
    int n = 0;
    for (int y = 0; y < d; ++y) {
        for (int x = 0; x < w; ++x) {
            if (used[y * w + x]) continue;
            uint8_t id = ids[y * w + x];
            if (!id) { used[y * w + x] = 1; continue; }
            // Greedy rectangle: extend along X, then duplicate all rows while
            // every cell is the same material.  One merged top face replaces
            // a tile grid of separate quads, eliminating most block seams.
            int rw = 1;
            while (x + rw < w && !used[y * w + x + rw] &&
                   ids[y * w + x + rw] == id) ++rw;
            int rh = 1;
            while (y + rh < d) {
                bool ok = true;
                for (int xx = 0; xx < rw; ++xx) {
                    int i = (y + rh) * w + x + xx;
                    if (used[i] || ids[i] != id) { ok = false; break; }
                }
                if (!ok) break;
                ++rh;
            }
            for (int yy = 0; yy < rh; ++yy)
                for (int xx = 0; xx < rw; ++xx)
                    used[(y + yy) * w + x + xx] = 1;
            if (n + 6 > max_vertices) return n;
            // Overlap chunk-edge top quads by a tiny world epsilon.  Adjacent
            // chunks otherwise leave a 1px raster seam that reads as a grey
            // line through the ground.
            const float seam = 0.02f;
            float x0 = (float)x - seam, x1 = (float)(x + rw) + seam;
            float y0 = (float)y - seam, y1 = (float)(y + rh) + seam;
            // x,y,z,u,v,mat; Python maps the local block coords to world UVs.
            float v[6][6] = {
                {x0,y0,0.0f, 0.0f,0.0f, (float)id},
                {x1,y0,0.0f, 1.0f,0.0f, (float)id},
                {x1,y1,0.0f, 1.0f,1.0f, (float)id},
                {x0,y0,0.0f, 0.0f,0.0f, (float)id},
                {x1,y1,0.0f, 1.0f,1.0f, (float)id},
                {x0,y1,0.0f, 0.0f,1.0f, (float)id},
            };
            for (int i = 0; i < 6; ++i)
                for (int k = 0; k < 6; ++k) out[(n + i) * 6 + k] = v[i][k];
            n += 6;
        }
    }
    return n;
}

// Height-aware pass.  The ground prototype currently supplies flat heights,
// but this is the contract the game will use once block heights exist.
extern "C" int mesh_world(const uint8_t *ids, const uint8_t *heights,
                          int w, int d, float *out, int max_vertices) {
    if (!ids || !heights || !out || w <= 0 || d <= 0) return 0;
    std::vector<uint8_t> used((std::size_t)w * d, 0);
    int n = 0;
    auto put = [&](float x, float y, float z, float u, float v, float m) -> bool {
        if (n + 3 > max_vertices) return false;
        float q[3][6] = {{x,y,z,u,v,m},{x,y,z,u,v,m},{x,y,z,u,v,m}};
        (void)q;
        return true;
    };
    (void)put;
    // Top faces, greedy by material + height.
    for (int y = 0; y < d; ++y) {
        for (int x = 0; x < w; ++x) {
            int i = y * w + x;
            if (used[i]) continue;
            uint8_t id = ids[i];
            if (!id) { used[i] = 1; continue; }
            uint8_t h = heights[i];
            int rw = 1;
            while (x + rw < w) {
                int j = y * w + x + rw;
                if (used[j] || ids[j] != id || heights[j] != h) break;
                ++rw;
            }
            int rh = 1;
            while (y + rh < d) {
                bool ok = true;
                for (int xx = 0; xx < rw; ++xx) {
                    int j = (y + rh) * w + x + xx;
                    if (used[j] || ids[j] != id || heights[j] != h) { ok = false; break; }
                }
                if (!ok) break;
                ++rh;
            }
            for (int yy = 0; yy < rh; ++yy)
                for (int xx = 0; xx < rw; ++xx)
                    used[(y + yy) * w + x + xx] = 1;
            if (n + 6 > max_vertices) return n;
            const float seam = 0.02f;
            float x0 = (float)x - seam, x1 = (float)(x + rw) + seam;
            float y0 = (float)y - seam, y1 = (float)(y + rh) + seam;
            float z = (float)h;
            float v[6][6] = {
                {x0,y0,z,0,0,(float)id},{x1,y0,z,1,0,(float)id},
                {x1,y1,z,1,1,(float)id},{x0,y0,z,0,0,(float)id},
                {x1,y1,z,1,1,(float)id},{x0,y1,z,0,1,(float)id}};
            for (int k = 0; k < 6; ++k)
                for (int c = 0; c < 6; ++c) out[(n + k) * 6 + c] = v[k][c];
            n += 6;
        }
    }
    // Sides: emit only where the neighbour is lower and inside this chunk.
    for (int y = 0; y < d; ++y) {
        for (int x = 0; x < w; ++x) {
            int i = y * w + x;
            uint8_t id = ids[i];
            if (!id) continue;
            uint8_t h = heights[i];
            const int dx[4] = {1,-1,0,0};
            const int dy[4] = {0,0,1,-1};
            for (int s = 0; s < 4; ++s) {
                int nx = x + dx[s], ny = y + dy[s];
                if (nx < 0 || ny < 0 || nx >= w || ny >= d) continue;
                uint8_t hn = heights[ny * w + nx];
                if (ids[ny * w + nx] && hn >= h) continue;
                float z0 = (float)hn, z1 = (float)h;
                float x0, x1, y0, y1;
                if (s == 0) { x0 = x1 = (float)x + 1.0f; y0 = y; y1 = y + 1.0f; }
                else if (s == 1) { x0 = x1 = (float)x; y0 = y; y1 = y + 1.0f; }
                else if (s == 2) { x0 = x; x1 = x + 1.0f; y0 = y1 = (float)y + 1.0f; }
                else { x0 = x; x1 = x + 1.0f; y0 = y1 = (float)y; }
                if (n + 6 > max_vertices) return n;
                float v[6][6] = {
                    {x0,y0,z0,0,0,(float)id},{x1,y1,z0,1,0,(float)id},
                    {x1,y1,z1,1,1,(float)id},{x0,y0,z0,0,0,(float)id},
                    {x1,y1,z1,1,1,(float)id},{x0,y0,z1,0,1,(float)id}};
                for (int k = 0; k < 6; ++k)
                    for (int c = 0; c < 6; ++c) out[(n + k) * 6 + c] = v[k][c];
                n += 6;
            }
        }
    }
    return n;
}
