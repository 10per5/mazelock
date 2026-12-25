#include "flower_magnifier.hpp"
#include "color_wash.hpp"
#include "pixel_art.hpp"
#include "ui/game_keys.hpp"

#include "graphics/texture_manager.hpp"
#include "graphics/texture.hpp"

#include "cfg/constants.hpp"
#include "util/rng.hpp"

#include <algorithm>
#include <cmath>

static uint32_t blend_rgb(uint32_t a, uint32_t b, float t) {
    int ar, ag, ab, br, bg, bb;
    px::unpack(a, ar, ag, ab);
    px::unpack(b, br, bg, bb);
    return px::rgb(static_cast<int>(ar + (br - ar) * t + 0.5f),
                   static_cast<int>(ag + (bg - ag) * t + 0.5f),
                   static_cast<int>(ab + (bb - ab) * t + 0.5f));
}

// Blend four colours according to season weights [spring, summer, autumn,
// winter]. Only two weights are usually non-zero.
static uint32_t season_mix(const std::array<float, 4>& w, uint32_t c0,
                           uint32_t c1, uint32_t c2, uint32_t c3) {
    const uint32_t cs[4] = {c0, c1, c2, c3};
    float r = 0.0f, g = 0.0f, b = 0.0f;
    for (int i = 0; i < 4; ++i) {
        int cr, cg, cb;
        px::unpack(cs[i], cr, cg, cb);
        r += cr * w[i];
        g += cg * w[i];
        b += cb * w[i];
    }
    return px::rgb(static_cast<int>(r), static_cast<int>(g),
                   static_cast<int>(b));
}

// Pointed leaf/shape with a slightly shaded midrib. Used for plant leaves,
// vine leaves and tumbling autumn leaves.
static void draw_leaf_shape(uint32_t* buf, int w, int h, float x0, float y0,
                            float angle, float len, float max_w,
                            uint32_t color, float alpha) {
    if (len <= 0.0f || max_w <= 0.0f) return;
    float ca = std::cos(angle);
    float sa = std::sin(angle);
    float tipx = x0 + ca * len;
    float tipy = y0 + sa * len;
    int bx0 = static_cast<int>(std::floor(std::min(x0, tipx) - max_w - 1.0f));
    int bx1 = static_cast<int>(std::ceil(std::max(x0, tipx) + max_w + 1.0f));
    int by0 = static_cast<int>(std::floor(std::min(y0, tipy) - max_w - 1.0f));
    int by1 = static_cast<int>(std::ceil(std::max(y0, tipy) + max_w + 1.0f));
    bx0 = std::max(0, bx0);
    by0 = std::max(0, by0);
    bx1 = std::min(w - 1, bx1);
    by1 = std::min(h - 1, by1);
    int br, bg, bb;
    px::unpack(color, br, bg, bb);
    for (int py = by0; py <= by1; ++py) {
        for (int px_ = bx0; px_ <= bx1; ++px_) {
            float dx = px_ + 0.5f - x0;
            float dy = py + 0.5f - y0;
            float u = dx * ca + dy * sa;
            float v = -dx * sa + dy * ca;
            if (u < 0.0f || u > len) continue;
            float width = max_w * std::sin(3.14159265f * u / len) *
                          (1.0f - 0.22f * u / len);
            if (std::abs(v) > width + 0.5f) continue;
            float cov = std::clamp(width - std::abs(v) + 0.5f, 0.0f, 1.0f);
            float shade = 0.82f + 0.24f * (1.0f - std::abs(v) / (width + 0.001f)) +
                          0.10f * (1.0f - u / len);
            int r = static_cast<int>(br * shade);
            int g = static_cast<int>(bg * shade);
            int b = static_cast<int>(bb * shade);
            if (std::abs(v) < 0.55f && u > 2.0f) {
                r = static_cast<int>(r * 0.78f);
                g = static_cast<int>(g * 0.82f);
                b = static_cast<int>(b * 0.78f);
            }
            if (v < -width * 0.35f) { r += 14; g += 20; b += 8; }
            px::blend(buf, w, h, px_, py, px::rgb(r, g, b), alpha * cov);
        }
    }
}

FlowerMagnifierEffect::FlowerMagnifierEffect(const TextureManager& textures)
    : textures_(textures) {
    cache_.assign(static_cast<size_t>(CACHE_W) * CACHE_H, 0xFF000000);
    for (auto& bg : bg_seasons_)
        bg.assign(static_cast<size_t>(CACHE_W) * CACHE_H, 0xFF000000);
}

std::array<float, 4> FlowerMagnifierEffect::season_weights() const {
    std::array<float, 4> w{0.0f, 0.0f, 0.0f, 0.0f};
    const float year = SEASON_LEN * 4.0f;
    float p = std::fmod(time_, year) / SEASON_LEN;
    if (p < 0.0f) p += 4.0f;
    int i = static_cast<int>(p) % 4;
    float local = p - std::floor(p);
    constexpr float TRANS = 0.16f;
    if (local <= 1.0f - TRANS) {
        w[i] = 1.0f;
    } else {
        float t = px::smoothstep((local - (1.0f - TRANS)) / TRANS);
        w[i] = 1.0f - t;
        w[(i + 1) % 4] = t;
    }
    return w;
}

void FlowerMagnifierEffect::init_scene() {
    for (int s = 0; s < 4; ++s)
        build_background(s, bg_seasons_[s]);

    plants_.clear();
    plants_.reserve(32);
    auto add_row = [&](int count, float y_min, float y_max, float h_min,
                       float h_max, float s_min, float s_max, float margin) {
        for (int i = 0; i < count; ++i) {
            Plant p;
            p.x = margin + (i + 0.5f) *
                               (static_cast<float>(CACHE_W) - 2.0f * margin) /
                               static_cast<float>(count) +
                  util::rand_float(-11.0f, 11.0f);
            p.x = std::clamp(p.x, 8.0f, static_cast<float>(CACHE_W - 8));
            p.base_y = util::rand_float(y_min, y_max);
            p.height = util::rand_float(h_min, h_max);
            p.scale = util::rand_float(s_min, s_max);
            p.species = util::rand_int(0, textures_.flower_count() - 1);
            p.sway_phase = util::rand_float(0.0f, TAU);
            p.sway_speed = util::rand_float(0.55f, 1.15f);
            p.sway_amp = util::rand_float(2.5f, 6.5f) * (0.6f + 0.4f * p.scale);
            // A third of the flowers start the year already grown and mostly
            // open so the very first frame has some full blooms on display;
            // the rest sprout and bloom over the first spring.
            if (util::rand_int(0, 2) == 0)
                p.life_offset = util::rand_float(0.80f, 0.98f);
            else
                p.life_offset = util::rand_float(-0.28f, 0.28f);
            p.leaf_phase = util::rand_float(0.0f, TAU);
            plants_.push_back(p);
        }
    };

    add_row(6, 150.0f, 164.0f, 26.0f, 40.0f, 0.55f, 0.72f, 16.0f);
    add_row(6, 172.0f, 188.0f, 36.0f, 52.0f, 0.78f, 1.00f, 24.0f);
    add_row(5, 196.0f, 208.0f, 44.0f, 64.0f, 1.05f, 1.35f, 36.0f);

    std::sort(plants_.begin(), plants_.end(),
              [](const Plant& a, const Plant& b) { return a.base_y < b.base_y; });

    butterflies_.clear();
    butterflies_.push_back({120.0f, 118.0f, 0.0f, 0.70f, 46.0f, 18.0f, 4.6f,
                            px::rgb(255, 138, 42), px::rgb(255, 193, 90)});
    butterflies_.push_back({262.0f, 104.0f, 2.1f, 0.55f, 56.0f, 22.0f, 4.0f,
                            px::rgb(74, 155, 255), px::rgb(154, 208, 255)});
    butterflies_.push_back({190.0f, 140.0f, 4.3f, 0.85f, 36.0f, 14.0f, 3.5f,
                            px::rgb(255, 216, 74), px::rgb(255, 240, 160)});

    clouds_.clear();
    for (int i = 0; i < 4; ++i) {
        clouds_.push_back({util::rand_float(0.0f, static_cast<float>(CACHE_W)),
                           util::rand_float(18.0f, 76.0f), util::rand_float(2.0f, 6.0f),
                           util::rand_float(0.7f, 1.35f)});
    }

    // Vines: climbing strands on each side plus hanging enredaderas entering
    // from the top edge at the corners. Delays make them unfurl gradually.
    vines_.clear();
    auto add_vines = [&](bool left) {
        for (int i = 0; i < 6; ++i) {
            Vine v;
            v.kind = 0;
            v.dir = left ? 1.0f : -1.0f;
            float edge_off = util::rand_float(1.0f, 26.0f);
            v.base_x = left ? edge_off
                            : static_cast<float>(CACHE_W) - edge_off;
            v.base_y = static_cast<float>(CACHE_H) + util::rand_float(-2.0f, 6.0f);
            v.length = util::rand_float(150.0f, 232.0f);
            v.drift = util::rand_float(2.0f, 16.0f);
            v.amp = util::rand_float(4.0f, 12.0f);
            v.freq = util::rand_float(0.55f, 1.25f);
            v.phase = util::rand_float(0.0f, TAU);
            v.delay = util::rand_float(0.0f, 0.42f);
            v.thickness = util::rand_float(1.3f, 2.4f);
            v.seed = util::rand_float(0.0f, 1000.0f);
            vines_.push_back(v);
        }

        // Hanging vine strands entering from the top edge near the corner.
        for (int i = 0; i < 4; ++i) {
            Vine v;
            v.kind = 1;
            v.dir = left ? -1.0f : 1.0f;
            float base = left ? 12.0f + i * 12.0f
                              : static_cast<float>(CACHE_W) - 12.0f - i * 12.0f;
            v.base_x = std::clamp(base + util::rand_float(-3.0f, 3.0f), 4.0f,
                                  static_cast<float>(CACHE_W - 4));
            v.base_y = -3.0f;
            v.length = util::rand_float(38.0f, 112.0f);
            v.amp = util::rand_float(4.0f, 11.0f);
            v.freq = util::rand_float(0.55f, 1.25f);
            v.phase = util::rand_float(0.0f, TAU);
            v.delay = util::rand_float(0.05f, 0.38f);
            v.thickness = util::rand_float(1.1f, 2.0f);
            v.seed = util::rand_float(0.0f, 1000.0f);
            vines_.push_back(v);
        }
    };
    add_vines(true);
    add_vines(false);

    init_particles();
    vine_growth_ = 0.16f;
    initialized_ = true;
}

