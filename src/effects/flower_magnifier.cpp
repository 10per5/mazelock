#include "flower_magnifier.hpp"
#include "color_wash.hpp"
#include "pixel_art.hpp"

#include "graphics/texture_manager.hpp"
#include "graphics/texture.hpp"

#include <algorithm>
#include <cmath>
#include <random>

static std::mt19937 rng{std::random_device{}()};

static int rand_int(int lo, int hi) {
    return std::uniform_int_distribution<int>(lo, hi)(rng);
}

static float rand_float(float lo, float hi) {
    return std::uniform_real_distribution<float>(lo, hi)(rng);
}

static constexpr float TAU = 6.28318530718f;

FlowerMagnifierEffect::FlowerMagnifierEffect(const TextureManager& textures)
    : textures_(textures) {
    cache_.assign(static_cast<size_t>(CACHE_W) * CACHE_H, 0xFF000000);
    bg_.assign(static_cast<size_t>(CACHE_W) * CACHE_H, 0xFF000000);
}

void FlowerMagnifierEffect::init_scene() {
    build_background();

    plants_.clear();
    auto add_row = [&](int count, float y_min, float y_max, float h_min,
                       float h_max, float s_min, float s_max, float margin) {
        for (int i = 0; i < count; ++i) {
            Plant p;
            p.x = margin + (i + 0.5f) *
                               (static_cast<float>(CACHE_W) - 2.0f * margin) /
                               static_cast<float>(count) +
                  rand_float(-11.0f, 11.0f);
            p.x = std::clamp(p.x, 8.0f, static_cast<float>(CACHE_W - 8));
            p.base_y = rand_float(y_min, y_max);
            p.height = rand_float(h_min, h_max);
            p.scale = rand_float(s_min, s_max);
            p.species = rand_int(0, textures_.flower_count() - 1);
            p.sway_phase = rand_float(0.0f, TAU);
            p.sway_speed = rand_float(0.55f, 1.15f);
            p.sway_amp = rand_float(2.5f, 6.5f) * (0.6f + 0.4f * p.scale);
            p.bloom_offset = rand_float(0.0f, 1.0f);
            p.bloom_period = rand_float(22.0f, 42.0f);
            p.leaf_phase = rand_float(0.0f, TAU);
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
        clouds_.push_back({rand_float(0.0f, static_cast<float>(CACHE_W)),
                           rand_float(18.0f, 76.0f), rand_float(2.0f, 6.0f),
                           rand_float(0.7f, 1.35f)});
    }

    initialized_ = true;
}

void FlowerMagnifierEffect::build_background() {
    constexpr int HORIZON = 132;
    const uint32_t sky_top = px::rgb(86, 160, 220);
    const uint32_t sky_mid = px::rgb(160, 210, 238);
    const uint32_t sky_low = px::rgb(248, 228, 176);

    for (int y = 0; y < CACHE_H; ++y) {
        for (int x = 0; x < CACHE_W; ++x) {
            uint32_t c = 0xFF000000;
            if (y < HORIZON) {
                float t = static_cast<float>(y) / static_cast<float>(HORIZON);
                if (t < 0.55f)
                    c = px::mix(sky_top, sky_mid, t / 0.55f);
                else
                    c = px::mix(sky_mid, sky_low, (t - 0.55f) / 0.45f);
                // Sun and its warm glow.
                float dx = static_cast<float>(x) - 318.0f;
                float dy = static_cast<float>(y) - 42.0f;
                float d = std::sqrt(dx * dx + dy * dy);
                if (d < 46.0f) {
                    float glow = (1.0f - d / 46.0f);
                    c = px::mix(c, px::rgb(255, 240, 190), glow * glow * 0.38f);
                }
                if (d < 15.0f) {
                    c = px::mix(px::rgb(255, 230, 150), px::rgb(255, 250, 220),
                                d / 15.0f);
                }
                // Subtle dither so the sky gradient doesn't band.
                float n = (px::hash2(x, y) - 0.5f) * 3.0f;
                int r, g, b;
                px::unpack(c, r, g, b);
                c = px::rgb(static_cast<int>(r + n), static_cast<int>(g + n),
                            static_cast<int>(b + n));
            }
            bg_[static_cast<size_t>(y) * CACHE_W + x] = c;
        }
    }

    // Distant hills.
    for (int x = 0; x < CACHE_W; ++x) {
        float fx = static_cast<float>(x);
        int y_far = static_cast<int>(112.0f + 9.0f * std::sin(fx * 0.018f + 0.5f) +
                                     4.0f * std::sin(fx * 0.043f + 2.0f));
        int y_near = static_cast<int>(122.0f + 7.0f * std::sin(fx * 0.025f + 1.7f) +
                                      3.0f * std::sin(fx * 0.06f));
        for (int y = std::max(0, y_far); y < HORIZON; ++y) {
            uint32_t c = px::rgb(127, 169, 138);
            if (y == y_far) c = px::rgb(150, 190, 154);
            bg_[static_cast<size_t>(y) * CACHE_W + x] = c;
        }
        for (int y = std::max(0, y_near); y < HORIZON; ++y) {
            uint32_t c = px::rgb(95, 145, 96);
            if (y == y_near) c = px::rgb(120, 168, 112);
            bg_[static_cast<size_t>(y) * CACHE_W + x] = c;
        }
    }

    // Meadow.
    const uint32_t grass_top = px::rgb(112, 168, 78);
    const uint32_t grass_bottom = px::rgb(58, 116, 52);
    for (int y = HORIZON; y < CACHE_H; ++y) {
        float t = static_cast<float>(y - HORIZON) /
                  static_cast<float>(CACHE_H - HORIZON);
        uint32_t base = px::mix(grass_top, grass_bottom, t);
        for (int x = 0; x < CACHE_W; ++x) {
            int r, g, b;
            px::unpack(base, r, g, b);
            float n = (px::hash2(x, y) - 0.5f) * 14.0f;
            bg_[static_cast<size_t>(y) * CACHE_W + x] =
                px::rgb(static_cast<int>(r + n), static_cast<int>(g + n),
                        static_cast<int>(b + n * 0.6f));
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
                bg_[static_cast<size_t>(y) * CACHE_W + x] = wood_light;
        }
    }
    // Rails.
    for (int rail_y : {fence_base - 12, fence_base - 6}) {
        for (int y = rail_y; y < rail_y + 3; ++y) {
            for (int x = 0; x < CACHE_W; ++x) {
                uint32_t c = (y == rail_y) ? wood_light : wood;
                if (y == rail_y + 2) c = wood_dark;
                bg_[static_cast<size_t>(y) * CACHE_W + x] = c;
            }
        }
    }
    // Posts.
    for (int x = 6; x < CACHE_W; x += 26) {
        for (int y = fence_base - 19; y < fence_base; ++y) {
            for (int dx = 0; dx < 5; ++dx) {
                uint32_t c = (dx == 0) ? wood_light : (dx == 4 ? wood_dark : wood);
                if (y == fence_base - 19) c = wood_light;
                int px_ = x + dx;
                if (px_ >= 0 && px_ < CACHE_W)
                    bg_[static_cast<size_t>(y) * CACHE_W + px_] = c;
            }
        }
    }

    // Bushes tucked along the fence.
    const int bush_x[] = {34, 118, 214, 306, 366};
    for (int bx : bush_x) {
        int by = fence_base - 2;
        px::ellipse(bg_.data(), CACHE_W, CACHE_H, static_cast<float>(bx),
                    static_cast<float>(by), 19.0f, 12.0f, px::rgb(48, 102, 52));
        px::ellipse(bg_.data(), CACHE_W, CACHE_H, static_cast<float>(bx - 6),
                    static_cast<float>(by - 4), 12.0f, 9.0f, px::rgb(62, 122, 60));
        px::ellipse(bg_.data(), CACHE_W, CACHE_H, static_cast<float>(bx + 8),
                    static_cast<float>(by - 2), 10.0f, 8.0f, px::rgb(54, 112, 56));
        px::ellipse(bg_.data(), CACHE_W, CACHE_H, static_cast<float>(bx - 9),
                    static_cast<float>(by - 7), 5.0f, 3.0f, px::rgb(86, 146, 76),
                    0.7f);
    }

    // Grass tufts and tiny wildflower specks in the meadow.
    for (int i = 0; i < 520; ++i) {
        float x = px::hash2(i, 17) * CACHE_W;
        float y = 136.0f + px::hash2(i, 29) * (CACHE_H - 138.0f);
        float len = 2.0f + px::hash2(i, 41) * 3.0f;
        uint32_t c = (px::hash2(i, 53) > 0.5f) ? px::rgb(74, 134, 60)
                                               : px::rgb(44, 96, 44);
        px::line(bg_.data(), CACHE_W, CACHE_H, x, y, x + (px::hash2(i, 61) - 0.5f) * 2.0f,
                 y - len, c, 0.55f);
    }
    const uint32_t speck_colors[] = {px::rgb(255, 250, 220), px::rgb(255, 224, 110),
                                     px::rgb(255, 170, 200), px::rgb(190, 200, 255)};
    for (int i = 0; i < 70; ++i) {
        int x = static_cast<int>(px::hash2(i, 71) * CACHE_W);
        int y = 138 + static_cast<int>(px::hash2(i, 83) * (CACHE_H - 140));
        uint32_t c = speck_colors[i % 4];
        px::put(bg_.data(), CACHE_W, CACHE_H, x, y, c);
        if (px::hash2(i, 97) > 0.5f)
            px::put(bg_.data(), CACHE_W, CACHE_H, x + 1, y, c);
    }
}

float FlowerMagnifierEffect::plant_bloom(const Plant& p) const {
    float phase = std::fmod(time_ / p.bloom_period + p.bloom_offset, 1.0f);
    if (phase < 0.10f) return 0.0f;
    if (phase < 0.25f) return px::smoothstep((phase - 0.10f) / 0.15f);
    if (phase < 0.85f) return 1.0f;
    return 1.0f - px::smoothstep((phase - 0.85f) / 0.15f);
}

void FlowerMagnifierEffect::stem_point(const Plant& p, float t, float sway,
                                       float& out_x, float& out_y) const {
    float bend = std::sin(time_ * p.sway_speed * 0.7f + p.sway_phase + t * 2.0f) *
                 p.sway_amp * 0.25f * t;
    out_x = p.x + sway * t * t + bend;
    out_y = p.base_y - p.height * t;
}

void FlowerMagnifierEffect::draw_plant(const Plant& p) {
    uint32_t* buf = cache_.data();
    float sway = std::sin(time_ * p.sway_speed + p.sway_phase) * p.sway_amp;

    // Soft ground shadow.
    px::ellipse(buf, CACHE_W, CACHE_H, p.x, p.base_y + 1.0f, 9.0f * p.scale,
                2.6f * p.scale, px::rgb(24, 52, 26), 0.35f);

    // Leaves.
    for (int i = 0; i < 3; ++i) {
        float t = 0.22f + i * 0.20f;
        int side = (i % 2 == 0) ? 1 : -1;
        float sx, sy;
        stem_point(p, t, sway, sx, sy);
        float wobble = 0.25f * std::sin(time_ * 1.1f + p.leaf_phase + i * 1.7f);
        float angle = (side > 0) ? (-0.45f + wobble) : (3.14159265f + 0.45f - wobble);
        float len = (10.0f + 4.0f * t) * p.scale;
        float max_w = (3.2f + 1.0f * t) * p.scale;
        float ca = std::cos(angle), sa = std::sin(angle);
        float tipx = sx + ca * len;
        float tipy = sy + sa * len;
        int bx0 = static_cast<int>(std::floor(std::min(sx, tipx) - max_w - 1.0f));
        int bx1 = static_cast<int>(std::ceil(std::max(sx, tipx) + max_w + 1.0f));
        int by0 = static_cast<int>(std::floor(std::min(sy, tipy) - max_w - 1.0f));
        int by1 = static_cast<int>(std::ceil(std::max(sy, tipy) + max_w + 1.0f));
        bx0 = std::max(0, bx0);
        by0 = std::max(0, by0);
        bx1 = std::min(CACHE_W - 1, bx1);
        by1 = std::min(CACHE_H - 1, by1);
        for (int py = by0; py <= by1; ++py) {
            for (int px_ = bx0; px_ <= bx1; ++px_) {
                float dx = px_ + 0.5f - sx;
                float dy = py + 0.5f - sy;
                float u = dx * ca + dy * sa;
                float v = -dx * sa + dy * ca;
                if (u < 0.0f || u > len) continue;
                float width = max_w * std::sin(3.14159265f * u / len) *
                              (1.0f - 0.25f * u / len);
                if (std::abs(v) > width + 0.5f) continue;
                float cov = std::clamp(width - std::abs(v) + 0.5f, 0.0f, 1.0f);
                float shade = 0.82f + 0.22f * (1.0f - std::abs(v) / (width + 0.001f)) +
                              0.10f * (1.0f - u / len);
                int r = static_cast<int>(58 * shade);
                int g = static_cast<int>(132 * shade);
                int b = static_cast<int>(52 * shade);
                if (std::abs(v) < 0.55f && u > 2.0f) {
                    r = static_cast<int>(r * 0.78f);
                    g = static_cast<int>(g * 0.82f);
                    b = static_cast<int>(b * 0.78f);
                }
                if (v < -width * 0.35f) { r += 14; g += 20; b += 8; }
                px::blend(buf, CACHE_W, CACHE_H, px_, py, px::rgb(r, g, b), cov);
            }
        }
    }

    // Stem.
    const int segs = 8;
    float prev_x = p.x, prev_y = p.base_y;
    for (int s = 1; s <= segs; ++s) {
        float t = static_cast<float>(s) / segs;
        float nx, ny;
        stem_point(p, t, sway, nx, ny);
        px::capsule(buf, CACHE_W, CACHE_H, prev_x, prev_y, nx, ny,
                    1.35f * p.scale, px::rgb(46, 104, 42));
        px::capsule(buf, CACHE_W, CACHE_H, prev_x - 0.5f, prev_y, nx - 0.5f, ny,
                    0.65f * p.scale, px::rgb(86, 150, 66), 0.75f);
        prev_x = nx;
        prev_y = ny;
    }

    // Bloom head.
    float hx, hy;
    stem_point(p, 1.0f, sway, hx, hy);
    float bloom = plant_bloom(p);
    float base_head = (p.species == 5) ? 30.0f : 28.0f;
    float head_size = base_head * p.scale;
    float open = 0.22f + 0.78f * bloom;
    int size = std::max(2, static_cast<int>(head_size * open + 0.5f));

    // Green calyx / bud behind the petals.
    px::ellipse(buf, CACHE_W, CACHE_H, hx, hy + head_size * 0.10f,
                head_size * 0.20f, head_size * 0.24f, px::rgb(52, 118, 48), 0.95f);
    if (bloom < 0.30f) {
        px::ellipse(buf, CACHE_W, CACHE_H, hx, hy - head_size * 0.04f,
                    head_size * 0.13f, head_size * 0.20f, px::rgb(70, 138, 58),
                    0.95f);
    }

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
}

void FlowerMagnifierEffect::draw_butterfly(const Butterfly& b) {
    uint32_t* buf = cache_.data();
    float bx = b.base_x + std::sin(time_ * b.speed + b.phase) * b.amp_x;
    float by = b.base_y + std::sin(time_ * b.speed * 1.7f + b.phase * 1.3f) * b.amp_y;
    float flap = std::sin(time_ * 14.0f + b.phase);
    float spread = 0.35f + 0.65f * std::abs(flap);
    float s = b.size;

    px::ellipse(buf, CACHE_W, CACHE_H, bx - s * 0.70f, by - s * 0.20f,
                s * 0.90f, s * 0.70f * spread, b.color1, 0.90f);
    px::ellipse(buf, CACHE_W, CACHE_H, bx + s * 0.70f, by - s * 0.20f,
                s * 0.90f, s * 0.70f * spread, b.color1, 0.90f);
    px::ellipse(buf, CACHE_W, CACHE_H, bx - s * 0.55f, by + s * 0.45f,
                s * 0.65f, s * 0.55f * spread, b.color2, 0.85f);
    px::ellipse(buf, CACHE_W, CACHE_H, bx + s * 0.55f, by + s * 0.45f,
                s * 0.65f, s * 0.55f * spread, b.color2, 0.85f);
    px::capsule(buf, CACHE_W, CACHE_H, bx, by - s * 0.55f, bx, by + s * 0.55f,
                s * 0.18f, px::rgb(40, 30, 25), 0.95f);
    px::line(buf, CACHE_W, CACHE_H, bx, by - s * 0.5f, bx - s * 0.45f,
             by - s * 0.95f, px::rgb(40, 30, 25), 0.8f);
    px::line(buf, CACHE_W, CACHE_H, bx, by - s * 0.5f, bx + s * 0.45f,
             by - s * 0.95f, px::rgb(40, 30, 25), 0.8f);
}

void FlowerMagnifierEffect::draw_clouds() {
    uint32_t* buf = cache_.data();
    for (const auto& c : clouds_) {
        float x = std::fmod(c.x + time_ * c.speed,
                            static_cast<float>(CACHE_W + 100)) - 50.0f;
        float y = c.y;
        float s = c.scale;
        px::ellipse(buf, CACHE_W, CACHE_H, x, y + 5.0f * s, 28.0f * s, 8.0f * s,
                    px::rgb(150, 190, 220), 0.25f);
        px::ellipse(buf, CACHE_W, CACHE_H, x, y, 26.0f * s, 10.0f * s,
                    px::rgb(255, 255, 255), 0.72f);
        px::ellipse(buf, CACHE_W, CACHE_H, x - 18.0f * s, y + 3.0f * s, 16.0f * s,
                    8.0f * s, px::rgb(255, 255, 255), 0.72f);
        px::ellipse(buf, CACHE_W, CACHE_H, x + 18.0f * s, y + 2.0f * s, 18.0f * s,
                    9.0f * s, px::rgb(255, 255, 255), 0.72f);
        px::ellipse(buf, CACHE_W, CACHE_H, x + 4.0f * s, y - 6.0f * s, 16.0f * s,
                    9.0f * s, px::rgb(255, 255, 255), 0.72f);
    }
}

void FlowerMagnifierEffect::draw_foreground_grass() {
    uint32_t* buf = cache_.data();
    for (int i = 0; i < 72; ++i) {
        float x = i * static_cast<float>(CACHE_W) / 72.0f +
                  (px::hash2(i, 3) - 0.5f) * 4.0f;
        float h = 8.0f + 16.0f * px::hash2(i, 7);
        float phase = px::hash2(i, 11) * TAU;
        float sway = std::sin(time_ * 1.2f + phase) * 3.0f;
        uint32_t c = px::mix(px::rgb(34, 78, 38), px::rgb(58, 112, 52),
                             px::hash2(i, 13));
        px::capsule(buf, CACHE_W, CACHE_H, x, static_cast<float>(CACHE_H + 2),
                    x + sway, static_cast<float>(CACHE_H) - h, 1.0f, c, 0.92f);
    }
}

void FlowerMagnifierEffect::update(float dt) {
    if (!initialized_)
        init_scene();

    time_ += dt;
    std::copy(bg_.begin(), bg_.end(), cache_.begin());
    draw_clouds();
    for (const auto& p : plants_)
        draw_plant(p);
    for (const auto& b : butterflies_)
        draw_butterfly(b);
    draw_foreground_grass();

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
