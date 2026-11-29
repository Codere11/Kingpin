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

// ---------------------------------------------------------------------------
// Ground scatter generation.
//
// Python passes the deterministic cell descriptors and the camera.  C++ makes
// the tiny flat sand/snow quads and low-poly pebbles in world space, projects
// them and rasterizes them.  Grass/flower sprites remain Python/Pygame images.
// ---------------------------------------------------------------------------
#include <vector>

static inline uint32_t _hash(int x, int y, int s) {
    uint32_t h = (uint32_t)(x * 73856093) ^ (uint32_t)(y * 19349663)
               ^ (uint32_t)(s * 83492791);
    h ^= h >> 13; h *= 1274126177u; h ^= h >> 16;
    return h;
}
static inline float _rnd(int x, int y, int s, int salt) {
    return (float)(_hash(x * 31 + salt, y, s) & 0xffffff) / 16777216.0f;
}

static inline void _proj(float px, float py, float pz,
                         float ex, float ey, float ez,
                         const float *right, const float *up, const float *fwd,
                         float focal, float cx0, float cy0,
                         float &sx, float &sy, float &cz) {
    float dx = px - ex, dy = py - ey, dz = pz - ez;
    cx0 = right[0] * dx + right[1] * dy + right[2] * dz;
    cy0 = up[0] * dx + up[1] * dy + up[2] * dz;
    cz = fwd[0] * dx + fwd[1] * dy + fwd[2] * dz;
    sx = 140.0f + focal * cx0;
    sy = 79.0f - focal * cy0;
}

static inline void _emit(std::vector<float> &out, float ax, float ay, float az,
                         float bx, float by, float bz,
                         float cx, float cy, float cz,
                         float ex, float ey, float ez,
                         const float *right, const float *up, const float *fwd,
                         float focal, float r, float g, float b) {
    float x0,y0,z0,x1,y1,z1,x2,y2,z2;
    _proj(ax,ay,az,ex,ey,ez,right,up,fwd,focal,140.0f,79.0f,x0,y0,z0);
    _proj(bx,by,bz,ex,ey,ez,right,up,fwd,focal,140.0f,79.0f,x1,y1,z1);
    _proj(cx,cy,cz,ex,ey,ez,right,up,fwd,focal,140.0f,79.0f,x2,y2,z2);
    if (z0 <= 18.0f || z1 <= 18.0f || z2 <= 18.0f) return;
    // The C++ rasterizer works in the 280x158 internal frame.  The caller
    // supplies the focal scale; screen dimensions are fixed to match mesh3d.
    float s[15] = {x0, y0, r,g,b,
                   x1, y1, r,g,b,
                   x2, y2, r,g,b};
    out.insert(out.end(), s, s+15);
}

