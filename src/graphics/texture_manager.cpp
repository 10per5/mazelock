#include "texture_manager.hpp"

#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <algorithm>

#include "effects/pixel_art.hpp"
#include "game/singleton.hpp"

bool TextureManager::init(const std::string& tex_dir) {
#ifdef USEPNG
    return load_from_png(tex_dir);
#else
    generate_wall();
    generate_floor();
    generate_ceiling();
    generate_coin();
    generate_rat();
    generate_heart();
    generate_start();
    generate_goal();
    generate_flowers();
    return true;
#endif
}

bool TextureManager::load_from_png(const std::string& dir) {
    bool ok = true;
    auto load = [&](Texture& t, const char* name) {
        std::string path = dir + "/" + name;
        if (!t.load_png(path)) {
            g_logger->log("Failed to load %s", path.c_str());
            ok = false;
        }
    };
    load(wall_,    "wall.png");
    load(floor_,   "floor.png");
    load(ceiling_, "ceiling.png");
    load(coin_,    "coin.png");
    load(rat_,     "rat.png");
    load(heart_,   "heart.png");
    load(start_,   "start.png");
    load(goal_,    "goal.png");

    // Flower art is optional even in PNG mode — fall back to procedural
    // designs per-slot instead of failing the whole load.
    static const char* flower_files[FLOWER_COUNT] = {
        "flower0.png", "flower1.png", "flower2.png", "flower3.png",
        "flower4.png", "flower5.png", "flower6.png", "flower7.png"
    };
    generate_flowers();
    for (int i = 0; i < FLOWER_COUNT; ++i) {
        std::string path = dir + "/" + flower_files[i];
        if (!flowers_[i].load_png(path))
            g_logger->log("No %s found, using procedural flower design", flower_files[i]);
    }

    return ok;
}

void TextureManager::generate_wall() {
    int w = 64, h = 64;
    wall_.create(w, h);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            int row = y / 16;
            int mx = (x + (row % 2 ? 8 : 0)) % 16;
            int my = y % 16;
            uint32_t c;
            if (mx == 15 || my == 15) {
                c = 0xFFC8BEB4;  // mortar
            } else {
                int v = 160 + (std::abs((x / 3) * 7 + (y / 3) * 13) % 40);
                c = 0xFF000000 | (v << 16) | ((v / 2) << 8) | (v / 3);
            }
            wall_.set_pixel(x, y, c);
        }
    }
}

void TextureManager::generate_floor() {
    int w = 64, h = 64;
    floor_.create(w, h);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            int noise = std::abs((x * 7 + y * 13) * 3) % 30;
            int r = 130 + noise;
            int g = 85 + noise;
            int b = 40 + noise;
            floor_.set_pixel(x, y,
                0xFF000000 | (r << 16) | (g << 8) | b);
        }
    }
}

void TextureManager::generate_ceiling() {
    int w = 64, h = 64;
    ceiling_.create(w, h);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            int v = 210 + (std::abs((x / 4) * 7 + (y / 4) * 13) % 30);
            ceiling_.set_pixel(x, y,
                0xFF000000 | (v << 16) | (v << 8) | v);
        }
    }
}

void TextureManager::generate_coin() {
    int w = 32, h = 32;
    coin_.create(w, h);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            float dx = static_cast<float>(x - 16);
            float dy = static_cast<float>(y - 16);
            float dist = std::sqrt(dx * dx + dy * dy);
            uint32_t c = 0x00000000;
            if (dist < 10.0f) {
                c = 0xFFFFC864;  // gold body
            }
            if (dist < 6.0f) {
                c = 0xFFFFDC8C;  // lighter center
            }
            if (std::abs(x - 13) < 2 && std::abs(y - 13) < 2) c = 0xFF000000;
            if (std::abs(x - 19) < 2 && std::abs(y - 13) < 2) c = 0xFF000000;
            // Smile :)
            if ((x == 13 || x == 19) && y == 19) c = 0xFF000000;
            if ((x == 14 || x == 18) && y == 20) c = 0xFF000000;
            if (x >= 15 && x <= 17 && y == 21) c = 0xFF000000;
            coin_.set_pixel(x, y, c);
        }
    }
}

