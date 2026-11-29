// native_raster.cpp -- small, CPU-side triangle rasterizer.
//
// This is deliberately not a game renderer.  It receives already-projected
// screen-space triangles from the Python scene and fills them into the same
// RGB framebuffer.  It owns no world, camera, cache or gameplay state.
#include <cstdint>
#include <cmath>
#include <algorithm>

extern "C" {

// data: 3 vertices per triangle, 5 floats each: x, y, r, g, b.
// fb: width*height*3 bytes, row-major, y increasing downward.
int raster_triangles(uint8_t *fb, int w, int h, const float *data, int ntris) {
    if (!fb || !data || w <= 0 || h <= 0 || ntris <= 0) return 0;
    for (int t = 0; t < ntris; ++t) {
        const float *v = data + t * 15;
        float x0 = v[0], y0 = v[1];
        float x1 = v[5], y1 = v[6];
        float x2 = v[10], y2 = v[11];
        float minx = std::min(x0, std::min(x1, x2));
        float maxx = std::max(x0, std::max(x1, x2));
        float miny = std::min(y0, std::min(y1, y2));
        float maxy = std::max(y0, std::max(y1, y2));
        int ix0 = std::max(0, (int)std::floor(minx));
        int ix1 = std::min(w - 1, (int)std::ceil(maxx));
        int iy0 = std::max(0, (int)std::floor(miny));
        int iy1 = std::min(h - 1, (int)std::ceil(maxy));
        if (ix1 < ix0 || iy1 < iy0) continue;
        float area = (x1 - x0) * (y2 - y0) - (y1 - y0) * (x2 - x0);
        if (std::fabs(area) < 1e-8f) continue;
        float inv = 1.0f / area;
        // Work in pixel centres.  The half-pixel offset matters at this tiny
        // internal resolution; without it thin terrain slivers crawl.
        for (int y = iy0; y <= iy1; ++y) {
            float py = (float)y + 0.5f;
            for (int x = ix0; x <= ix1; ++x) {
                float px = (float)x + 0.5f;
                float w0 = ((x1 - px) * (y2 - py) - (y1 - py) * (x2 - px)) * inv;
                float w1 = ((x2 - px) * (y0 - py) - (y2 - py) * (x0 - px)) * inv;
                float w2 = 1.0f - w0 - w1;
                if (w0 < -1e-5f || w1 < -1e-5f || w2 < -1e-5f) continue;
                float r = v[2] * w0 + v[7] * w1 + v[12] * w2;
                float g = v[3] * w0 + v[8] * w1 + v[13] * w2;
                float b = v[4] * w0 + v[9] * w1 + v[14] * w2;
                uint8_t *p = fb + (y * w + x) * 3;
                p[0] = (uint8_t)std::max(0.0f, std::min(255.0f, r));
                p[1] = (uint8_t)std::max(0.0f, std::min(255.0f, g));
                p[2] = (uint8_t)std::max(0.0f, std::min(255.0f, b));
            }
        }
    }
    return ntris;
}

}