void FlowerMagnifierEffect::build_background(int season,
                                             std::vector<uint32_t>& out) {
    out.assign(static_cast<size_t>(CACHE_W) * CACHE_H, 0xFF000000);
    struct Pal {
        uint32_t sky_top, sky_mid, sky_low, sun_core, sun_glow;
        uint32_t hill_far, hill_far_edge, hill_near, hill_near_edge;
        uint32_t ground_top, ground_bottom;
        uint32_t bush_dark, bush_mid, bush_light, bush_hi;
        uint32_t tuft_a, tuft_b;
    };
    static const Pal pals[4] = {
        // Spring
        {px::rgb(88, 160, 222), px::rgb(168, 214, 242), px::rgb(250, 232, 186),
         px::rgb(255, 248, 210), px::rgb(255, 238, 180),
         px::rgb(134, 180, 142), px::rgb(158, 198, 160),
         px::rgb(98, 152, 98), px::rgb(124, 176, 112),
         px::rgb(118, 174, 82), px::rgb(60, 120, 54),
         px::rgb(46, 100, 50), px::rgb(64, 126, 60), px::rgb(52, 112, 54),
         px::rgb(92, 154, 78),
         px::rgb(76, 140, 62), px::rgb(46, 98, 44)},
        // Summer
        {px::rgb(58, 138, 212), px::rgb(132, 196, 236), px::rgb(246, 226, 170),
         px::rgb(255, 252, 225), px::rgb(255, 240, 175),
         px::rgb(116, 162, 120), px::rgb(142, 186, 138),
         px::rgb(80, 134, 82), px::rgb(104, 158, 96),
         px::rgb(100, 162, 62), px::rgb(42, 100, 42),
         px::rgb(36, 86, 40), px::rgb(52, 112, 50), px::rgb(44, 100, 46),
         px::rgb(74, 138, 64),
         px::rgb(62, 128, 50), px::rgb(34, 84, 34)},
        // Autumn
        {px::rgb(108, 146, 188), px::rgb(190, 192, 202), px::rgb(245, 212, 158),
         px::rgb(255, 232, 176), px::rgb(255, 206, 140),
         px::rgb(154, 152, 112), px::rgb(180, 174, 128),
         px::rgb(120, 116, 74), px::rgb(146, 138, 88),
         px::rgb(176, 146, 78), px::rgb(112, 86, 50),
         px::rgb(146, 76, 38), px::rgb(176, 98, 42), px::rgb(158, 84, 40),
         px::rgb(214, 142, 62),
         px::rgb(160, 132, 62), px::rgb(104, 82, 40)},
        // Winter
        {px::rgb(116, 150, 192), px::rgb(170, 200, 224), px::rgb(222, 232, 238),
         px::rgb(248, 250, 252), px::rgb(228, 236, 244),
         px::rgb(184, 204, 222), px::rgb(214, 228, 238),
         px::rgb(156, 182, 206), px::rgb(188, 208, 224),
         px::rgb(226, 234, 242), px::rgb(172, 190, 210),
         px::rgb(62, 82, 84), px::rgb(84, 106, 104), px::rgb(72, 92, 92),
         px::rgb(228, 238, 246),
         px::rgb(188, 204, 218), px::rgb(118, 140, 154)},
    };
    const Pal& p = pals[season];
    uint32_t* buf = out.data();
    constexpr int HORIZON = 132;

    // Sky with a warm/cool sun glow and subtle dither.
    for (int y = 0; y < HORIZON; ++y) {
        float t = static_cast<float>(y) / static_cast<float>(HORIZON);
        for (int x = 0; x < CACHE_W; ++x) {
            uint32_t c = (t < 0.55f)
                             ? px::mix(p.sky_top, p.sky_mid, t / 0.55f)
                             : px::mix(p.sky_mid, p.sky_low,
                                       (t - 0.55f) / 0.45f);
            float dx = static_cast<float>(x) - 318.0f;
            float dy = static_cast<float>(y) - 42.0f;
            float d = std::sqrt(dx * dx + dy * dy);
            if (d < 46.0f) {
                float glow = 1.0f - d / 46.0f;
                c = px::mix(c, p.sun_glow, glow * glow * 0.38f);
            }
            if (d < 15.0f)
                c = px::mix(px::shade(p.sun_glow, 0.95f), p.sun_core, d / 15.0f);
            float n = (px::hash2(x, y) - 0.5f) * 3.0f;
            int r, g, b;
            px::unpack(c, r, g, b);
            c = px::rgb(static_cast<int>(r + n), static_cast<int>(g + n),
                        static_cast<int>(b + n));
            buf[static_cast<size_t>(y) * CACHE_W + x] = c;
        }
    }

    // Distant rolling hills.
    for (int x = 0; x < CACHE_W; ++x) {
        float fx = static_cast<float>(x);
        int y_far = static_cast<int>(112.0f + 9.0f * std::sin(fx * 0.018f + 0.5f) +
                                     4.0f * std::sin(fx * 0.043f + 2.0f));
        int y_near = static_cast<int>(122.0f + 7.0f * std::sin(fx * 0.025f + 1.7f) +
                                      3.0f * std::sin(fx * 0.06f));
        for (int y = std::max(0, y_far); y < HORIZON; ++y)
            buf[static_cast<size_t>(y) * CACHE_W + x] =
                (y == y_far) ? p.hill_far_edge : p.hill_far;
        for (int y = std::max(0, y_near); y < HORIZON; ++y)
            buf[static_cast<size_t>(y) * CACHE_W + x] =
                (y == y_near) ? p.hill_near_edge : p.hill_near;
    }

    // Meadow / snow field.
    for (int y = HORIZON; y < CACHE_H; ++y) {
        float t = static_cast<float>(y - HORIZON) /
                  static_cast<float>(CACHE_H - HORIZON);
        uint32_t base = px::mix(p.ground_top, p.ground_bottom, t);
        for (int x = 0; x < CACHE_W; ++x) {
            int r, g, b;
            px::unpack(base, r, g, b);
            float n = (px::hash2(x, y) - 0.5f) * (season == 3 ? 8.0f : 14.0f);
            buf[static_cast<size_t>(y) * CACHE_W + x] =
                px::rgb(static_cast<int>(r + n), static_cast<int>(g + n),
                        static_cast<int>(b + n * 0.6f));
        }
    }

    if (season == 3) {
        // Soft blue snow drifts in the field.
        for (int i = 0; i < 14; ++i) {
            float cx = px::hash2(i, 211) * CACHE_W;
            float cy = 142.0f + px::hash2(i, 223) * 68.0f;
            px::ellipse(buf, CACHE_W, CACHE_H, cx, cy, 22.0f + px::hash2(i, 227) * 18.0f,
                        3.5f + px::hash2(i, 229) * 2.5f, px::rgb(190, 206, 224), 0.35f);
        }
    }

    // Wooden fence along the back of the garden.
    const int fence_base = 144;
    const uint32_t wood = px::rgb(154, 122, 84);
    const uint32_t wood_dark = px::rgb(112, 86, 58);
    const uint32_t wood_light = px::rgb(184, 150, 106);
    for (int x = 0; x < CACHE_W; ++x) {
        for (int y = fence_base - 17; y < fence_base; ++y) {
            if (y == fence_base - 17 || y == fence_base - 16)
                buf[static_cast<size_t>(y) * CACHE_W + x] = wood_light;
        }
    }
    for (int rail_y : {fence_base - 12, fence_base - 6}) {
        for (int y = rail_y; y < rail_y + 3; ++y) {
            for (int x = 0; x < CACHE_W; ++x) {
                uint32_t c = (y == rail_y) ? wood_light : wood;
                if (y == rail_y + 2) c = wood_dark;
                buf[static_cast<size_t>(y) * CACHE_W + x] = c;
            }
        }
    }
    for (int x = 6; x < CACHE_W; x += 26) {
        for (int y = fence_base - 19; y < fence_base; ++y) {
            for (int dx = 0; dx < 5; ++dx) {
                uint32_t c = (dx == 0) ? wood_light : (dx == 4 ? wood_dark : wood);
                if (y == fence_base - 19) c = wood_light;
                int px_ = x + dx;
                if (px_ >= 0 && px_ < CACHE_W)
                    buf[static_cast<size_t>(y) * CACHE_W + px_] = c;
            }
        }
    }

    if (season == 3) {
        // Snow sitting on the fence top and rails.
        const uint32_t snow = px::rgb(242, 248, 252);
        const uint32_t snow_sh = px::rgb(196, 212, 230);
        for (int x = 0; x < CACHE_W; ++x) {
            int wobble = static_cast<int>(px::hash2(x, 13) * 2.0f);
            buf[static_cast<size_t>(fence_base - 18 - wobble) * CACHE_W + x] = snow;
            buf[static_cast<size_t>(fence_base - 17 - wobble) * CACHE_W + x] = snow;
            buf[static_cast<size_t>(fence_base - 16 - wobble) * CACHE_W + x] = snow_sh;
            for (int rail_y : {fence_base - 12, fence_base - 6}) {
                buf[static_cast<size_t>(rail_y - 1) * CACHE_W + x] = snow;
                if (rail_y - 2 >= 0)
                    buf[static_cast<size_t>(rail_y - 2) * CACHE_W + x] = snow;
            }
        }
        for (int x = 6; x < CACHE_W; x += 26) {
            for (int dx = -2; dx < 7; ++dx) {
                int px_ = x + dx;
                if (px_ < 0 || px_ >= CACHE_W) continue;
                buf[static_cast<size_t>(fence_base - 21) * CACHE_W + px_] = snow;
                buf[static_cast<size_t>(fence_base - 20) * CACHE_W + px_] = snow;
                if (dx >= 0 && dx < 5)
                    buf[static_cast<size_t>(fence_base - 19) * CACHE_W + px_] = snow;
            }
        }
    }

    // Bushes along the fence, tinted for the season with blossoms / autumn
    // speckles / snow caps.
    const int bush_x[] = {34, 118, 214, 306, 366};
    for (int bx : bush_x) {
        int by = fence_base - 2;
        px::ellipse(buf, CACHE_W, CACHE_H, static_cast<float>(bx),
                    static_cast<float>(by), 19.0f, 12.0f, p.bush_dark);
        px::ellipse(buf, CACHE_W, CACHE_H, static_cast<float>(bx - 6),
                    static_cast<float>(by - 4), 12.0f, 9.0f, p.bush_mid);
        px::ellipse(buf, CACHE_W, CACHE_H, static_cast<float>(bx + 8),
                    static_cast<float>(by - 2), 10.0f, 8.0f, p.bush_light);
        px::ellipse(buf, CACHE_W, CACHE_H, static_cast<float>(bx - 9),
                    static_cast<float>(by - 7), 5.0f, 3.0f, p.bush_hi, 0.7f);
        if (season == 0 || season == 1) {
            const int count = (season == 0) ? 8 : 3;
            const uint32_t bc = (season == 0) ? px::rgb(255, 190, 214)
                                              : px::rgb(255, 230, 160);
            for (int i = 0; i < count; ++i) {
                int px_ = bx - 12 + static_cast<int>(px::hash2(bx + i, 41) * 24.0f);
                int py_ = by - 9 + static_cast<int>(px::hash2(bx + i, 43) * 9.0f);
                px::put(buf, CACHE_W, CACHE_H, px_, py_, bc);
                if (i % 2 == 0)
                    px::put(buf, CACHE_W, CACHE_H, px_ + 1, py_, bc);
            }
        } else if (season == 2) {
            const uint32_t lc[3] = {px::rgb(226, 106, 42), px::rgb(240, 176, 60),
                                    px::rgb(186, 70, 36)};
            for (int i = 0; i < 10; ++i) {
                int px_ = bx - 14 + static_cast<int>(px::hash2(bx + i, 47) * 28.0f);
                int py_ = by - 10 + static_cast<int>(px::hash2(bx + i, 49) * 11.0f);
                px::put(buf, CACHE_W, CACHE_H, px_, py_, lc[i % 3]);
            }
        } else {
            px::ellipse(buf, CACHE_W, CACHE_H, static_cast<float>(bx - 5),
                        static_cast<float>(by - 6), 12.0f, 5.5f,
                        px::rgb(236, 244, 250), 0.95f);
            px::ellipse(buf, CACHE_W, CACHE_H, static_cast<float>(bx + 8),
                        static_cast<float>(by - 5), 8.0f, 4.5f,
                        px::rgb(228, 238, 248), 0.95f);
            px::ellipse(buf, CACHE_W, CACHE_H, static_cast<float>(bx - 10),
                        static_cast<float>(by - 9), 4.5f, 2.4f,
                        px::rgb(255, 255, 255), 0.8f);
        }
    }

    // Seasonal meadow detailing.
    if (season != 3) {
        for (int i = 0; i < (season == 2 ? 360 : 460); ++i) {
            float x = px::hash2(i, 17) * CACHE_W;
            float y = 136.0f + px::hash2(i, 29) * (CACHE_H - 138.0f);
            float len = 2.0f + px::hash2(i, 41) * 3.0f;
            uint32_t c = (px::hash2(i, 53) > 0.5f) ? p.tuft_a : p.tuft_b;
            px::line(buf, CACHE_W, CACHE_H, x, y,
                     x + (px::hash2(i, 61) - 0.5f) * 2.0f, y - len, c, 0.55f);
        }
        int speck_count = 0;
        const uint32_t* specks = nullptr;
        static const uint32_t spring_specks[] = {
            px::rgb(255, 250, 220), px::rgb(255, 224, 110),
            px::rgb(255, 170, 200), px::rgb(190, 200, 255)};
        static const uint32_t summer_specks[] = {
            px::rgb(255, 250, 220), px::rgb(255, 224, 100),
            px::rgb(255, 160, 190), px::rgb(255, 190, 90)};
        static const uint32_t autumn_specks[] = {
            px::rgb(240, 176, 72), px::rgb(220, 110, 48),
            px::rgb(250, 220, 140), px::rgb(190, 76, 40)};
        if (season == 0) { speck_count = 95; specks = spring_specks; }
        else if (season == 1) { speck_count = 60; specks = summer_specks; }
        else { speck_count = 44; specks = autumn_specks; }
        for (int i = 0; i < speck_count; ++i) {
            int x = static_cast<int>(px::hash2(i, 71) * CACHE_W);
            int y = 138 + static_cast<int>(px::hash2(i, 83) * (CACHE_H - 140));
            uint32_t c = specks[i % 4];
            px::put(buf, CACHE_W, CACHE_H, x, y, c);
            if (px::hash2(i, 97) > 0.5f)
                px::put(buf, CACHE_W, CACHE_H, x + 1, y, c);
        }
        if (season == 2) {
            // Fallen leaves scattered across the meadow.
            const uint32_t lc[4] = {px::rgb(216, 96, 42), px::rgb(234, 160, 52),
                                    px::rgb(182, 68, 34), px::rgb(244, 190, 78)};
            for (int i = 0; i < 84; ++i) {
                float x = px::hash2(i, 301) * CACHE_W;
                float y = 142.0f + px::hash2(i, 307) * (CACHE_H - 146.0f);
                px::ellipse(buf, CACHE_W, CACHE_H, x, y, 1.6f, 0.9f,
                            lc[i % 4], 0.75f);
            }
        }
    } else {
        // Frosty sparse stems and ice sparkles over the snow.
        for (int i = 0; i < 140; ++i) {
            float x = px::hash2(i, 17) * CACHE_W;
            float y = 136.0f + px::hash2(i, 29) * (CACHE_H - 138.0f);
            float len = 1.5f + px::hash2(i, 41) * 2.5f;
            px::line(buf, CACHE_W, CACHE_H, x, y,
                     x + (px::hash2(i, 61) - 0.5f) * 1.5f, y - len,
                     p.tuft_b, 0.35f);
        }
        const uint32_t ice[3] = {px::rgb(255, 255, 255), px::rgb(222, 238, 252),
                                 px::rgb(198, 220, 240)};
        for (int i = 0; i < 100; ++i) {
            int x = static_cast<int>(px::hash2(i, 71) * CACHE_W);
            int y = 138 + static_cast<int>(px::hash2(i, 83) * (CACHE_H - 140));
            px::put(buf, CACHE_W, CACHE_H, x, y, ice[i % 3]);
            if (px::hash2(i, 97) > 0.6f)
                px::put(buf, CACHE_W, CACHE_H, x + 1, y, ice[(i + 1) % 3]);
        }
    }
}