void TextureManager::generate_rat() {
    int w = 32, h = 32;
    rat_.create(w, h);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            uint32_t c = 0x00000000;

            float cx = static_cast<float>(x - 16);
            float cy = static_cast<float>(y - 16);

            // Body — oval, slightly tilted
            float body_a = (cx + cy * 0.3f) / 9.0f;
            float body_b = cy / 7.0f;
            if (body_a * body_a + body_b * body_b < 1.2f)
                c = 0xFF8C6B50;

            // Head — smaller circle at front (right side)
            float hx = cx - 5.0f, hy = cy + 1.0f;
            if (hx * hx + hy * hy < 16.0f)
                c = 0xFF8C6B50;

            // Ear
            float ex = cx - 4.0f, ey = cy - 4.0f;
            if (ex * ex + ey * ey < 4.0f)
                c = 0xFFB08C70;

            // Eye
            if (std::abs(cx - 7.0f) < 1.5f && std::abs(cy + 0.0f) < 1.5f)
                c = 0xFF000000;

            // Nose
            if (std::abs(cx - 10.0f) < 1.0f && std::abs(cy + 1.0f) < 1.0f)
                c = 0xFF000000;

            // Tail — thin curve
            float tx = cx + 8.0f, ty = cy - 3.0f;
            if (std::abs(tx) < 5.0f && std::abs(ty) < 1.0f && cx < -6.0f)
                c = 0xFF6B4F38;

            rat_.set_pixel(x, y, c);
        }
    }
}

void TextureManager::generate_heart() {
    int w = 16, h = 16;
    heart_.create(w, h);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            float fx = (x + 0.5f) / 16.0f * 2.0f - 1.0f;
            float fy = (y + 0.5f) / 16.0f * 2.0f - 1.0f;
            float xx = fx * 1.4f;
            float yy = -fy * 1.3f - 0.1f;
            float x2 = xx * xx;
            float y2 = yy * yy;
            float val = (x2 + y2 - 1.0f) * (x2 + y2 - 1.0f) * (x2 + y2 - 1.0f) - x2 * yy * yy * yy;
            if (val <= 0.0f)
                heart_.set_pixel(x, y, 0xFFFF2040);
            else
                heart_.set_pixel(x, y, 0x00000000);
        }
    }
}

void TextureManager::generate_start() {
    int w = 16, h = 16;
    start_.create(w, h);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            uint32_t c = 0xFF33AA33;
            bool inner = x >= 2 && x < 14 && y >= 2 && y < 14;
            if (!inner) {
                c = 0xFF226622;
            } else {
                bool s_horiz = (y == 5 || y == 8 || y == 11);
                bool s_vert  = ((y >= 3 && y <= 5) || (y >= 8 && y <= 11));
                bool fill = false;
                if (s_horiz && x >= 4 && x <= 11)
                    fill = true;
                else if (s_vert && (x == 4 || x == 11))
                    fill = true;
                else if (y >= 6 && y <= 7 && x == 4)
                    fill = true;
                if (!fill)
                    c = 0xFF33AA33;
                else
                    c = 0xFF006600;
            }
            start_.set_pixel(x, y, c);
        }
    }
}

// ---------------------------------------------------------------------------
// Flower designs — used by FlowerMagnifierEffect. 48x48, alpha 0x00 outside
// the petals so the effect can composite over its own background. Each design
// is just the bloom (stems/leaves are drawn by the garden effect), centred on
// the texture so it can be scaled and swayed cleanly.
// ---------------------------------------------------------------------------

static constexpr float FLOWER_TAU = 6.28318530718f;

static float fold_angle(float ang, float sector) {
    float a = std::fmod(ang + sector * 0.5f, sector);
    if (a < 0.0f) a += sector;
    return a - sector * 0.5f;
}

void TextureManager::generate_flowers() {
    generate_flower_daisy(flowers_[0]);
    generate_flower_tulip(flowers_[1]);
    generate_flower_sunflower(flowers_[2]);
    generate_flower_rose(flowers_[3]);
    generate_flower_poppy(flowers_[4]);
    generate_flower_lavender(flowers_[5]);
    generate_flower_bluebell(flowers_[6]);
    generate_flower_buttercup(flowers_[7]);
}

