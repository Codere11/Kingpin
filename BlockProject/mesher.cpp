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
            float x0 = (float)x, x1 = x0 + (float)rw;
            float y0 = (float)y, y1 = y0 + (float)rh;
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
