// BlockProject native top-face mesher.
// Input: one byte block id per cell.  Output: two triangles per exposed top
// face.  This is deliberately a separate, game-independent prototype.
#include <cstdint>

extern "C" int mesh_top(const uint8_t *ids, int w, int d, float *out,
                        int max_vertices) {
    if (!ids || !out || w <= 0 || d <= 0) return 0;
    int n = 0;
    for (int y = 0; y < d; ++y) {
        for (int x = 0; x < w; ++x) {
            uint8_t id = ids[y * w + x];
            if (!id) continue;
            if (n + 6 > max_vertices) return n;
            float x0 = (float)x, x1 = x0 + 1.0f;
            float y0 = (float)y, y1 = y0 + 1.0f;
            // x,y,z,u,v,mat; z is the top surface, flat for now.
            float v[6][6] = {
                {x0,y0,0.0f, 0.0f,0.0f, (float)id},
                {x1,y0,0.0f, 1.0f,0.0f, (float)id},
                {x1,y1,0.0f, 1.0f,1.0f, (float)id},
                {x0,y0,0.0f, 0.0f,0.0f, (float)id},
                {x1,y1,0.0f, 1.0f,1.0f, (float)id},
                {x0,y1,0.0f, 0.0f,1.0f, (float)id},
            };
            for (int i = 0; i < 6; ++i) {
                for (int k = 0; k < 6; ++k) out[(n + i) * 6 + k] = v[i][k];
            }
            n += 6;
        }
    }
    return n;
}