void TextureManager::generate_flower_daisy(Texture& t) {
    int w = 48, h = 48;
    t.create(w, h);
    const int petals = 12;
    const float sector = FLOWER_TAU / petals;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            float dx = x + 0.5f - 24.0f;
            float dy = y + 0.5f - 24.0f;
            float dist = std::sqrt(dx * dx + dy * dy);
            float ang = std::atan2(dy, dx);
            uint32_t c = 0x00000000;

            float a = fold_angle(ang, sector);
            float radial = dist * std::cos(a);
            float tang = dist * std::sin(a);
            float u = (radial - 12.5f) / 10.0f;
            float v = tang / 4.4f;
            if (std::abs(u) < 1.0f) {
                float wf = std::sqrt(std::max(0.0f, 1.0f - u * u));
                float lim = 0.25f + 0.75f * wf;
                if (std::abs(v) <= lim) {
                    float shade = 0.86f + 0.14f * (1.0f - std::abs(v) / (lim + 0.001f));
                    float tip = std::clamp((radial - 10.0f) / 12.0f, 0.0f, 1.0f);
                    int r = 255;
                    int g = static_cast<int>(248 - 28 * tip);
                    int b = static_cast<int>(242 - 8 * tip);
                    if (std::abs(tang) < 0.65f && radial > 7.0f) {
                        r -= 16;
                        g -= 16;
                        b -= 12;
                    }
                    c = px::rgb(static_cast<int>(r * shade),
                                static_cast<int>(g * shade),
                                static_cast<int>(b * shade));
                }
            }
            if (dist <= 6.4f) {
                float t2 = dist / 6.4f;
                int r = static_cast<int>(255 - 15 * t2);
                int g = static_cast<int>(205 - 40 * t2);
                int b = static_cast<int>(45 - 15 * t2);
                if (px::hash2(x / 2, y / 2) > 0.62f) {
                    r -= 22;
                    g -= 22;
                    b -= 10;
                }
                c = px::rgb(r, g, b);
            }
            t.set_pixel(x, y, c);
        }
    }
}

void TextureManager::generate_flower_tulip(Texture& t) {
    int w = 48, h = 48;
    t.create(w, h);
    struct Petal { float ox, oy, rx, ry, rot; uint32_t col; };
    const Petal petals[3] = {
        {-5.0f, 1.0f, 5.5f, 12.0f, -0.28f, px::rgb(205, 35, 75)},
        { 5.0f, 1.0f, 5.5f, 12.0f,  0.28f, px::rgb(205, 35, 75)},
        { 0.0f,-2.0f, 6.5f, 14.0f,  0.00f, px::rgb(238, 55, 98)},
    };
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            float fx = x + 0.5f - 24.0f;
            float fy = y + 0.5f - 24.0f;
            uint32_t c = 0x00000000;
            for (int i = 0; i < 3; ++i) {
                const Petal& p = petals[i];
                float co = std::cos(p.rot), si = std::sin(p.rot);
                float lx = (fx - p.ox) * co + (fy - p.oy) * si;
                float ly = -(fx - p.ox) * si + (fy - p.oy) * co;
                float d = (lx * lx) / (p.rx * p.rx) + (ly * ly) / (p.ry * p.ry);
                if (d <= 1.0f) {
                    float shade = 0.72f + 0.28f * (1.0f - d);
                    int r = static_cast<int>(((p.col >> 16) & 0xFF) * shade);
                    int g = static_cast<int>(((p.col >> 8) & 0xFF) * shade);
                    int b = static_cast<int>((p.col & 0xFF) * shade);
                    if (i == 2 && lx < -1.5f && ly < 2.0f) {
                        r += 20; g += 35; b += 30;
                    }
                    c = px::rgb(r, g, b);
                }
            }
            // Small green calyx at the base.
            float gx = fx / 4.5f;
            float gy = (fy - 16.0f) / 3.5f;
            if (gx * gx + gy * gy <= 1.0f)
                c = px::rgb(58, 128, 52);
            t.set_pixel(x, y, c);
        }
    }
}