void FlowerMagnifierEffect::plant_stage(const Plant& p, float& growth,
                                        float& bloom) const {
    float yp = std::fmod(time_ / SEASON_LEN + p.life_offset, 4.0f);
    if (yp < 0.0f) yp += 4.0f;
    if (yp < 0.85f)
        growth = 0.10f + 0.90f * px::smoothstep(yp / 0.85f);
    else if (yp < 2.55f)
        growth = 1.0f;
    else if (yp < 3.30f)
        growth = 1.0f - 0.86f * px::smoothstep((yp - 2.55f) / 0.75f);
    else
        growth = 0.14f;

    if (yp < 0.35f) bloom = 0.0f;
    else if (yp < 0.95f) bloom = px::smoothstep((yp - 0.35f) / 0.60f);
    else if (yp < 2.15f) bloom = 1.0f;
    else if (yp < 2.75f) bloom = 1.0f - px::smoothstep((yp - 2.15f) / 0.60f);
    else bloom = 0.0f;

    // Cutting a flower resets its grow animation; it shoots back up and
    // re-blooms over a couple of seconds without waiting for next spring.
    float anim = px::smoothstep(std::clamp(p.grow_anim, 0.0f, 1.0f));
    growth *= 0.06f + 0.94f * anim;
    bloom *= px::smoothstep(std::clamp((anim - 0.35f) / 0.65f, 0.0f, 1.0f));
}

void FlowerMagnifierEffect::stem_point(const Plant& p, float t, float sway,
                                       float growth, float& out_x,
                                       float& out_y) const {
    float bend = std::sin(time_ * p.sway_speed * 0.7f + p.sway_phase + t * 2.0f) *
                 p.sway_amp * 0.25f * t;
    out_x = p.x + sway * t * t + bend;
    out_y = p.base_y - p.height * growth * t;
}