extern "C" int raster_scatter(uint8_t *fb, int w, int h,
                              float ex, float ey, float ez,
                              const float *right, const float *up,
                              const float *fwd, float focal,
                              const float *cells, int ncells) {
    if (!fb || !cells || ncells <= 0 || w <= 0 || h <= 0) return 0;
    std::vector<float> tris;
    tris.reserve(ncells * 18 * 15);
    for (int i = 0; i < ncells; ++i) {
        const float *c = cells + i * 6;
        float wx = c[0], wy = c[1], snowf = c[2], sandf = c[3];
        float blackf = c[4], barrenf = c[5];
        if (sandf > 0.20f) {
            for (int k = 0; k < 3; ++k) {
                float px = wx + (_rnd(i,k,1,11) - 0.5f) * 64.0f;
                float py = wy + (_rnd(i,k,1,12) - 0.5f) * 64.0f;
                float rr = 0.7f + _rnd(i,k,1,13) * 1.5f;
                float r = 184 + (_rnd(i,k,1,14) * 30);
                float g = 158 + (_rnd(i,k,1,14) * 22);
                float b = 108 + (_rnd(i,k,1,14) * 18);
                _emit(tris, px-rr, py-rr*0.55f, 0.82f,
                      px+rr, py-rr*0.55f, 0.82f,
                      px+rr, py+rr*0.55f, 0.82f,
                      ex,ey,ez,right,up,fwd,focal,r,g,b);
                _emit(tris, px-rr, py-rr*0.55f, 0.82f,
                      px+rr, py+rr*0.55f, 0.82f,
                      px-rr, py+rr*0.55f, 0.82f,
                      ex,ey,ez,right,up,fwd,focal,r,g,b);
            }
            float px = wx + (_rnd(i,7,1,11) - 0.5f) * 64.0f;
            float py = wy + (_rnd(i,7,1,12) - 0.5f) * 64.0f;
            float rr = 1.6f + _rnd(i,7,1,16) * 1.4f;
            // low octahedral pebble
            float p[6][3] = {{px,py,0.82f+rr*0.55f},{px+rr,py,0.82f},
                             {px,py+rr*0.82f,0.82f},{px-rr,py,0.82f},
                             {px,py-rr*0.82f,0.82f},{px,py,0.82f-rr*0.55f}};
            int ff[8][3] = {{0,1,2},{0,2,3},{0,3,4},{0,4,1},
                            {5,2,1},{5,3,2},{5,4,3},{5,1,4}};
            for (auto &f : ff) _emit(tris, p[f[0]][0],p[f[0]][1],p[f[0]][2],
                                     p[f[1]][0],p[f[1]][1],p[f[1]][2],
                                     p[f[2]][0],p[f[2]][1],p[f[2]][2],
                                     ex,ey,ez,right,up,fwd,focal,142,132,114);
        } else if (snowf > 0.35f) {
            for (int k = 0; k < 3; ++k) {
                float px = wx + (_rnd(i,k,2,21) - 0.5f) * 64.0f;
                float py = wy + (_rnd(i,k,2,22) - 0.5f) * 64.0f;
                float rr = 0.8f + _rnd(i,k,2,23) * 1.7f;
                float r = 228 + _rnd(i,k,2,24)*20, g = 238, b = 248;
                _emit(tris, px-rr,py-rr*0.5f,0.84f, px+rr,py-rr*0.5f,0.84f,
                      px+rr,py+rr*0.5f,0.84f, ex,ey,ez,right,up,fwd,focal,r,g,b);
                _emit(tris, px-rr,py-rr*0.5f,0.84f, px+rr,py+rr*0.5f,0.84f,
                      px-rr,py+rr*0.5f,0.84f, ex,ey,ez,right,up,fwd,focal,r,g,b);
            }
        } else if (blackf > 0.35f || barrenf > 0.35f) {
            for (int k = 0; k < 2; ++k) {
                float px = wx + (_rnd(i,k,3,31) - 0.5f) * 64.0f;
                float py = wy + (_rnd(i,k,3,32) - 0.5f) * 64.0f;
                float rr = 1.2f + _rnd(i,k,3,33) * 2.0f;
                float p[6][3] = {{px,py,0.82f+rr*0.55f},{px+rr,py,0.82f},
                                 {px,py+rr,0.82f},{px-rr,py,0.82f},
                                 {px,py-rr,0.82f},{px,py,0.82f-rr*0.55f}};
                int ff[8][3] = {{0,1,2},{0,2,3},{0,3,4},{0,4,1},
                                {5,2,1},{5,3,2},{5,4,3},{5,1,4}};
                float r=88,g=82,b=76;
                if (barrenf > 0.35f) { r=124; g=114; b=98; }
                for (auto &f : ff) _emit(tris,p[f[0]][0],p[f[0]][1],p[f[0]][2],
                                         p[f[1]][0],p[f[1]][1],p[f[1]][2],
                                         p[f[2]][0],p[f[2]][1],p[f[2]][2],
                                         ex,ey,ez,right,up,fwd,focal,r,g,b);
            }
        }
    }
    if (tris.empty()) return 0;
    return raster_triangles(fb, w, h, tris.data(), (int)(tris.size() / 15));
}