void TextureManager::generate_flower_sunflower(Texture& t) {
    int w = 48, h = 48;
    t.create(w, h);
    const int petals = 18;
    const float sector = FLOWER_TAU / petals;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            float dx = x + 0.5f - 24.0f;
            float dy = y + 0.5f - 24.0f;
            float dist = std::sqrt(dx * dx + dy * dy);
            float ang = std::atan2(dy, dx);
            uint32_t c = 0x00000000;

            float a = fold_angle(ang, sector);
            float radial = dist * std::cos(a);
            float tang = dist * std::sin(a);
            float u = (radial - 15.0f) / 8.0f;
            float v = tang / 3.4f;
            if (std::abs(u) < 1.0f) {
                float wf = std::sqrt(std::max(0.0f, 1.0f - u * u));
                float lim = 0.20f + 0.80f * wf;
                if (std::abs(v) <= lim) {
                    float shade = 0.78f + 0.22f * (1.0f - std::abs(v) / (lim + 0.001f));
                    float tip = std::clamp((radial - 10.0f) / 14.0f, 0.0f, 1.0f);
                    int r = static_cast<int>((235 + 20 * tip) * shade);
                    int g = static_cast<int>((175 + 45 * tip) * shade);
                    int b = static_cast<int>((20 + 30 * tip) * shade);
                    c = px::rgb(r, g, b);
                }
            }
            if (dist <= 8.6f) {
                float t2 = dist / 8.6f;
                float spiral = std::sin(ang * 8.0f + dist * 1.1f);
                uint32_t base = px::mix(px::rgb(72, 42, 20), px::rgb(112, 68, 30),
                                        0.5f + 0.5f * spiral);
                if (dist > 7.2f)
                    base = px::mix(base, px::rgb(160, 95, 35), 0.5f);
                int r = static_cast<int>(((base >> 16) & 0xFF) * (0.85f + 0.15f * (1.0f - t2)));
                int g = static_cast<int>(((base >> 8) & 0xFF) * (0.85f + 0.15f * (1.0f - t2)));
                int b = static_cast<int>((base & 0xFF) * (0.85f + 0.15f * (1.0f - t2)));
                if (px::hash2(x, y) > 0.80f) { r += 20; g += 15; b += 8; }
                c = px::rgb(r, g, b);
            }
            t.set_pixel(x, y, c);
        }
    }
}

void TextureManager::generate_flower_rose(Texture& t) {
    int w = 48, h = 48;
    t.create(w, h);
    struct Ring {
        int petals;
        float rot;
        float radial_center;
        float half_len;
        float half_w;
        uint32_t col;
    };
    const Ring rings[4] = {
        {5, 0.00f, 12.0f, 10.0f, 9.0f, px::rgb(190, 35, 65)},
        {5, 0.63f,  8.0f,  8.0f, 7.0f, px::rgb(215, 55, 85)},
        {4, 0.30f,  4.5f,  6.0f, 5.0f, px::rgb(235, 80, 110)},
        {3, 0.90f,  2.0f,  4.0f, 3.5f, px::rgb(245, 110, 135)},
    };
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            float dx = x + 0.5f - 24.0f;
            float dy = y + 0.5f - 24.0f;
            float dist = std::sqrt(dx * dx + dy * dy);
            float ang = std::atan2(dy, dx);
            uint32_t c = 0x00000000;
            for (const auto& ring : rings) {
                float sector = FLOWER_TAU / ring.petals;
                float a = fold_angle(ang - ring.rot, sector);
                float radial = dist * std::cos(a);
                float tang = dist * std::sin(a);
                float u = (radial - ring.radial_center) / ring.half_len;
                float v = tang / ring.half_w;
                float d = u * u + v * v;
                if (d > 1.0f) continue;
                float shade = 0.72f + 0.36f * (1.0f - std::sqrt(d));
                if (d > 0.80f) shade *= 0.78f;
                if (dx < -3.0f && dy < -3.0f) shade += 0.12f;
                int r = static_cast<int>(((ring.col >> 16) & 0xFF) * shade);
                int g = static_cast<int>(((ring.col >> 8) & 0xFF) * shade);
                int b = static_cast<int>((ring.col & 0xFF) * shade);
                c = px::rgb(r, g, b);
            }
            t.set_pixel(x, y, c);
        }
    }
}