void FlowerMagnifierEffect::draw_plant(const Plant& p) {
    float growth, bloom;
    plant_stage(p, growth, bloom);
    if (growth <= 0.055f) return;

    auto w = season_weights();
    uint32_t* buf = cache_.data();
    float autumn = w[2], winter = w[3];
    float sway = std::sin(time_ * p.sway_speed + p.sway_phase) * p.sway_amp *
                 (0.35f + 0.65f * growth);

    // Soft ground shadow.
    float sh = 0.5f + 0.5f * growth;
    px::ellipse(buf, CACHE_W, CACHE_H, p.x, p.base_y + 1.0f, 9.0f * p.scale * sh,
                2.6f * p.scale * sh, px::rgb(24, 52, 26), 0.35f * growth);

    // Seasonal leaf colour, with per-plant autumn variation.
    float ph = px::hash2(static_cast<int>(p.x * 7.0f),
                         static_cast<int>(p.base_y));
    uint32_t sp_leaf = px::mix(px::rgb(66, 148, 60), px::rgb(96, 172, 74), ph);
    uint32_t su_leaf = px::mix(px::rgb(44, 118, 48), px::rgb(70, 142, 58), ph);
    uint32_t au_leaf = ph < 0.34f ? px::rgb(208, 92, 44)
                       : ph < 0.68f ? px::rgb(226, 156, 50)
                                    : px::rgb(178, 72, 36);
    uint32_t wi_leaf = px::mix(px::rgb(102, 120, 104), px::rgb(126, 142, 122), ph);
    uint32_t leaf_col = season_mix(w, sp_leaf, su_leaf, au_leaf, wi_leaf);

    // Leaves.
    if (growth > 0.22f) {
        int leaf_count = (growth > 0.5f) ? 3 : 2;
        for (int i = 0; i < leaf_count; ++i) {
            float t = 0.22f + i * 0.20f;
            int side = (i % 2 == 0) ? 1 : -1;
            float sx, sy;
            stem_point(p, t, sway, growth, sx, sy);
            float wobble = 0.25f * std::sin(time_ * 1.1f + p.leaf_phase + i * 1.7f);
            float angle = (side > 0) ? (-0.45f + wobble)
                                     : (3.14159265f + 0.45f - wobble);
            float lscale = p.scale * (0.55f + 0.45f * growth);
            float len = (10.0f + 4.0f * t) * lscale;
            float max_w = (3.2f + 1.0f * t) * lscale;
            float keep_alpha =
                1.0f - 0.25f * autumn *
                           px::hash2(static_cast<int>(p.x) + i, 131);
            draw_leaf_shape(buf, CACHE_W, CACHE_H, sx, sy, angle, len, max_w,
                            leaf_col, 0.92f * keep_alpha);
        }
    }

    // Stem.
    const int segs = 8;
    float prev_x = p.x, prev_y = p.base_y;
    uint32_t stem_col = season_mix(w, px::rgb(46, 104, 42), px::rgb(38, 94, 40),
                                   px::rgb(112, 90, 48), px::rgb(128, 120, 102));
    uint32_t stem_hi = season_mix(w, px::rgb(86, 150, 66), px::rgb(72, 140, 60),
                                  px::rgb(150, 124, 68), px::rgb(186, 190, 182));
    float stem_scale = p.scale * (0.55f + 0.45f * growth);
    for (int s = 1; s <= segs; ++s) {
        float t = static_cast<float>(s) / segs;
        float nx, ny;
        stem_point(p, t, sway, growth, nx, ny);
        px::capsule(buf, CACHE_W, CACHE_H, prev_x, prev_y, nx, ny,
                    1.35f * stem_scale, stem_col);
        px::capsule(buf, CACHE_W, CACHE_H, prev_x - 0.5f, prev_y, nx - 0.5f,
                    ny, 0.65f * stem_scale, stem_hi, 0.75f);
        prev_x = nx;
        prev_y = ny;
    }

    // Bloom head / bud / dried seed head.
    float hx, hy;
    stem_point(p, 1.0f, sway, growth, hx, hy);
    float base_head = (p.species == 5) ? 30.0f : 28.0f;
    float head_size = base_head * p.scale * (0.55f + 0.45f * growth);

    if (bloom > 0.02f) {
        px::ellipse(buf, CACHE_W, CACHE_H, hx, hy + head_size * 0.10f,
                    head_size * 0.20f, head_size * 0.24f, px::rgb(52, 118, 48),
                    0.95f);
        if (bloom < 0.30f) {
            px::ellipse(buf, CACHE_W, CACHE_H, hx, hy - head_size * 0.04f,
                        head_size * 0.13f, head_size * 0.20f,
                        px::rgb(70, 138, 58), 0.95f);
        }
        int size = std::max(2, static_cast<int>(
                                    head_size * (0.22f + 0.78f * bloom) + 0.5f));
        const Texture& tex = textures_.flower(p.species);
        int tex_w = tex.width();
        int tex_h = tex.height();
        if (tex_w > 0 && tex_h > 0) {
            int left = static_cast<int>(hx - size * 0.5f);
            int top = static_cast<int>(hy - size * 0.5f);
            for (int py = top; py < top + size; ++py) {
                if (py < 0 || py >= CACHE_H) continue;
                int ty = (py - top) * tex_h / size;
                if (ty < 0 || ty >= tex_h) continue;
                for (int px_ = left; px_ < left + size; ++px_) {
                    if (px_ < 0 || px_ >= CACHE_W) continue;
                    int tx = (px_ - left) * tex_w / size;
                    if (tx < 0 || tx >= tex_w) continue;
                    uint32_t c = tex.pixel(tx, ty);
                    if ((c & 0xFF000000) == 0) continue;
                    buf[static_cast<size_t>(py) * CACHE_W + px_] = c;
                }
            }
        }
    } else if (growth > 0.16f) {
        uint32_t pod_col = season_mix(w, px::rgb(70, 138, 58), px::rgb(60, 126, 54),
                                      px::rgb(116, 88, 48), px::rgb(126, 116, 96));
        if (autumn + winter > 0.05f) {
            px::ellipse(buf, CACHE_W, CACHE_H, hx, hy, head_size * 0.13f,
                        head_size * 0.19f, pod_col, 0.95f);
            for (int i = 0; i < 5; ++i) {
                float a = -1.5707963f + (i - 2) * 0.42f;
                px::capsule(buf, CACHE_W, CACHE_H, hx, hy,
                            hx + std::cos(a) * head_size * 0.24f,
                            hy + std::sin(a) * head_size * 0.24f, 0.55f,
                            px::shade(pod_col, 1.15f), 0.9f);
            }
            px::ellipse(buf, CACHE_W, CACHE_H, hx - 0.6f, hy - 0.6f,
                        head_size * 0.05f, head_size * 0.07f,
                        px::shade(pod_col, 1.3f), 0.65f);
            if (winter > 0.02f)
                px::ellipse(buf, CACHE_W, CACHE_H, hx, hy - head_size * 0.16f,
                            head_size * 0.14f, head_size * 0.07f,
                            px::rgb(240, 247, 252), winter * 0.85f);
        } else {
            px::ellipse(buf, CACHE_W, CACHE_H, hx, hy - head_size * 0.04f,
                        head_size * 0.13f, head_size * 0.20f, pod_col, 0.95f);
            px::ellipse(buf, CACHE_W, CACHE_H, hx - head_size * 0.04f,
                        hy - head_size * 0.08f, head_size * 0.05f,
                        head_size * 0.08f, px::shade(pod_col, 1.25f), 0.65f);
        }
    }
}

void FlowerMagnifierEffect::draw_butterfly(const Butterfly& b) {
    auto w = season_weights();
    float act = w[0] + w[1] + w[2] * 0.45f;
    if (act < 0.06f) return;
    float a = std::clamp(act, 0.0f, 1.0f);
    uint32_t* buf = cache_.data();
    float bx = b.base_x + std::sin(time_ * b.speed + b.phase) * b.amp_x;
    float by = b.base_y + std::sin(time_ * b.speed * 1.7f + b.phase * 1.3f) * b.amp_y;
    float flap = std::sin(time_ * 14.0f + b.phase);
    float spread = 0.35f + 0.65f * std::abs(flap);
    float s = b.size;

    px::ellipse(buf, CACHE_W, CACHE_H, bx - s * 0.70f, by - s * 0.20f,
                s * 0.90f, s * 0.70f * spread, b.color1, 0.90f * a);
    px::ellipse(buf, CACHE_W, CACHE_H, bx + s * 0.70f, by - s * 0.20f,
                s * 0.90f, s * 0.70f * spread, b.color1, 0.90f * a);
    px::ellipse(buf, CACHE_W, CACHE_H, bx - s * 0.55f, by + s * 0.45f,
                s * 0.65f, s * 0.55f * spread, b.color2, 0.85f * a);
    px::ellipse(buf, CACHE_W, CACHE_H, bx + s * 0.55f, by + s * 0.45f,
                s * 0.65f, s * 0.55f * spread, b.color2, 0.85f * a);
    px::capsule(buf, CACHE_W, CACHE_H, bx, by - s * 0.55f, bx, by + s * 0.55f,
                s * 0.18f, px::rgb(40, 30, 25), 0.95f * a);
    px::line(buf, CACHE_W, CACHE_H, bx, by - s * 0.5f, bx - s * 0.45f,
             by - s * 0.95f, px::rgb(40, 30, 25), 0.8f * a);
    px::line(buf, CACHE_W, CACHE_H, bx, by - s * 0.5f, bx + s * 0.45f,
             by - s * 0.95f, px::rgb(40, 30, 25), 0.8f * a);
}

void FlowerMagnifierEffect::draw_clouds() {
    auto w = season_weights();
    uint32_t c_hi = season_mix(w, px::rgb(255, 255, 255), px::rgb(255, 255, 255),
                               px::rgb(255, 246, 228), px::rgb(238, 244, 250));
    uint32_t c_sh = season_mix(w, px::rgb(160, 194, 224), px::rgb(140, 186, 220),
                               px::rgb(196, 178, 166), px::rgb(168, 184, 204));
    uint32_t* buf = cache_.data();
    for (const auto& c : clouds_) {
        float x = std::fmod(c.x + time_ * c.speed,
                            static_cast<float>(CACHE_W + 100)) - 50.0f;
        float y = c.y;
        float s = c.scale;
        px::ellipse(buf, CACHE_W, CACHE_H, x, y + 5.0f * s, 28.0f * s, 8.0f * s,
                    c_sh, 0.25f);
        px::ellipse(buf, CACHE_W, CACHE_H, x, y, 26.0f * s, 10.0f * s, c_hi, 0.72f);
        px::ellipse(buf, CACHE_W, CACHE_H, x - 18.0f * s, y + 3.0f * s,
                    16.0f * s, 8.0f * s, c_hi, 0.72f);
        px::ellipse(buf, CACHE_W, CACHE_H, x + 18.0f * s, y + 2.0f * s,
                    18.0f * s, 9.0f * s, c_hi, 0.72f);
        px::ellipse(buf, CACHE_W, CACHE_H, x + 4.0f * s, y - 6.0f * s,
                    16.0f * s, 9.0f * s, c_hi, 0.72f);
    }
}

