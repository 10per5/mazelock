#pragma once

// Small software-pixel helpers shared by the screensaver effects. Everything
// works on a 0xAARRGGBB uint32_t buffer (alpha is ignored on read; blending is
// done explicitly) so the effects stay self-contained and cheap at their
// low internal resolutions.

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace px {

inline int clamp255(int v) {
    return v < 0 ? 0 : (v > 255 ? 255 : v);
}

inline uint32_t rgb(int r, int g, int b) {
    return 0xFF000000u | (static_cast<uint32_t>(clamp255(r)) << 16) |
           (static_cast<uint32_t>(clamp255(g)) << 8) |
           static_cast<uint32_t>(clamp255(b));
}

inline void unpack(uint32_t c, int& r, int& g, int& b) {
    r = static_cast<int>((c >> 16) & 0xFF);
    g = static_cast<int>((c >> 8) & 0xFF);
    b = static_cast<int>(c & 0xFF);
}

inline uint32_t shade(uint32_t c, float f) {
    int r, g, b;
    unpack(c, r, g, b);
    return rgb(static_cast<int>(r * f), static_cast<int>(g * f),
               static_cast<int>(b * f));
}

inline uint32_t mix(uint32_t a, uint32_t b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    int ar, ag, ab, br, bg, bb;
    unpack(a, ar, ag, ab);
    unpack(b, br, bg, bb);
    return rgb(static_cast<int>(ar + (br - ar) * t),
               static_cast<int>(ag + (bg - ag) * t),
               static_cast<int>(ab + (bb - ab) * t));
}

inline void put(uint32_t* buf, int w, int h, int x, int y, uint32_t c) {
    if (x >= 0 && x < w && y >= 0 && y < h)
        buf[y * w + x] = c;
}

inline void blend(uint32_t* buf, int w, int h, int x, int y, uint32_t c,
                  float a) {
    if (x < 0 || x >= w || y < 0 || y >= h || a <= 0.0f) return;
    if (a >= 1.0f) {
        buf[y * w + x] = c;
        return;
    }
    uint32_t d = buf[y * w + x];
    int dr, dg, db, sr, sg, sb;
    unpack(d, dr, dg, db);
    unpack(c, sr, sg, sb);
    buf[y * w + x] = rgb(static_cast<int>(dr + (sr - dr) * a),
                         static_cast<int>(dg + (sg - dg) * a),
                         static_cast<int>(db + (sb - db) * a));
}

inline void fill_rect(uint32_t* buf, int w, int h, int x0, int y0, int x1,
                      int y1, uint32_t c, float a = 1.0f) {
    x0 = std::max(0, x0);
    y0 = std::max(0, y0);
    x1 = std::min(w - 1, x1);
    y1 = std::min(h - 1, y1);
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x)
            blend(buf, w, h, x, y, c, a);
}

inline void circle(uint32_t* buf, int w, int h, float cx, float cy, float r,
                   uint32_t c, float a = 1.0f) {
    if (r <= 0.0f) return;
    int x0 = static_cast<int>(std::floor(cx - r));
    int x1 = static_cast<int>(std::ceil(cx + r));
    int y0 = static_cast<int>(std::floor(cy - r));
    int y1 = static_cast<int>(std::ceil(cy + r));
    float r2 = r * r;
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            float dx = x + 0.5f - cx;
            float dy = y + 0.5f - cy;
            float d2 = dx * dx + dy * dy;
            if (d2 <= r2) {
                float cov = std::clamp(r - std::sqrt(d2) + 0.5f, 0.0f, 1.0f);
                blend(buf, w, h, x, y, c, a * cov);
            }
        }
    }
}

inline void ellipse(uint32_t* buf, int w, int h, float cx, float cy, float rx,
                    float ry, uint32_t c, float a = 1.0f) {
    if (rx <= 0.0f || ry <= 0.0f) return;
    int x0 = static_cast<int>(std::floor(cx - rx));
    int x1 = static_cast<int>(std::ceil(cx + rx));
    int y0 = static_cast<int>(std::floor(cy - ry));
    int y1 = static_cast<int>(std::ceil(cy + ry));
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            float dx = (x + 0.5f - cx) / rx;
            float dy = (y + 0.5f - cy) / ry;
            float d = dx * dx + dy * dy;
            if (d <= 1.0f) {
                float edge = (1.0f - d) * std::min(rx, ry);
                float cov = std::clamp(edge + 0.5f, 0.0f, 1.0f);
                blend(buf, w, h, x, y, c, a * cov);
            }
        }
    }
}