void TextureManager::generate_flower_poppy(Texture& t) {
    int w = 48, h = 48;
    t.create(w, h);
    const int petals = 5;
    const float sector = FLOWER_TAU / petals;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            float dx = x + 0.5f - 24.0f;
            float dy = y + 0.5f - 24.0f;
            float dist = std::sqrt(dx * dx + dy * dy);
            float ang = std::atan2(dy, dx);
            uint32_t c = 0x00000000;

            float a = fold_angle(ang, sector);
            float radial = dist * std::cos(a);
            float tang = dist * std::sin(a);
            float u = (radial - 11.0f) / 11.0f;
            float v = tang / 9.5f;
            float d = u * u + v * v;
            if (d <= 1.0f) {
                float shade = 0.78f + 0.22f * (1.0f - std::sqrt(d));
                float tip = std::clamp((radial - 8.0f) / 14.0f, 0.0f, 1.0f);
                int r = static_cast<int>((215 + 35 * tip) * shade);
                int g = static_cast<int>((35 + 55 * tip) * shade);
                int b = static_cast<int>((30 + 20 * tip) * shade);
                if (std::abs(tang) < 0.8f && radial > 5.0f) {
                    r = static_cast<int>(r * 0.85f);
                    g = static_cast<int>(g * 0.85f);
                    b = static_cast<int>(b * 0.85f);
                }
                if (dx < -3.0f && dy < -3.0f && radial > 8.0f) {
                    r += 15; g += 12; b += 10;
                }
                c = px::rgb(r, g, b);
            }
            if (dist <= 5.2f) {
                float t2 = dist / 5.2f;
                c = px::mix(px::rgb(70, 30, 50), px::rgb(45, 20, 35), t2);
            }
            if (dist > 4.5f && dist < 6.8f && std::sin(ang * 10.0f) > 0.30f)
                c = px::rgb(245, 205, 60);
            t.set_pixel(x, y, c);
        }
    }
}

void TextureManager::generate_flower_lavender(Texture& t) {
    int w = 48, h = 48;
    t.create(w, h);
    struct Floret { float x, y; uint32_t c; };
    std::vector<Floret> florets;
    for (int r = 0; r < 10; ++r) {
        float tr = static_cast<float>(r) / 9.0f;
        float y = 5.0f + r * 4.2f;
        float half = 1.5f + 7.5f * std::sin(tr * 3.14159265f);
        int count = std::max(1, static_cast<int>(half / 2.6f) + 1);
        for (int i = 0; i < count; ++i) {
            float x = 24.0f + (count == 1 ? 0.0f
                                          : (i - (count - 1) * 0.5f) *
                                                (half * 2.0f / (count - 1)));
            x += (px::hash2(r * 7 + i, 3) - 0.5f) * 1.5f;
            y += (px::hash2(r * 5 + i, 9) - 0.5f) * 1.5f;
            uint32_t c = px::rgb(120 + static_cast<int>(40 * px::hash2(r, i)),
                                 55 + static_cast<int>(30 * px::hash2(i, r)),
                                 190 + static_cast<int>(45 * px::hash2(r + 3, i + 2)));
            florets.push_back({x, y, c});
        }
    }
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            float fx = x + 0.5f;
            float fy = y + 0.5f;
            uint32_t c = 0x00000000;
            // Small green base where the stem meets the spike.
            float gx = (fx - 24.0f) / 2.6f;
            float gy = (fy - 43.0f) / 4.0f;
            if (gx * gx + gy * gy <= 1.0f)
                c = px::rgb(58, 128, 52);
            float best = 1e9f;
            uint32_t best_c = 0;
            for (const auto& f : florets) {
                float ddx = fx - f.x;
                float ddy = fy - f.y;
                float d = ddx * ddx + ddy * ddy;
                if (d < best) { best = d; best_c = f.c; }
            }
            if (best <= 2.6f * 2.6f) {
                float d = std::sqrt(best);
                float shade = 0.75f + 0.35f * (1.0f - d / 2.6f);
                int r = static_cast<int>(((best_c >> 16) & 0xFF) * shade);
                int g = static_cast<int>(((best_c >> 8) & 0xFF) * shade);
                int b = static_cast<int>((best_c & 0xFF) * shade);
                c = px::rgb(r, g, b);
            }
            t.set_pixel(x, y, c);
        }
    }
}