void FlowerMagnifierEffect::vine_point(const Vine& v, float t, float& out_x,
                                       float& out_y) const {
    if (v.kind == 0) {
        float env = 0.35f + 0.65f * t;
        float wave = std::sin(t * v.freq * TAU + v.phase) * v.amp * env +
                     std::sin(t * v.freq * TAU * 2.3f + v.phase * 1.7f) *
                         v.amp * 0.30f;
        float sway = std::sin(time_ * 0.8f + v.phase + t * 2.4f) *
                     (0.7f + 1.2f * t);
        float x = v.base_x + v.dir * (t * v.drift) + wave + sway;
        if (v.dir > 0.0f)
            x = std::clamp(x, 1.0f, 60.0f);
        else
            x = std::clamp(x, static_cast<float>(CACHE_W - 60),
                           static_cast<float>(CACHE_W - 1));
        out_x = x;
        out_y = v.base_y - v.length * t;
    } else {
        // Hanging enredadera trailing down from the top edge.
        float env = 0.25f + 0.75f * t;
        float wave = std::sin(t * v.freq * TAU + v.phase) * v.amp * env;
        float sway = std::sin(time_ * 0.9f + v.phase + t * 2.0f) *
                     (0.45f + 1.05f * t);
        out_x = std::clamp(v.base_x + wave + sway + v.dir * t * 5.0f, 1.0f,
                           static_cast<float>(CACHE_W - 1));
        out_y = v.base_y + v.length * t;
    }
}

void FlowerMagnifierEffect::draw_vines() {
    auto w = season_weights();
    float spring = w[0], summer = w[1], autumn = w[2], winter = w[3];
    uint32_t* buf = cache_.data();

    uint32_t stem_dark = season_mix(w, px::rgb(48, 104, 44), px::rgb(34, 82, 38),
                                    px::rgb(112, 76, 38), px::rgb(86, 94, 92));
    uint32_t stem_hi = season_mix(w, px::rgb(96, 158, 74), px::rgb(74, 140, 62),
                                  px::rgb(164, 120, 62), px::rgb(176, 192, 196));
    uint32_t leaf_tip = season_mix(w, px::rgb(96, 170, 72), px::rgb(74, 146, 64),
                                   px::rgb(196, 124, 50), px::rgb(150, 170, 164));
    const uint32_t snow = px::rgb(240, 247, 252);

    for (const auto& v : vines_) {
        float g = (vine_growth_ - v.delay) / std::max(0.05f, 1.0f - v.delay);
        g = std::clamp(g, 0.0f, 1.0f) *
            std::clamp(v.regrow, 0.0f, 1.0f);
        if (g <= 0.015f) continue;

        // Stem.
        const int steps = std::max(2, static_cast<int>(std::ceil(g * 36.0f)));
        float prev_x, prev_y;
        vine_point(v, 0.0f, prev_x, prev_y);
        for (int s = 1; s <= steps; ++s) {
            float t = g * static_cast<float>(s) / static_cast<float>(steps);
            float nx, ny;
            vine_point(v, t, nx, ny);
            float thick = v.thickness * (1.0f - 0.35f * t);
            px::capsule(buf, CACHE_W, CACHE_H, prev_x, prev_y, nx, ny, thick,
                        stem_dark);
            px::capsule(buf, CACHE_W, CACHE_H, prev_x - 0.45f, prev_y - 0.35f,
                        nx - 0.45f, ny - 0.35f, thick * 0.42f, stem_hi, 0.6f);
            if (winter > 0.02f)
                px::capsule(buf, CACHE_W, CACHE_H, prev_x, prev_y - thick * 0.75f,
                            nx, ny - thick * 0.75f, thick * 0.42f, snow,
                            winter * 0.8f);
            prev_x = nx;
            prev_y = ny;
        }

        // Leaves, blossoms, berries and snow caps along the grown part.
        const int leaf_slots =
            (v.kind == 0)
                ? std::max(8, static_cast<int>(v.length / 10.0f))
                : std::max(5, static_cast<int>(v.length / 8.5f));
        for (int k = 2; k < leaf_slots; ++k) {
            float t = static_cast<float>(k) / static_cast<float>(leaf_slots);
            if (t > g - 0.01f) break;
            float p0x, p0y, p1x, p1y;
            vine_point(v, t, p0x, p0y);
            vine_point(v, std::min(g, t + 0.01f), p1x, p1y);
            float tang = std::atan2(p1y - p0y, p1x - p0x);
            if (p1x == p0x && p1y == p0y) tang = -1.5707963f;
            float side = (k % 2 == 0) ? 1.0f : -1.0f;
            float jitter = px::hash2(static_cast<int>(v.seed) + k, 17);
            float leaf_angle = tang + side * (0.75f + 0.45f * jitter) +
                               std::sin(time_ * 1.3f + v.phase + k * 0.9f) * 0.12f;
            float leaf_len = (3.4f + 2.2f * jitter) * (1.0f - 0.22f * t);
            float leaf_hw = leaf_len * 0.42f;

            float keep = 1.0f - 0.22f * autumn - 0.35f * winter;
            bool has_leaf = jitter <= keep;
            uint32_t sp = px::mix(px::rgb(78, 156, 64), px::rgb(108, 180, 78), jitter);
            uint32_t su = px::mix(px::rgb(44, 116, 48), px::rgb(72, 144, 60), jitter);
            uint32_t au = jitter < 0.34f ? px::rgb(206, 86, 42)
                          : jitter < 0.68f ? px::rgb(224, 152, 48)
                                           : px::rgb(176, 70, 34);
            uint32_t wi = px::mix(px::rgb(74, 104, 94), px::rgb(104, 134, 120), jitter);
            uint32_t leaf_col = season_mix(w, sp, su, au, wi);
            float lx = p0x + std::cos(leaf_angle) * 1.2f;
            float ly = p0y + std::sin(leaf_angle) * 1.2f;
            if (has_leaf) {
                draw_leaf_shape(buf, CACHE_W, CACHE_H, lx, ly, leaf_angle,
                                leaf_len, leaf_hw, leaf_col, 0.96f);
                if (winter > 0.03f) {
                    float cu = 0.45f;
                    float scx = lx + std::cos(leaf_angle) * leaf_len * cu;
                    float scy = ly + std::sin(leaf_angle) * leaf_len * cu -
                                leaf_hw * 0.5f;
                    px::ellipse(buf, CACHE_W, CACHE_H, scx, scy, leaf_len * 0.28f,
                                leaf_hw * 0.45f, snow, winter * 0.85f);
                }
            }

            float blossom_alpha =
                std::clamp(spring * 0.95f + summer * 0.35f, 0.0f, 1.0f);
            if (blossom_alpha > 0.05f && (k % 4 == 0) &&
                px::hash2(static_cast<int>(v.seed) + k, 43) > 0.28f) {
                float bx = p0x - std::cos(tang) * 2.0f +
                           std::sin(tang) * side * 2.0f;
                float by = p0y - std::sin(tang) * 2.0f -
                           std::cos(tang) * side * 2.0f;
                float pick = px::hash2(static_cast<int>(v.seed) + k, 61);
                uint32_t pc = pick < 0.34f ? px::rgb(255, 176, 205)
                              : pick < 0.67f ? px::rgb(255, 246, 232)
                                             : px::rgb(252, 214, 128);
                float pr = 1.15f + 0.55f * jitter;
                for (int pet = 0; pet < 5; ++pet) {
                    float a = pet * (TAU / 5.0f) + v.phase;
                    px::circle(buf, CACHE_W, CACHE_H, bx + std::cos(a) * pr,
                               by + std::sin(a) * pr, pr * 0.75f, pc,
                               blossom_alpha * 0.9f);
                }
                px::circle(buf, CACHE_W, CACHE_H, bx, by, pr * 0.6f,
                           px::rgb(252, 214, 92), blossom_alpha);
            }

            if (autumn > 0.08f && (k % 5 == 0) &&
                px::hash2(static_cast<int>(v.seed) + k, 77) > 0.35f) {
                uint32_t bc = (k % 2 == 0) ? px::rgb(226, 70, 54)
                                           : px::rgb(244, 128, 44);
                px::circle(buf, CACHE_W, CACHE_H, p0x + std::cos(tang) * 1.8f,
                           p0y + std::sin(tang) * 1.8f, 1.25f, bc, autumn * 0.95f);
                px::circle(buf, CACHE_W, CACHE_H,
                           p0x + std::cos(tang) * 3.0f + 1.0f,
                           p0y + std::sin(tang) * 3.0f + 1.2f, 1.05f, bc,
                           autumn * 0.9f);
            }
        }

        // Growing-tip bud and a little curling tendril.
        float tx, ty, nx2, ny2;
        vine_point(v, g, tx, ty);
        vine_point(v, std::max(0.0f, g - 0.02f), nx2, ny2);
        float tang = std::atan2(ty - ny2, tx - nx2);
        if (tx == nx2 && ty == ny2)
            tang = (v.kind == 0) ? -1.5707963f
                                 : (v.dir > 0.0f ? 0.0f : 3.14159265f);
        float sgn = (static_cast<int>(v.seed) % 2 == 0) ? 1.0f : -1.0f;
        float base_cx = tx + std::cos(tang) * 2.5f;
        float base_cy = ty + std::sin(tang) * 2.5f;
        float px_ = tx, py_ = ty;
        for (int i = 1; i <= 8; ++i) {
            float a = tang + sgn * i * 0.55f;
            float r = 1.0f + i * 0.36f;
            float qx = base_cx + std::cos(a) * r * 0.7f;
            float qy = base_cy + std::sin(a) * r * 0.7f;
            px::capsule(buf, CACHE_W, CACHE_H, px_, py_, qx, qy, 0.42f,
                        stem_hi, 0.85f);
            px_ = qx;
            py_ = qy;
        }
        px::circle(buf, CACHE_W, CACHE_H, tx, ty, 1.15f, leaf_tip, 0.9f);
    }
}