inline void line(uint32_t* buf, int w, int h, float x0, float y0, float x1,
                 float y1, uint32_t c, float a = 1.0f) {
    float dx = x1 - x0;
    float dy = y1 - y0;
    int steps = static_cast<int>(std::ceil(std::max(std::abs(dx), std::abs(dy))));
    if (steps <= 0) {
        blend(buf, w, h, static_cast<int>(x0), static_cast<int>(y0), c, a);
        return;
    }
    for (int i = 0; i <= steps; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(steps);
        blend(buf, w, h, static_cast<int>(std::floor(x0 + dx * t)),
              static_cast<int>(std::floor(y0 + dy * t)), c, a);
    }
}

inline void capsule(uint32_t* buf, int w, int h, float x0, float y0, float x1,
                    float y1, float r, uint32_t c, float a = 1.0f) {
    if (r <= 0.0f) return;
    float dx = x1 - x0;
    float dy = y1 - y0;
    float len2 = dx * dx + dy * dy;
    int bx0 = static_cast<int>(std::floor(std::min(x0, x1) - r - 1.0f));
    int bx1 = static_cast<int>(std::ceil(std::max(x0, x1) + r + 1.0f));
    int by0 = static_cast<int>(std::floor(std::min(y0, y1) - r - 1.0f));
    int by1 = static_cast<int>(std::ceil(std::max(y0, y1) + r + 1.0f));
    bx0 = std::max(0, bx0);
    by0 = std::max(0, by0);
    bx1 = std::min(w - 1, bx1);
    by1 = std::min(h - 1, by1);
    for (int y = by0; y <= by1; ++y) {
        for (int x = bx0; x <= bx1; ++x) {
            float px_ = x + 0.5f - x0;
            float py_ = y + 0.5f - y0;
            float t = len2 > 1e-6f
                          ? std::clamp((px_ * dx + py_ * dy) / len2, 0.0f, 1.0f)
                          : 0.0f;
            float qx = px_ - dx * t;
            float qy = py_ - dy * t;
            float d = std::sqrt(qx * qx + qy * qy);
            if (d <= r + 0.5f) {
                float cov = std::clamp(r - d + 0.5f, 0.0f, 1.0f);
                blend(buf, w, h, x, y, c, a * cov);
            }
        }
    }
}

inline void triangle(uint32_t* buf, int w, int h, float x0, float y0, float x1,
                     float y1, float x2, float y2, uint32_t c,
                     float a = 1.0f) {
    int bx0 = static_cast<int>(std::floor(std::min({x0, x1, x2}))) - 1;
    int bx1 = static_cast<int>(std::ceil(std::max({x0, x1, x2}))) + 1;
    int by0 = static_cast<int>(std::floor(std::min({y0, y1, y2}))) - 1;
    int by1 = static_cast<int>(std::ceil(std::max({y0, y1, y2}))) + 1;
    bx0 = std::max(0, bx0);
    by0 = std::max(0, by0);
    bx1 = std::min(w - 1, bx1);
    by1 = std::min(h - 1, by1);
    float area = (x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0);
    if (std::abs(area) < 1e-5f) return;
    float inv = 1.0f / area;
    for (int y = by0; y <= by1; ++y) {
        for (int x = bx0; x <= bx1; ++x) {
            float px_ = x + 0.5f;
            float py_ = y + 0.5f;
            float w0 = ((x1 - px_) * (y2 - py_) - (x2 - px_) * (y1 - py_)) * inv;
            float w1 = ((x2 - px_) * (y0 - py_) - (x0 - px_) * (y2 - py_)) * inv;
            float w2 = 1.0f - w0 - w1;
            float mn = std::min({w0, w1, w2});
            if (mn >= 0.0f) {
                blend(buf, w, h, x, y, c, a);
            } else if (mn > -0.15f) {
                blend(buf, w, h, x, y, c, a * (1.0f + mn / 0.15f));
            }
        }
    }
}

inline float hash2(int x, int y) {
    uint32_t h = static_cast<uint32_t>(x) * 374761393u +
                 static_cast<uint32_t>(y) * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return static_cast<float>(h & 0xFFFFFFu) / static_cast<float>(0xFFFFFFu);
}

inline float smoothstep(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

inline float lerp(float a, float b, float t) {
    return a + (b - a) * t;
}

} // namespace px