void TextureManager::generate_flower_bluebell(Texture& t) {
    int w = 48, h = 48;
    t.create(w, h);
    struct Bell { float x, y; };
    const Bell bells[3] = {{15.0f, 20.0f}, {24.0f, 26.0f}, {33.0f, 20.0f}};
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            float fx = x + 0.5f;
            float fy = y + 0.5f;
            uint32_t c = 0x00000000;
            for (const auto& bell : bells) {
                float dx = fx - bell.x;
                float dy = fy - bell.y;
                float tt = (dy + 6.0f) / 12.0f;
                if (tt < 0.0f || tt > 1.0f) continue;
                float half_w = 2.5f + 3.5f * std::pow(tt, 0.7f);
                float bottom = 1.0f - 0.12f * std::cos(dx * 1.8f);
                if (tt > bottom) continue;
                if (std::abs(dx) > half_w) continue;
                float shade = 0.75f + 0.25f * (1.0f - std::abs(dx) / half_w) +
                              0.15f * (1.0f - tt);
                int r = static_cast<int>((70 + 60 * (1.0f - tt)) * shade);
                int g = static_cast<int>((110 + 60 * (1.0f - tt)) * shade);
                int b = static_cast<int>((230 + 25 * (1.0f - tt)) * shade);
                if (dx < -1.0f && dy < -2.0f) { r += 20; g += 20; b += 15; }
                c = px::rgb(r, g, b);
                if (dy < -4.5f && std::abs(dx) < 2.5f)
                    c = px::rgb(58, 128, 52);
                if (std::abs(dx) < 1.0f && dy > 4.0f && dy < 6.0f)
                    c = px::rgb(245, 215, 80);
            }
            t.set_pixel(x, y, c);
        }
    }
}

void TextureManager::generate_flower_buttercup(Texture& t) {
    int w = 48, h = 48;
    t.create(w, h);
    const int petals = 5;
    const float sector = FLOWER_TAU / petals;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            float dx = x + 0.5f - 24.0f;
            float dy = y + 0.5f - 24.0f;
            float dist = std::sqrt(dx * dx + dy * dy);
            float ang = std::atan2(dy, dx);
            uint32_t c = 0x00000000;

            float a = fold_angle(ang, sector);
            float radial = dist * std::cos(a);
            float tang = dist * std::sin(a);
            float u = (radial - 10.0f) / 10.0f;
            float v = tang / 8.5f;
            float d = u * u + v * v;
            if (d <= 1.0f) {
                float shade = 0.80f + 0.20f * (1.0f - std::sqrt(d));
                float tip = std::clamp((radial - 6.0f) / 14.0f, 0.0f, 1.0f);
                int r = static_cast<int>((245 + 10 * tip) * shade);
                int g = static_cast<int>((205 + 35 * tip) * shade);
                int b = static_cast<int>((30 + 20 * tip) * shade);
                if (std::abs(tang) < 0.6f && radial > 4.0f) {
                    r = static_cast<int>(r * 0.90f);
                    g = static_cast<int>(g * 0.90f);
                    b = static_cast<int>(b * 0.90f);
                }
                if (dx < -3.0f && dy < -3.0f && radial > 6.0f) {
                    r += 15; g += 15; b += 10;
                }
                c = px::rgb(r, g, b);
            }
            if (dist <= 4.2f) {
                float t2 = dist / 4.2f;
                c = px::mix(px::rgb(225, 195, 50), px::rgb(190, 155, 30), t2);
                if (px::hash2(x, y) > 0.72f)
                    c = px::rgb(150, 115, 25);
            }
            t.set_pixel(x, y, c);
        }
    }
}

void TextureManager::generate_goal() {
    int w = 16, h = 16;
    goal_.create(w, h);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            uint32_t c;
            int chk = (x / 2 + y / 2) & 1;
            if (chk)
                c = 0xFFFFFFFF;
            else
                c = 0xFF222222;
            bool border = x < 1 || x >= 15 || y < 1 || y >= 15;
            if (border)
                c = 0xFF444444;
            goal_.set_pixel(x, y, c);
        }
    }
}