void FlowerMagnifierEffect::init_particles() {
    particles_.clear();
    const uint32_t petal_cols[] = {
        px::rgb(255, 190, 214), px::rgb(255, 224, 236),
        px::rgb(255, 246, 250), px::rgb(255, 206, 180)};
    for (int i = 0; i < 28; ++i) {
        Particle p;
        p.kind = 0;
        p.x = util::rand_float(0.0f, CACHE_W);
        p.y = util::rand_float(0.0f, CACHE_H);
        p.vx = util::rand_float(14.0f, 30.0f);
        p.vy = util::rand_float(5.0f, 12.0f);
        p.phase = util::rand_float(0.0f, TAU);
        p.spin = util::rand_float(1.4f, 3.0f);
        p.size = util::rand_float(1.5f, 2.8f);
        p.color = petal_cols[util::rand_int(0, 3)];
        particles_.push_back(p);
    }
    const uint32_t leaf_cols[] = {
        px::rgb(214, 94, 42), px::rgb(232, 150, 46),
        px::rgb(182, 68, 34), px::rgb(240, 178, 66)};
    for (int i = 0; i < 22; ++i) {
        Particle p;
        p.kind = 1;
        p.x = util::rand_float(0.0f, CACHE_W);
        p.y = util::rand_float(0.0f, CACHE_H);
        p.vx = util::rand_float(8.0f, 22.0f);
        p.vy = util::rand_float(11.0f, 22.0f);
        p.phase = util::rand_float(0.0f, TAU);
        p.spin = util::rand_float(1.0f, 2.4f);
        p.size = util::rand_float(2.6f, 4.4f);
        p.color = leaf_cols[util::rand_int(0, 3)];
        particles_.push_back(p);
    }
    for (int i = 0; i < 90; ++i) {
        Particle p;
        p.kind = 2;
        p.x = util::rand_float(0.0f, CACHE_W);
        p.y = util::rand_float(0.0f, CACHE_H);
        p.vx = util::rand_float(-5.0f, 9.0f);
        p.vy = util::rand_float(10.0f, 25.0f);
        p.phase = util::rand_float(0.0f, TAU);
        p.spin = util::rand_float(0.5f, 1.5f);
        p.size = util::rand_float(0.8f, 2.1f);
        p.color = (i % 2 == 0) ? px::rgb(250, 252, 255)
                               : px::rgb(210, 230, 248);
        particles_.push_back(p);
    }
}

void FlowerMagnifierEffect::update_particles(float dt) {
    for (auto& p : particles_) {
        if (p.kind == 0) {
            p.x += (p.vx + std::sin(time_ * 2.2f + p.phase) * 6.0f) * dt;
            p.y += (p.vy + std::cos(time_ * 1.7f + p.phase) * 3.0f) * dt;
            if (p.x > CACHE_W + 8) {
                p.x = -8.0f;
                p.y = util::rand_float(-10.0f, CACHE_H * 0.8f);
            }
            if (p.y > CACHE_H + 6) {
                p.y = -6.0f;
                p.x = util::rand_float(-10.0f, CACHE_W);
            }
        } else if (p.kind == 1) {
            p.x += (p.vx + std::sin(time_ * 1.6f + p.phase) * 10.0f) * dt;
            p.y += p.vy * dt;
            if (p.y > CACHE_H + 10) {
                p.y = -10.0f;
                p.x = util::rand_float(-10.0f, CACHE_W);
            }
            if (p.x > CACHE_W + 12) p.x = -12.0f;
            else if (p.x < -12) p.x = CACHE_W + 12.0f;
        } else {
            p.x += (p.vx + std::sin(time_ * 1.2f + p.phase) * 8.0f) * dt;
            p.y += p.vy * dt;
            if (p.y > CACHE_H + 4) {
                p.y = -4.0f;
                p.x = util::rand_float(0.0f, CACHE_W);
            }
            if (p.x > CACHE_W + 4) p.x = -4.0f;
            else if (p.x < -4) p.x = CACHE_W + 4.0f;
        }
    }
}

void FlowerMagnifierEffect::draw_particles() {
    auto w = season_weights();
    float pa = w[0];
    float la = w[2];
    float sa = w[3];
    if (pa < 0.02f && la < 0.02f && sa < 0.02f) return;
    uint32_t* buf = cache_.data();
    for (const auto& p : particles_) {
        if (p.kind == 0 && pa > 0.02f) {
            float wob = std::sin(time_ * p.spin + p.phase);
            px::ellipse(buf, CACHE_W, CACHE_H, p.x, p.y, p.size,
                        p.size * (0.30f + 0.35f * std::abs(wob)), p.color,
                        pa * 0.88f);
        } else if (p.kind == 1 && la > 0.02f) {
            float ang = time_ * p.spin + p.phase;
            draw_leaf_shape(buf, CACHE_W, CACHE_H, p.x, p.y, ang, p.size * 2.1f,
                            p.size * 0.55f, p.color, la * 0.9f);
        } else if (p.kind == 2 && sa > 0.02f) {
            px::circle(buf, CACHE_W, CACHE_H, p.x, p.y, p.size, p.color,
                       sa * 0.82f);
            if (p.size > 1.45f)
                px::circle(buf, CACHE_W, CACHE_H, p.x - p.size * 0.3f,
                           p.y - p.size * 0.3f, p.size * 0.4f,
                           px::rgb(255, 255, 255), sa * 0.85f);
        }
    }
}

void FlowerMagnifierEffect::draw_foreground_grass() {
    auto w = season_weights();
    uint32_t* buf = cache_.data();
    uint32_t blade_a = season_mix(w, px::rgb(44, 96, 46), px::rgb(36, 88, 40),
                                  px::rgb(136, 104, 52), px::rgb(212, 224, 236));
    uint32_t blade_b = season_mix(w, px::rgb(70, 130, 58), px::rgb(56, 116, 50),
                                  px::rgb(170, 138, 62), px::rgb(164, 182, 202));
    float blade_alpha = 0.92f * (1.0f - 0.72f * w[3]);
    if (blade_alpha > 0.06f) {
        for (int i = 0; i < 72; ++i) {
            float x = i * static_cast<float>(CACHE_W) / 72.0f +
                      (px::hash2(i, 3) - 0.5f) * 4.0f;
            float h = 8.0f + 16.0f * px::hash2(i, 7);
            float phase = px::hash2(i, 11) * TAU;
            float sway = std::sin(time_ * 1.2f + phase) * 3.0f;
            uint32_t c = px::mix(blade_a, blade_b, px::hash2(i, 13));
            px::capsule(buf, CACHE_W, CACHE_H, x, static_cast<float>(CACHE_H + 2),
                        x + sway, static_cast<float>(CACHE_H) - h, 1.0f, c,
                        blade_alpha);
        }
    }
    if (w[3] > 0.03f) {
        const uint32_t snow_hi = px::rgb(244, 249, 254);
        const uint32_t snow_sh = px::rgb(206, 220, 234);
        for (int x = 0; x < CACHE_W; ++x) {
            float fx = static_cast<float>(x);
            int h = static_cast<int>(5.0f + 4.0f * std::sin(fx * 0.035f + 0.7f) +
                                     2.5f * std::sin(fx * 0.09f + 2.1f));
            for (int y = CACHE_H - h; y < CACHE_H; ++y) {
                float t = static_cast<float>(y - (CACHE_H - h)) /
                          static_cast<float>(std::max(1, h));
                px::blend(buf, CACHE_W, CACHE_H, x, y,
                          px::mix(snow_hi, snow_sh, t), w[3] * 0.92f);
            }
            px::blend(buf, CACHE_W, CACHE_H, x, CACHE_H - h,
                      px::rgb(255, 255, 255), w[3] * 0.65f);
        }
    }
}

bool FlowerMagnifierEffect::handles_key(KeySymbol ks) const {
    return gamekeys::is_movement_key(ks);
}

void FlowerMagnifierEffect::on_key(KeySymbol ks, bool press) {
    if (!press) return;
    int dx = 0, dy = 0;
    if (gamekeys::is_left(ks)) dx = -1;
    else if (gamekeys::is_right(ks)) dx = 1;
    else if (gamekeys::is_up(ks)) dy = -1;
    else if (gamekeys::is_down(ks)) dy = 1;
    else return;
    bug_hop(dx, dy);
}

void FlowerMagnifierEffect::plant_head(const Plant& p, float& hx,
                                       float& hy) const {
    float growth, bloom;
    plant_stage(p, growth, bloom);
    float sway = std::sin(time_ * p.sway_speed + p.sway_phase) * p.sway_amp;
    stem_point(p, 1.0f, sway, growth, hx, hy);
}

void FlowerMagnifierEffect::bug_hop(int dx_dir, int dy_dir) {
    if (bug_.jumping || bug_.cooldown > 0.0f) return;

    if (!bug_.active) {
        // Wake the bug on the bloomed flower nearest the middle of the
        // garden, then immediately hop in the requested direction.
        int start = -1;
        float best = 1e9f;
        for (size_t i = 0; i < plants_.size(); ++i) {
            float growth, bloom;
            plant_stage(plants_[i], growth, bloom);
            if (growth < 0.35f || bloom < 0.25f) continue;
            float hx, hy;
            plant_head(plants_[i], hx, hy);
            float d = (hx - CACHE_W * 0.5f) * (hx - CACHE_W * 0.5f) +
                      (hy - 130.0f) * (hy - 130.0f) * 0.3f;
            if (d < best) { best = d; start = static_cast<int>(i); }
        }
        if (start < 0) return;
        bug_.active = true;
        bug_.plant = start;
        bug_.jumping = false;
        bug_.cooldown = 0.0f;
        bug_.phase = util::rand_float(0.0f, TAU);
        plant_head(plants_[static_cast<size_t>(start)], bug_.x, bug_.y);
    }

    if (bug_.plant < 0 ||
        bug_.plant >= static_cast<int>(plants_.size())) {
        bug_.active = false;
        return;
    }

    float bx, by;
    plant_head(plants_[static_cast<size_t>(bug_.plant)], bx, by);
    int best_i = -1;
    float best_score = 1e9f;
    for (size_t i = 0; i < plants_.size(); ++i) {
        if (static_cast<int>(i) == bug_.plant) continue;
        float growth, bloom;
        plant_stage(plants_[i], growth, bloom);
        if (growth < 0.35f || bloom < 0.12f) continue;
        float hx, hy;
        plant_head(plants_[i], hx, hy);
        float dx = hx - bx;
        float dy = hy - by;
        float along = dx * dx_dir + dy * dy_dir;
        if (along < 4.0f) continue;
        float perp = std::abs(dx * dy_dir - dy * dx_dir);
        float score = along + perp * 1.7f;
        if (score < best_score) {
            best_score = score;
            best_i = static_cast<int>(i);
        }
    }
    if (best_i < 0) {
        bug_.facing = dx_dir > 0 ? 1.0f : (dx_dir < 0 ? -1.0f : bug_.facing);
        return;
    }

    float tx, ty;
    plant_head(plants_[static_cast<size_t>(best_i)], tx, ty);
    bug_.sx = bx;
    bug_.sy = by;
    bug_.x = bx;
    bug_.y = by;
    bug_.target = best_i;
    bug_.jumping = true;
    bug_.jump_t = 0.0f;
    float dist = std::sqrt((tx - bx) * (tx - bx) + (ty - by) * (ty - by));
    bug_.jump_dur = std::clamp(dist / 78.0f, 0.28f, 0.58f);
    bug_.facing = (tx >= bx) ? 1.0f : -1.0f;
}

void FlowerMagnifierEffect::bug_rehost() {
    if (!bug_.active) return;
    int best_i = -1;
    float best_d = 1e9f;
    for (size_t i = 0; i < plants_.size(); ++i) {
        float growth, bloom;
        plant_stage(plants_[i], growth, bloom);
        if (growth < 0.18f) continue;
        float hx, hy;
        plant_head(plants_[i], hx, hy);
        float d = (hx - bug_.x) * (hx - bug_.x) +
                  (hy - bug_.y) * (hy - bug_.y);
        if (d < best_d) { best_d = d; best_i = static_cast<int>(i); }
    }
    if (best_i < 0) {
        bug_.active = false;
        bug_.plant = -1;
        bug_.target = -1;
        bug_.jumping = false;
        return;
    }
    bug_.plant = best_i;
    bug_.target = -1;
    bug_.jumping = false;
    plant_head(plants_[static_cast<size_t>(best_i)], bug_.x, bug_.y);
}

void FlowerMagnifierEffect::update_bug(float dt) {
    if (!bug_.active) return;
    if (bug_.cooldown > 0.0f) bug_.cooldown -= dt;
    bug_.phase += dt * 6.5f;

    auto w = season_weights();
    if (w[3] > 0.65f) {
        bug_.active = false;
        return;
    }
    if (bug_.plant < 0 ||
        bug_.plant >= static_cast<int>(plants_.size())) {
        bug_rehost();
        if (!bug_.active) return;
    }

    if (bug_.jumping) {
        if (bug_.target < 0 ||
            bug_.target >= static_cast<int>(plants_.size())) {
            bug_.jumping = false;
            bug_rehost();
            return;
        }
        bug_.jump_t += dt;
        float t = std::clamp(bug_.jump_t / std::max(0.05f, bug_.jump_dur),
                             0.0f, 1.0f);
        float tx, ty;
        plant_head(plants_[static_cast<size_t>(bug_.target)], tx, ty);
        float dx = tx - bug_.sx;
        float dy = ty - bug_.sy;
        float dist = std::sqrt(dx * dx + dy * dy);
        float arc = 10.0f + dist * 0.12f;
        float e = px::smoothstep(t);
        bug_.x = px::lerp(bug_.sx, tx, e);
        bug_.y = px::lerp(bug_.sy, ty, e) - arc * 4.0f * t * (1.0f - t);
        if (t >= 1.0f) {
            bug_.plant = bug_.target;
            bug_.jumping = false;
            bug_.cooldown = 0.08f;
            bug_.x = tx;
            bug_.y = ty;
        }
    } else {
        float growth, bloom;
        plant_stage(plants_[static_cast<size_t>(bug_.plant)], growth, bloom);
        if (growth < 0.12f) {
            bug_.active = false;
            return;
        }
        float hx, hy;
        plant_head(plants_[static_cast<size_t>(bug_.plant)], hx, hy);
        bug_.x = hx;
        bug_.y = hy + std::sin(bug_.phase) * 0.4f;
    }
}

void FlowerMagnifierEffect::draw_bug() {
    if (!bug_.active) return;
    uint32_t* buf = cache_.data();
    float x = bug_.x;
    float y = bug_.y - 2.6f;
    float f = bug_.facing;

    if (bug_.jumping) {
        float flap = 0.6f + 0.4f * std::sin(time_ * 42.0f);
        px::ellipse(buf, CACHE_W, CACHE_H, x - 1.2f, y - 2.2f, 2.2f, 1.1f * flap,
                    px::rgb(238, 246, 255), 0.65f);
        px::ellipse(buf, CACHE_W, CACHE_H, x + 1.2f, y - 2.2f, 2.2f, 1.1f * flap,
                    px::rgb(238, 246, 255), 0.65f);
    }

    // Little shadow on the petal.
    px::ellipse(buf, CACHE_W, CACHE_H, x, bug_.y + 1.2f, 3.2f, 1.2f,
                px::rgb(42, 28, 24), 0.28f);

    // Body, wing seam and spots.
    px::ellipse(buf, CACHE_W, CACHE_H, x, y, 3.1f, 2.3f, px::rgb(226, 58, 42),
                0.98f);
    px::ellipse(buf, CACHE_W, CACHE_H, x - f * 0.8f, y - 0.7f, 1.7f, 0.9f,
                px::rgb(248, 116, 74), 0.6f);
    px::line(buf, CACHE_W, CACHE_H, x - f * 2.1f, y, x + f * 1.3f, y,
             px::rgb(48, 26, 24), 0.75f);
    px::circle(buf, CACHE_W, CACHE_H, x - f * 1.0f, y - 0.7f, 0.62f,
               px::rgb(32, 22, 22), 0.9f);
    px::circle(buf, CACHE_W, CACHE_H, x + f * 0.7f, y + 0.6f, 0.58f,
               px::rgb(32, 22, 22), 0.9f);

    // Head and antennae.
    px::circle(buf, CACHE_W, CACHE_H, x + f * 2.7f, y - 0.1f, 1.45f,
               px::rgb(32, 24, 24), 0.98f);
    px::line(buf, CACHE_W, CACHE_H, x + f * 2.9f, y - 1.0f,
             x + f * 4.2f, y - 2.7f, px::rgb(38, 28, 26), 0.8f);
    px::circle(buf, CACHE_W, CACHE_H, x + f * 4.2f, y - 2.7f, 0.55f,
               px::rgb(38, 28, 26), 0.85f);
}

void FlowerMagnifierEffect::on_pointer(float nx, float ny, int button,
                                       bool press) {
    if (!press || button != 0) return;
    float u = (nx - vp_x_) / std::max(0.001f, vp_w_);
    float v = (ny - vp_y_) / std::max(0.001f, vp_h_);
    if (u < 0.0f || u > 1.0f || v < 0.0f || v > 1.0f) return;
    cut_at(u * static_cast<float>(CACHE_W), v * static_cast<float>(CACHE_H));
}

void FlowerMagnifierEffect::cut_at(float cx, float cy) {
    int best = -1;
    float best_d = 1e9f;
    for (size_t i = 0; i < plants_.size(); ++i) {
        const Plant& p = plants_[i];
        float growth, bloom;
        plant_stage(p, growth, bloom);
        if (growth < 0.22f) continue;
        float sway = std::sin(time_ * p.sway_speed + p.sway_phase) * p.sway_amp;
        float hx, hy;
        stem_point(p, 1.0f, sway, growth, hx, hy);
        float rx = 18.0f * p.scale + 3.0f;
        float ry = 17.0f * p.scale + 3.0f;
        float dx = (cx - hx) / rx;
        float dy = (cy - hy) / ry;
        float d = dx * dx + dy * dy;
        // Also allow clicking lower on the stem.
        if (std::abs(cx - p.x) < 8.0f * p.scale && cy >= hy &&
            cy <= p.base_y) {
            d = std::min(d, 0.5f);
        }
        if (d <= 1.0f && d < best_d) {
            best_d = d;
            best = static_cast<int>(i);
        }
    }
    if (best < 0) {
        cut_vine_at(cx, cy);
        return;
    }

    Plant& p = plants_[static_cast<size_t>(best)];
    float growth, bloom;
    plant_stage(p, growth, bloom);
    float sway = std::sin(time_ * p.sway_speed + p.sway_phase) * p.sway_amp;
    float hx, hy;
    stem_point(p, 1.0f, sway, growth, hx, hy);

    static const uint32_t petal_cols[8] = {
        px::rgb(255, 246, 250), px::rgb(255, 180, 206),
        px::rgb(255, 214, 92), px::rgb(214, 64, 92),
        px::rgb(232, 96, 76), px::rgb(182, 150, 255),
        px::rgb(120, 164, 255), px::rgb(255, 214, 102)};
    uint32_t pc = petal_cols[p.species % 8];
    for (int k = 0; k < 15; ++k) {
        Burst b;
        b.x = hx + util::rand_float(-4.0f, 4.0f);
        b.y = hy + util::rand_float(-4.0f, 4.0f);
        float ang = util::rand_float(-3.14159f, 3.14159f);
        float spd = util::rand_float(22.0f, 68.0f);
        b.vx = std::cos(ang) * spd;
        b.vy = std::sin(ang) * spd - 18.0f;
        b.max_life = util::rand_float(0.45f, 0.85f);
        b.life = b.max_life;
        b.size = util::rand_float(1.2f, 2.6f);
        b.color = (k % 4 == 3) ? px::rgb(88, 156, 68) : pc;
        bursts_.push_back(b);
    }

    // Replace the cut plant with a fresh species; it surges back from the
    // base and nearby new shoots can spring up too.
    int species = p.species;
    for (int tries = 0; tries < 4; ++tries) {
        int s = util::rand_int(0, textures_.flower_count() - 1);
        if (s != species) { species = s; break; }
    }
    const float base_x = p.x;
    const float base_y = p.base_y;
    const float base_h = p.height;
    const float base_s = p.scale;
    const float base_life = util::rand_float(0.55f, 0.85f);
    p.species = species;
    p.grow_anim = 0.0f;
    p.sway_phase = util::rand_float(0.0f, TAU);
    p.leaf_phase = util::rand_float(0.0f, TAU);
    p.life_offset = base_life;

    constexpr size_t MAX_PLANTS = 26;
    int extra = util::rand_int(1, 2);
    for (int k = 0; k < extra && plants_.size() < MAX_PLANTS; ++k) {
        Plant np;
        np.x = std::clamp(base_x + (k == 0 ? -1.0f : 1.0f) * util::rand_float(10.0f, 24.0f),
                          10.0f, static_cast<float>(CACHE_W - 10));
        np.base_y = std::clamp(base_y + util::rand_float(-10.0f, 10.0f), 146.0f, 210.0f);
        np.height = base_h * util::rand_float(0.75f, 0.95f);
        np.scale = base_s * util::rand_float(0.78f, 0.95f);
        np.species = util::rand_int(0, textures_.flower_count() - 1);
        np.sway_phase = util::rand_float(0.0f, TAU);
        np.sway_speed = util::rand_float(0.55f, 1.15f);
        np.sway_amp = util::rand_float(2.0f, 5.5f) * (0.6f + 0.4f * np.scale);
        np.life_offset = base_life + util::rand_float(-0.12f, 0.12f);
        np.leaf_phase = util::rand_float(0.0f, TAU);
        np.grow_anim = 0.0f;
        plants_.push_back(np);
    }
    std::sort(plants_.begin(), plants_.end(),
              [](const Plant& a, const Plant& b) { return a.base_y < b.base_y; });
    bug_rehost();
}

void FlowerMagnifierEffect::cut_vine_at(float cx, float cy) {
    int best = -1;
    float best_d = 1e9f;
    float best_x = cx, best_y = cy;
    for (size_t vi = 0; vi < vines_.size(); ++vi) {
        const Vine& v = vines_[vi];
        float g = (vine_growth_ - v.delay) / std::max(0.05f, 1.0f - v.delay);
        g = std::clamp(g, 0.0f, 1.0f) *
            std::clamp(v.regrow, 0.0f, 1.0f);
        if (g <= 0.025f) continue;
        int steps = std::max(4, static_cast<int>(std::ceil(g * 36.0f)));
        float p0x, p0y;
        vine_point(v, 0.0f, p0x, p0y);
        for (int s = 1; s <= steps; ++s) {
            float t = g * static_cast<float>(s) / static_cast<float>(steps);
            float p1x, p1y;
            vine_point(v, t, p1x, p1y);
            float vx = p1x - p0x;
            float vy = p1y - p0y;
            float len2 = vx * vx + vy * vy;
            float u = len2 > 1e-5f
                          ? std::clamp(((cx - p0x) * vx + (cy - p0y) * vy) / len2,
                                       0.0f, 1.0f)
                          : 0.0f;
            float qx = p0x + vx * u;
            float qy = p0y + vy * u;
            float d = std::sqrt((cx - qx) * (cx - qx) +
                                (cy - qy) * (cy - qy));
            if (d < best_d) {
                best_d = d;
                best = static_cast<int>(vi);
                best_x = qx;
                best_y = qy;
            }
            p0x = p1x;
            p0y = p1y;
        }
    }
    if (best < 0 || best_d > 9.5f) return;

    Vine& v = vines_[static_cast<size_t>(best)];
    v.regrow = 0.0f;
    v.phase = util::rand_float(0.0f, TAU);
    v.seed = util::rand_float(0.0f, 1000.0f);

    auto w = season_weights();
    const uint32_t base_c = season_mix(w, px::rgb(78, 156, 64),
                                       px::rgb(50, 120, 52),
                                       px::rgb(214, 132, 48),
                                       px::rgb(174, 198, 204));
    const uint32_t light_c = px::shade(base_c, 1.25f);
    for (int k = 0; k < 14; ++k) {
        Burst b;
        b.x = best_x + util::rand_float(-2.0f, 2.0f);
        b.y = best_y + util::rand_float(-2.0f, 2.0f);
        float ang = util::rand_float(-3.14159f, 3.14159f);
        float spd = util::rand_float(18.0f, 58.0f);
        b.vx = std::cos(ang) * spd;
        b.vy = std::sin(ang) * spd - 14.0f;
        b.max_life = util::rand_float(0.4f, 0.75f);
        b.life = b.max_life;
        b.size = util::rand_float(1.1f, 2.3f);
        b.color = (k % 3 == 0) ? light_c : base_c;
        bursts_.push_back(b);
    }
}

void FlowerMagnifierEffect::update_bursts(float dt) {
    for (auto& b : bursts_) {
        b.vy += 95.0f * dt;
        b.vx *= (1.0f - 1.4f * dt);
        b.x += b.vx * dt;
        b.y += b.vy * dt;
        b.life -= dt;
    }
    bursts_.erase(std::remove_if(bursts_.begin(), bursts_.end(),
                                 [](const Burst& b) { return b.life <= 0.0f; }),
                  bursts_.end());
}

void FlowerMagnifierEffect::draw_bursts() {
    if (bursts_.empty()) return;
    uint32_t* buf = cache_.data();
    for (const auto& b : bursts_) {
        float a = std::clamp(b.life / std::max(0.01f, b.max_life), 0.0f, 1.0f);
        px::ellipse(buf, CACHE_W, CACHE_H, b.x, b.y, b.size, b.size * 0.62f,
                    b.color, a * 0.95f);
    }
}

void FlowerMagnifierEffect::compose_background() {
    auto w = season_weights();
    int i0 = -1, i1 = -1;
    for (int i = 0; i < 4; ++i) {
        if (w[i] > 0.0005f) {
            if (i0 < 0) i0 = i;
            else i1 = i;
        }
    }
    if (i0 < 0) i0 = 0;
    if (i1 < 0) {
        std::copy(bg_seasons_[i0].begin(), bg_seasons_[i0].end(), cache_.begin());
        return;
    }
    float t = w[i1] / (w[i0] + w[i1]);
    const auto& A = bg_seasons_[i0];
    const auto& B = bg_seasons_[i1];
    const size_t n = cache_.size();
    for (size_t i = 0; i < n; ++i)
        cache_[i] = blend_rgb(A[i], B[i], t);
}

void FlowerMagnifierEffect::update(float dt) {
    if (!initialized_)
        init_scene();

    time_ += dt;
    vine_growth_ = std::min(1.0f, vine_growth_ + dt / 40.0f);
    update_particles(dt);
    update_bursts(dt);
    for (auto& p : plants_) {
        if (p.grow_anim < 1.0f)
            p.grow_anim = std::min(1.0f, p.grow_anim + dt / 2.0f);
    }
    for (auto& v : vines_) {
        if (v.regrow < 1.0f)
            v.regrow = std::min(1.0f, v.regrow + dt / 18.0f);
    }
    update_bug(dt);

    compose_background();
    draw_clouds();
    for (const auto& p : plants_)
        draw_plant(p);
    draw_vines();
    draw_bug();
    for (const auto& b : butterflies_)
        draw_butterfly(b);
    draw_foreground_grass();
    draw_bursts();
    draw_particles();

    // Slow, subtle color drift — mitigates burn-in from the same colors
    // sitting in the same screen region for hours. Cheap: runs once per frame
    // over the low-res composite, not the real screen size.
    apply_color_wash(cache_.data(), CACHE_W, CACHE_H, time_, 0.08f);
}

void FlowerMagnifierEffect::render(uint32_t* buffer, int width, int height) {
    // Composite is rebuilt in update() (once per frame); render() only
    // computes the viewport and blits — called once per monitor.

    // Centred 16:9 viewport inside whatever aspect ratio the real output is.
    const float target_ar = 16.0f / 9.0f;
    float buf_ar = static_cast<float>(width) / static_cast<float>(height);

    int vw, vh, vx0, vy0;
    if (buf_ar > target_ar) {
        vh = height;
        vw = static_cast<int>(height * target_ar);
        vx0 = (width - vw) / 2;
        vy0 = 0;
    } else {
        vw = width;
        vh = static_cast<int>(width / target_ar);
        vx0 = 0;
        vy0 = (height - vh) / 2;
    }
    vw = std::max(1, vw);
    vh = std::max(1, vh);
    vp_x_ = static_cast<float>(vx0) / static_cast<float>(std::max(1, width));
    vp_y_ = static_cast<float>(vy0) / static_cast<float>(std::max(1, height));
    vp_w_ = static_cast<float>(vw) / static_cast<float>(std::max(1, width));
    vp_h_ = static_cast<float>(vh) / static_cast<float>(std::max(1, height));

    // Letterbox/pillarbox bars.
    std::fill(buffer, buffer + static_cast<size_t>(width) * height, 0xFF05070A);

    if (lut_w_ != vw) {
        x_lut_.resize(vw);
        for (int x = 0; x < vw; ++x)
            x_lut_[x] = x * CACHE_W / vw;
        lut_w_ = vw;
    }
    if (lut_h_ != vh) {
        y_lut_.resize(vh);
        for (int y = 0; y < vh; ++y)
            y_lut_[y] = y * CACHE_H / vh;
        lut_h_ = vh;
    }

    for (int y = 0; y < vh; ++y) {
        const uint32_t* src = &cache_[static_cast<size_t>(y_lut_[y]) * CACHE_W];
        uint32_t* dst = &buffer[static_cast<size_t>(vy0 + y) * width + vx0];
        for (int x = 0; x < vw; ++x)
            dst[x] = src[x_lut_[x]];
    }
}


