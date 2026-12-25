#include "fish_aquarium.hpp"
#include "color_wash.hpp"
#include "pixel_art.hpp"
#include "ui/game_keys.hpp"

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

static int floor_y_at(int x) {
    return 186 + static_cast<int>(3.0f * std::sin(x * 0.045f) +
                                  2.0f * std::sin(x * 0.11f + 1.3f));
}

// ---------------------------------------------------------------------------
// Static reef / sand decorations (baked once into the background buffer).
// ---------------------------------------------------------------------------

static void draw_scallop(uint32_t* buf, int w, int h, int cx, int cy, int r,
                         uint32_t color) {
    for (int y = cy - r - 1; y <= cy + 2; ++y) {
        for (int x = cx - r - 1; x <= cx + r + 1; ++x) {
            float dx = static_cast<float>(x - cx);
            float dy = static_cast<float>(y - cy);
            if (dy > 1.0f || dy < -static_cast<float>(r)) continue;
            float dist = std::sqrt(dx * dx + dy * dy);
            if (dist > r || dist < 1.2f) continue;
            float ang = std::atan2(-dy, dx);
            if (std::abs(ang) > 1.15f) continue;
            float ridge = std::sin(ang * 9.0f);
            float shade = 0.84f + 0.16f * ridge;
            if (dist > r - 1.5f || std::abs(ang) > 1.0f) shade *= 0.78f;
            px::blend(buf, w, h, x, y, px::shade(color, shade), 1.0f);
        }
    }
    px::ellipse(buf, w, h, static_cast<float>(cx), static_cast<float>(cy + 1),
                2.5f, 1.8f, px::shade(color, 0.7f));
}

static void draw_conch(uint32_t* buf, int w, int h, int cx, int cy, int r,
                       uint32_t color) {
    for (int i = 0; i < 6; ++i) {
        float a = i * 0.9f;
        float rr = r * (1.0f - i * 0.13f);
        float px_ = cx + std::cos(a) * i * 1.1f;
        float py_ = cy - std::sin(a) * i * 0.9f;
        uint32_t c = px::shade(color, 0.78f + 0.22f * (i % 2));
        px::circle(buf, w, h, px_, py_, rr, c);
        px::circle(buf, w, h, px_ - rr * 0.3f, py_ - rr * 0.3f, rr * 0.35f,
                   px::shade(color, 1.15f), 0.6f);
    }
    px::ellipse(buf, w, h, static_cast<float>(cx + 2), static_cast<float>(cy + 2),
                2.2f, 1.4f, px::rgb(90, 55, 45));
}

static void draw_starfish(uint32_t* buf, int w, int h, int cx, int cy, int r,
                          uint32_t color) {
    for (int y = cy - r - 1; y <= cy + r + 1; ++y) {
        for (int x = cx - r - 1; x <= cx + r + 1; ++x) {
            float dx = static_cast<float>(x - cx);
            float dy = static_cast<float>(y - cy);
            float dist = std::sqrt(dx * dx + dy * dy);
            float ang = std::atan2(dy, dx);
            float arm = std::pow(std::abs(std::cos(ang * 2.5f)), 0.65f);
            float rad = r * (0.32f + 0.68f * arm);
            if (dist > rad) continue;
            float shade = 0.82f + 0.20f * (1.0f - dist / (rad + 0.001f));
            uint32_t c = px::shade(color, shade);
            if (px::hash2(x, y) > 0.86f)
                c = px::shade(color, 1.25f);
            px::blend(buf, w, h, x, y, c, 1.0f);
        }
    }
}

static void draw_brain_coral(uint32_t* buf, int w, int h, int cx, int cy, int r,
                             uint32_t color) {
    for (int y = cy - r; y <= cy + 2; ++y) {
        for (int x = cx - r; x <= cx + r; ++x) {
            float dx = static_cast<float>(x - cx);
            float dy = static_cast<float>(y - cy);
            float d = (dx * dx) / (r * r) + (dy * dy) / (r * r * 0.62f);
            if (d > 1.0f || dy > 1.0f) continue;
            float groove = std::sin(dx * 0.55f + std::sin(dy * 0.4f) * 2.0f) *
                           std::sin(dy * 0.6f + dx * 0.15f);
            float shade = 0.78f + 0.22f * groove;
            if (dx < -r * 0.15f && dy < -r * 0.15f) shade += 0.12f;
            if (dy > -2.0f) shade *= 0.72f;
            px::blend(buf, w, h, x, y, px::shade(color, shade), 1.0f);
        }
    }
}

static void draw_branch(uint32_t* buf, int w, int h, float x, float y,
                        float angle, float len, float thick, uint32_t color,
                        int depth) {
    float ex = x + std::cos(angle) * len;
    float ey = y + std::sin(angle) * len;
    px::capsule(buf, w, h, x, y, ex, ey, thick, color);
    px::circle(buf, w, h, ex, ey, thick * 0.9f, px::shade(color, 1.12f), 0.8f);
    if (depth <= 0) return;
    float spread = 0.45f + 0.08f * depth;
    draw_branch(buf, w, h, ex, ey, angle - spread, len * 0.72f, thick * 0.76f,
                px::shade(color, 1.05f), depth - 1);
    draw_branch(buf, w, h, ex, ey, angle + spread, len * 0.72f, thick * 0.76f,
                px::shade(color, 0.95f), depth - 1);
    if (depth >= 2)
        draw_branch(buf, w, h, ex, ey, angle + 0.05f, len * 0.62f, thick * 0.68f,
                    px::shade(color, 1.10f), depth - 1);
}

static void draw_staghorn(uint32_t* buf, int w, int h, int base_x, int base_y,
                          int height, uint32_t color) {
    draw_branch(buf, w, h, static_cast<float>(base_x),
                static_cast<float>(base_y), -1.5707963f - 0.28f, height * 0.42f,
                2.6f, color, 3);
    draw_branch(buf, w, h, static_cast<float>(base_x),
                static_cast<float>(base_y), -1.5707963f + 0.30f, height * 0.46f,
                2.6f, px::shade(color, 0.94f), 3);
    draw_branch(buf, w, h, static_cast<float>(base_x),
                static_cast<float>(base_y), -1.5707963f, height * 0.52f, 2.8f,
                px::shade(color, 1.05f), 3);
}

static void draw_tube_sponges(uint32_t* buf, int w, int h, int cx, int base_y,
                              uint32_t color) {
    const int offs[] = {-13, -6, 1, 8, 14};
    const int heights[] = {15, 24, 19, 27, 13};
    for (int i = 0; i < 5; ++i) {
        int x = cx + offs[i];
        int top = base_y - heights[i];
        uint32_t c = px::shade(color, 0.82f + 0.08f * (i % 3));
        px::capsule(buf, w, h, static_cast<float>(x),
                    static_cast<float>(base_y), static_cast<float>(x),
                    static_cast<float>(top), 3.2f, c);
        px::capsule(buf, w, h, static_cast<float>(x - 1),
                    static_cast<float>(base_y - 2), static_cast<float>(x - 1),
                    static_cast<float>(top + 2), 1.0f, px::shade(c, 1.25f),
                    0.55f);
        px::ellipse(buf, w, h, static_cast<float>(x), static_cast<float>(top),
                    2.6f, 1.5f, px::shade(c, 0.45f));
        px::ellipse(buf, w, h, static_cast<float>(x), static_cast<float>(top),
                    1.5f, 0.8f, px::rgb(25, 18, 30), 0.8f);
    }
}

static void draw_sea_fan(uint32_t* buf, int w, int h, int cx, int base_y,
                         int height, uint32_t color) {
    px::ellipse(buf, w, h, static_cast<float>(cx),
                static_cast<float>(base_y - height * 0.55f),
                height * 0.55f, height * 0.50f, color, 0.16f);
    for (int i = 0; i < 5; ++i) {
        float a = -1.5707963f + (i - 2) * 0.32f;
        draw_branch(buf, w, h, static_cast<float>(cx),
                    static_cast<float>(base_y), a, height * 0.38f, 1.4f, color,
                    3);
    }
}

// ---------------------------------------------------------------------------
// Scene setup
// ---------------------------------------------------------------------------

FishAquariumEffect::FishAquariumEffect() = default;

bool FishAquariumEffect::handles_key(KeySymbol ks) const {
    return gamekeys::is_movement_key(ks) || ks == KEY_TAB;
}

void FishAquariumEffect::on_key(KeySymbol ks, bool press) {
    if (gamekeys::is_up(ks)) key_up_ = press;
    else if (gamekeys::is_down(ks)) key_down_ = press;
    else if (gamekeys::is_left(ks)) key_left_ = press;
    else if (gamekeys::is_right(ks)) key_right_ = press;
    else if (ks == KEY_TAB && press) select_next();
}

void FishAquariumEffect::on_pointer(float nx, float ny, int button,
                                    bool press) {
    if (!press) return;
    float cx = std::clamp(nx, 0.0f, 1.0f) * static_cast<float>(RENDER_W);
    float cy = std::clamp(ny, 0.0f, 1.0f) * static_cast<float>(RENDER_H);
    if (button == 1) {
        feed_at(cx, cy);
    } else if (button == 0) {
        select_at(cx, cy);
    }
}

void FishAquariumEffect::feed_at(float cx, float cy) {
    const uint32_t flake_cols[] = {
        px::rgb(224, 176, 96), px::rgb(198, 128, 70),
        px::rgb(164, 184, 84), px::rgb(224, 116, 74)};
    float bx = std::clamp(cx, 10.0f, static_cast<float>(RENDER_W - 10));
    float by = std::clamp(cy, 18.0f, 168.0f);
    for (int i = 0; i < 5; ++i) {
        Food fd;
        fd.x = std::clamp(bx + rand_float(-7.0f, 7.0f), 6.0f,
                          static_cast<float>(RENDER_W - 6));
        fd.y = by + rand_float(-5.0f, 5.0f);
        fd.vy = rand_float(4.0f, 9.0f);
        fd.phase = rand_float(0.0f, TAU);
        fd.life = rand_float(11.0f, 16.0f);
        fd.size = rand_float(1.0f, 1.8f);
        fd.color = flake_cols[rand_int(0, 3)];
        food_.push_back(fd);
    }
}

void FishAquariumEffect::select_at(float cx, float cy) {
    int best = -1;
    float best_d = 1e9f;
    for (size_t i = 0; i < fish_.size(); ++i) {
        const Fish& f = fish_[i];
        float fy = f.base_y +
                   std::sin(time_ * f.bob_freq + f.bob_phase) * f.bob_amp;
        float rx = std::max(8.0f, f.len * 1.65f);
        float ry = std::max(6.0f, f.height * 2.1f);
        float dx = (cx - f.x) / rx;
        float dy = (cy - fy) / ry;
        float d = dx * dx + dy * dy;
        if (d <= 1.0f && d < best_d) {
            best_d = d;
            best = static_cast<int>(i);
        }
    }
    selected_fish_ = best;
}

void FishAquariumEffect::select_next() {
    if (fish_.empty()) {
        selected_fish_ = -1;
        return;
    }
    int n = static_cast<int>(fish_.size());
    selected_fish_ = (selected_fish_ < 0) ? 0 : (selected_fish_ + 1) % n;
}

void FishAquariumEffect::update_food(float dt) {
    for (auto& fd : food_) {
        if (fd.eaten) continue;
        fd.phase += dt * 1.6f;
        fd.y += fd.vy * dt;
        fd.x += std::sin(time_ * 1.1f + fd.phase) * 2.5f * dt;
        float floor = static_cast<float>(floor_y_at(static_cast<int>(fd.x)) - 2);
        if (fd.y > floor) {
            fd.y = floor;
            fd.vy = 0.0f;
        }
        fd.life -= dt;
    }
    food_.erase(std::remove_if(food_.begin(), food_.end(),
                               [](const Food& f) {
                                   return f.eaten || f.life <= 0.0f;
                               }),
                food_.end());
}

void FishAquariumEffect::draw_food() {
    uint32_t* buf = cache_.data();
    for (const auto& fd : food_) {
        float a = (fd.life < 2.0f) ? fd.life / 2.0f : 1.0f;
        float bob = std::sin(time_ * 1.8f + fd.phase) * 0.35f;
        px::circle(buf, RENDER_W, RENDER_H, fd.x, fd.y + bob, fd.size + 0.45f,
                   px::shade(fd.color, 0.5f), a * 0.75f);
        px::circle(buf, RENDER_W, RENDER_H, fd.x, fd.y + bob, fd.size, fd.color,
                   a);
        px::circle(buf, RENDER_W, RENDER_H, fd.x - fd.size * 0.3f,
                   fd.y + bob - fd.size * 0.3f, fd.size * 0.42f,
                   px::rgb(255, 242, 208), a * 0.8f);
    }
}

void FishAquariumEffect::draw_selection_marker(const Fish& f) {
    uint32_t* buf = cache_.data();
    float fy = f.base_y + std::sin(time_ * f.bob_freq + f.bob_phase) * f.bob_amp;
    float rx = std::max(12.0f, f.len * 1.65f + 4.0f);
    float ry = std::max(10.0f, f.height * 2.05f + 3.0f);
    for (int k = 0; k < 24; k += 2) {
        float a = static_cast<float>(k) * (TAU / 24.0f) + time_ * 0.7f;
        px::circle(buf, RENDER_W, RENDER_H, f.x + std::cos(a) * rx,
                   fy + std::sin(a) * ry, 1.25f, px::rgb(255, 242, 156), 0.98f);
    }
    // Small pointer above the fish.
    float tip_y = fy - ry - 5.0f - std::sin(time_ * 4.0f) * 1.0f;
    px::triangle(buf, RENDER_W, RENDER_H, f.x - 3.4f, tip_y - 3.6f,
                 f.x + 3.4f, tip_y - 3.6f, f.x, tip_y + 1.6f,
                 px::rgb(255, 242, 166), 0.98f);
}

void FishAquariumEffect::init_scene() {
    cache_.assign(static_cast<size_t>(RENDER_W) * RENDER_H, 0xFF04223A);
    build_background();

    fish_.resize(8);
    for (auto& f : fish_)
        respawn_fish(f, /*at_edge=*/false);

    shrimp_.clear();
    for (int i = 0; i < 3; ++i) {
        Shrimp s;
        s.x = rand_float(20.0f, RENDER_W - 20.0f);
        s.speed = rand_float(5.0f, 12.0f) * (rand_int(0, 1) ? 1.0f : -1.0f);
        s.phase = rand_float(0.0f, TAU);
        s.color = (i == 0) ? px::rgb(245, 135, 120)
                           : (i == 1 ? px::rgb(255, 170, 110)
                                     : px::rgb(235, 105, 145));
        shrimp_.push_back(s);
    }

    octopus_.clear();
    octopus_.push_back({205.0f, 168.0f, rand_float(0.0f, TAU), 5.0f,
                        px::rgb(180, 82, 165)});

    jellyfish_.clear();
    for (int i = 0; i < 2; ++i) {
        Jellyfish j;
        j.x = rand_float(40.0f, RENDER_W - 40.0f);
        j.base_y = rand_float(40.0f, 150.0f);
        j.phase = rand_float(0.0f, TAU);
        j.speed = rand_float(4.0f, 8.0f);
        j.drift = rand_float(0.5f, 1.1f);
        j.color = (i == 0) ? px::rgb(235, 150, 220) : px::rgb(140, 200, 245);
        jellyfish_.push_back(j);
    }

    crabs_.clear();
    crabs_.push_back({110.0f, 0.0f, 9.0f, rand_float(0.0f, TAU),
                      px::rgb(235, 92, 62)});

    seahorses_.clear();
    seahorses_.push_back({300.0f, 140.0f, rand_float(0.0f, TAU),
                          px::rgb(245, 185, 70)});

    kelp_.clear();
    kelp_.push_back({24, 82, rand_float(0.0f, TAU), rand_float(0.6f, 1.0f), 0,
                     px::rgb(64, 128, 62)});
    kelp_.push_back({88, 34, rand_float(0.0f, TAU), rand_float(0.7f, 1.1f), 1,
                     px::rgb(160, 62, 92)});
    kelp_.push_back({148, 66, rand_float(0.0f, TAU), rand_float(0.6f, 1.0f), 0,
                     px::rgb(74, 140, 68)});
    kelp_.push_back({238, 38, rand_float(0.0f, TAU), rand_float(0.7f, 1.1f), 1,
                     px::rgb(175, 72, 105)});
    kelp_.push_back({352, 88, rand_float(0.0f, TAU), rand_float(0.6f, 1.0f), 0,
                     px::rgb(60, 122, 60)});
    kelp_.push_back({372, 30, rand_float(0.0f, TAU), rand_float(0.7f, 1.1f), 1,
                     px::rgb(150, 58, 88)});

    seagrass_.clear();
    const int grass_x[] = {44, 132, 182, 262, 312, 366};
    for (int gx : grass_x) {
        SeaGrass g;
        g.base_x = gx;
        g.height = rand_int(14, 30);
        g.phase = rand_float(0.0f, TAU);
        g.blades = rand_int(4, 7);
        g.color = (rand_int(0, 1) == 0) ? px::rgb(62, 150, 72)
                                        : px::rgb(80, 168, 84);
        seagrass_.push_back(g);
    }

    anemones_.clear();
    anemones_.push_back({142, floor_y_at(142) - 2, rand_float(0.0f, TAU), 12,
                         px::rgb(225, 110, 160), px::rgb(255, 190, 220)});
    anemones_.push_back({256, floor_y_at(256) - 2, rand_float(0.0f, TAU), 12,
                         px::rgb(120, 190, 150), px::rgb(210, 245, 190)});

    bubbles_.resize(14);
    for (auto& b : bubbles_)
        respawn_bubble(b);

    initialized_ = true;
}

void FishAquariumEffect::build_background() {
    bg_.assign(static_cast<size_t>(RENDER_W) * RENDER_H, 0xFF062A4A);

    const uint32_t top = px::rgb(4, 32, 64);
    const uint32_t mid = px::rgb(8, 70, 96);
    const uint32_t bot = px::rgb(12, 100, 104);
    for (int y = 0; y < RENDER_H; ++y) {
        float t = static_cast<float>(y) / static_cast<float>(RENDER_H - 1);
        uint32_t base = (t < 0.55f) ? px::mix(top, mid, t / 0.55f)
                                    : px::mix(mid, bot, (t - 0.55f) / 0.45f);
        for (int x = 0; x < RENDER_W; ++x) {
            int r, g, b;
            px::unpack(base, r, g, b);
            float n = (px::hash2(x, y) - 0.5f) * 4.0f;
            bg_[static_cast<size_t>(y) * RENDER_W + x] =
                px::rgb(static_cast<int>(r + n), static_cast<int>(g + n),
                        static_cast<int>(b + n));
        }
    }

    // Distant reef ridge.
    for (int x = 0; x < RENDER_W; ++x) {
        int ridge = 166 + static_cast<int>(5.0f * std::sin(x * 0.03f + 0.5f) +
                                           3.0f * std::sin(x * 0.07f));
        for (int y = ridge; y < RENDER_H; ++y) {
            uint32_t c = px::mix(bg_[static_cast<size_t>(y) * RENDER_W + x],
                                 px::rgb(8, 48, 64), 0.55f);
            bg_[static_cast<size_t>(y) * RENDER_W + x] = c;
        }
    }

    // Big dark rocks framing the reef.
    px::ellipse(bg_.data(), RENDER_W, RENDER_H, 34.0f, 190.0f, 34.0f, 22.0f,
                px::rgb(18, 58, 68));
    px::ellipse(bg_.data(), RENDER_W, RENDER_H, 350.0f, 192.0f, 38.0f, 18.0f,
                px::rgb(16, 54, 64));
    px::ellipse(bg_.data(), RENDER_W, RENDER_H, 190.0f, 190.0f, 22.0f, 10.0f,
                px::rgb(20, 62, 70), 0.8f);

    // Sandy floor.
    const uint32_t sand_top = px::rgb(216, 192, 138);
    const uint32_t sand_bot = px::rgb(170, 140, 92);
    for (int x = 0; x < RENDER_W; ++x) {
        int fy = floor_y_at(x);
        for (int y = fy; y < RENDER_H; ++y) {
            float t = static_cast<float>(y - fy) /
                      static_cast<float>(std::max(1, RENDER_H - fy));
            uint32_t base = px::mix(sand_top, sand_bot, t);
            int r, g, b;
            px::unpack(base, r, g, b);
            float n = (px::hash2(x, y) - 0.5f) * 18.0f;
            if (px::hash2(x * 3, y * 5) > 0.86f) n -= 18.0f;
            bg_[static_cast<size_t>(y) * RENDER_W + x] =
                px::rgb(static_cast<int>(r + n), static_cast<int>(g + n * 0.9f),
                        static_cast<int>(b + n * 0.7f));
        }
        // Bright dune lip.
        if (fy >= 0 && fy < RENDER_H)
            bg_[static_cast<size_t>(fy) * RENDER_W + x] = px::rgb(232, 210, 158);
    }

    // Sand ripples.
    for (int i = 0; i < 10; ++i) {
        float base_y = 194.0f + i * 2.2f;
        for (int x = 0; x < RENDER_W; ++x) {
            int y = static_cast<int>(base_y + 1.5f * std::sin(x * 0.06f + i));
            if (y >= floor_y_at(x) && y < RENDER_H)
                px::blend(bg_.data(), RENDER_W, RENDER_H, x, y,
                          px::rgb(150, 120, 78), 0.22f);
        }
    }

    // Pebbles.
    for (int i = 0; i < 34; ++i) {
        int x = rand_int(4, RENDER_W - 4);
        int y = floor_y_at(x) + rand_int(2, 20);
        int r = rand_int(1, 3);
        int shade = rand_int(90, 150);
        uint32_t c = px::rgb(shade, shade * 3 / 4, shade / 2);
        px::circle(bg_.data(), RENDER_W, RENDER_H, static_cast<float>(x),
                   static_cast<float>(y), static_cast<float>(r), c);
        px::circle(bg_.data(), RENDER_W, RENDER_H, static_cast<float>(x - 1),
                   static_cast<float>(y - 1), static_cast<float>(r) * 0.45f,
                   px::shade(c, 1.25f), 0.7f);
    }

    // Shells and starfish on the sand.
    draw_scallop(bg_.data(), RENDER_W, RENDER_H, 72, floor_y_at(72) + 9, 8,
                 px::rgb(240, 210, 190));
    draw_conch(bg_.data(), RENDER_W, RENDER_H, 300, floor_y_at(300) + 11, 7,
               px::rgb(235, 190, 160));
    draw_starfish(bg_.data(), RENDER_W, RENDER_H, 190, floor_y_at(190) + 13, 7,
                  px::rgb(235, 110, 70));
    draw_starfish(bg_.data(), RENDER_W, RENDER_H, 122, floor_y_at(122) + 17, 5,
                  px::rgb(240, 150, 80));

    // Corals and reef structures.
    draw_brain_coral(bg_.data(), RENDER_W, RENDER_H, 52, floor_y_at(52) + 2, 18,
                     px::rgb(215, 110, 120));
    draw_staghorn(bg_.data(), RENDER_W, RENDER_H, 330, floor_y_at(330) + 2, 34,
                  px::rgb(225, 105, 70));
    draw_tube_sponges(bg_.data(), RENDER_W, RENDER_H, 112,
                      floor_y_at(112) + 2, px::rgb(230, 170, 70));
    draw_sea_fan(bg_.data(), RENDER_W, RENDER_H, 278, floor_y_at(278) + 2, 34,
                 px::rgb(190, 80, 150));
    draw_staghorn(bg_.data(), RENDER_W, RENDER_H, 160, floor_y_at(160) + 2, 24,
                  px::rgb(205, 90, 140));
}

void FishAquariumEffect::respawn_fish(Fish& f, bool at_edge) {
    int kind_roll = rand_int(0, 9);
    if (kind_roll < 2) f.kind = FishKind::Clown;
    else if (kind_roll < 4) f.kind = FishKind::Tang;
    else if (kind_roll < 6) f.kind = FishKind::Angelfish;
    else if (kind_roll < 8) f.kind = FishKind::Guppy;
    else f.kind = FishKind::Puffer;

    float speed_lo = 14.0f, speed_hi = 34.0f;
    float y_lo = 40.0f, y_hi = 150.0f;
    switch (f.kind) {
        case FishKind::Clown:
            f.len = rand_float(10.0f, 13.0f);
            f.height = rand_float(6.0f, 8.0f);
            f.body = px::rgb(255, 120, 30);
            f.belly = px::rgb(255, 175, 85);
            f.accent = px::rgb(255, 245, 230);
            f.fin = px::rgb(240, 90, 20);
            break;
        case FishKind::Tang:
            f.len = rand_float(11.0f, 14.0f);
            f.height = rand_float(7.0f, 9.0f);
            f.body = px::rgb(40, 110, 220);
            f.belly = px::rgb(90, 160, 245);
            f.accent = px::rgb(255, 215, 60);
            f.fin = px::rgb(255, 215, 60);
            break;
        case FishKind::Angelfish:
            f.len = rand_float(9.0f, 11.0f);
            f.height = rand_float(10.0f, 12.0f);
            f.body = px::rgb(245, 225, 140);
            f.belly = px::rgb(255, 245, 200);
            f.accent = px::rgb(45, 45, 55);
            f.fin = px::rgb(230, 190, 90);
            speed_lo = 12.0f;
            speed_hi = 24.0f;
            break;
        case FishKind::Guppy: {
            f.len = rand_float(6.0f, 8.0f);
            f.height = rand_float(4.0f, 5.0f);
            const uint32_t bodies[] = {px::rgb(70, 190, 190), px::rgb(150, 100, 220),
                                       px::rgb(240, 150, 60), px::rgb(90, 200, 120)};
            const uint32_t tails[] = {px::rgb(255, 120, 190), px::rgb(255, 220, 90),
                                      px::rgb(120, 220, 255), px::rgb(255, 150, 90)};
            int pick = rand_int(0, 3);
            f.body = bodies[pick];
            f.belly = px::shade(f.body, 1.25f);
            f.accent = tails[pick];
            f.fin = tails[pick];
            speed_lo = 20.0f;
            speed_hi = 40.0f;
            y_lo = 35.0f;
            y_hi = 130.0f;
            break;
        }
        case FishKind::Puffer:
            f.len = rand_float(8.0f, 10.0f);
            f.height = rand_float(8.0f, 10.0f);
            f.body = px::rgb(235, 200, 120);
            f.belly = px::rgb(250, 235, 190);
            f.accent = px::rgb(140, 100, 60);
            f.fin = px::rgb(220, 170, 90);
            speed_lo = 10.0f;
            speed_hi = 20.0f;
            y_lo = 60.0f;
            y_hi = 150.0f;
            break;
    }

    bool goes_right = rand_int(0, 1) == 0;
    float speed = rand_float(speed_lo, speed_hi);
    f.speed = goes_right ? speed : -speed;
    f.x = at_edge ? (goes_right ? -f.len * 2.0f : RENDER_W + f.len * 2.0f)
                  : rand_float(0.0f, static_cast<float>(RENDER_W));
    f.base_y = rand_float(y_lo, y_hi);
    f.bob_phase = rand_float(0.0f, TAU);
    f.bob_freq = rand_float(1.2f, 2.2f);
    f.bob_amp = rand_float(3.0f, 7.0f);
    f.tail_phase = rand_float(0.0f, TAU);
}

void FishAquariumEffect::respawn_bubble(Bubble& b) {
    b.x = rand_float(10.0f, RENDER_W - 10.0f);
    b.y = rand_float(RENDER_H - 15.0f, RENDER_H + 20.0f);
    b.speed = rand_float(10.0f, 24.0f);
    b.phase = rand_float(0.0f, TAU);
    b.radius = rand_int(1, 3);
}

void FishAquariumEffect::update_entities(float dt) {
    for (size_t fi = 0; fi < fish_.size(); ++fi) {
        Fish& f = fish_[fi];
        bool selected = (static_cast<int>(fi) == selected_fish_);
        if (selected) {
            float vx = (key_right_ ? 1.0f : 0.0f) - (key_left_ ? 1.0f : 0.0f);
            float vy = (key_down_ ? 1.0f : 0.0f) - (key_up_ ? 1.0f : 0.0f);
            if (vx != 0.0f) {
                f.speed = vx > 0.0f ? std::max(std::abs(f.speed), 46.0f)
                                    : -std::max(std::abs(f.speed), 46.0f);
                f.x += vx * 64.0f * dt;
            } else {
                f.x += f.speed * 0.22f * dt;
            }
            if (vy != 0.0f) f.base_y += vy * 46.0f * dt;
            f.x = std::clamp(f.x, 16.0f, static_cast<float>(RENDER_W - 16));
            f.base_y = std::clamp(f.base_y, 26.0f, 158.0f);
            for (auto& fd : food_) {
                if (!fd.eaten && std::abs(fd.x - f.x) < f.len * 0.9f &&
                    std::abs(fd.y - f.base_y) < f.height * 1.2f)
                    fd.eaten = true;
            }
        } else {
            if (!food_.empty()) {
                int target = -1;
                float best = 110.0f * 110.0f;
                for (size_t j = 0; j < food_.size(); ++j) {
                    if (food_[j].eaten) continue;
                    float dx = food_[j].x - f.x;
                    float dy = food_[j].y - f.base_y;
                    float d2 = dx * dx + dy * dy;
                    if (d2 < best) {
                        best = d2;
                        target = static_cast<int>(j);
                    }
                }
                if (target >= 0) {
                    Food& fd = food_[static_cast<size_t>(target)];
                    float dx = fd.x - f.x;
                    float dy = fd.y - f.base_y;
                    if (std::abs(dx) > f.len * 0.35f) {
                        float want = dx > 0.0f ? 1.0f : -1.0f;
                        if ((f.speed > 0.0f) != (want > 0.0f))
                            f.speed = -f.speed * 1.12f;
                    }
                    f.base_y += std::clamp(dy, -1.0f, 1.0f) * 42.0f * dt;
                    f.base_y = std::clamp(f.base_y, 24.0f, 160.0f);
                    if (std::abs(dx) < f.len * 0.75f &&
                        std::abs(dy) < f.height * 1.15f)
                        fd.eaten = true;
                }
            }
            f.x += f.speed * dt;
            if (f.speed > 0.0f && f.x > RENDER_W + f.len * 2.0f + 4.0f)
                respawn_fish(f, /*at_edge=*/true);
            else if (f.speed < 0.0f && f.x < -f.len * 2.0f - 4.0f)
                respawn_fish(f, /*at_edge=*/true);
        }
    }

    for (auto& s : shrimp_) {
        s.x += s.speed * dt;
        if (s.speed > 0.0f && s.x > RENDER_W + 12.0f) {
            s.x = -12.0f;
            s.speed = rand_float(5.0f, 12.0f);
        } else if (s.speed < 0.0f && s.x < -12.0f) {
            s.x = RENDER_W + 12.0f;
            s.speed = -rand_float(5.0f, 12.0f);
        }
    }

    for (auto& o : octopus_) {
        o.x += o.speed * dt;
        if (o.x > RENDER_W + 30.0f) o.x = -30.0f;
    }

    for (auto& j : jellyfish_) {
        j.base_y -= j.speed * dt;
        j.x += std::sin(time_ * j.drift + j.phase) * 6.0f * dt;
        if (j.base_y < -30.0f) {
            j.base_y = RENDER_H + 20.0f;
            j.x = rand_float(30.0f, RENDER_W - 30.0f);
        }
    }

    for (auto& c : crabs_) {
        c.x += c.speed * dt;
        if (c.x > RENDER_W + 16.0f) c.x = -16.0f;
    }

    for (auto& b : bubbles_) {
        b.y -= b.speed * dt;
        b.x += std::sin(time_ * 1.5f + b.phase + b.y * 0.05f) * 4.0f * dt;
        if (b.y < 4.0f)
            respawn_bubble(b);
    }
}

void FishAquariumEffect::update(float dt) {
    if (!initialized_)
        init_scene();

    time_ += dt;
    update_food(dt);
    std::copy(bg_.begin(), bg_.end(), cache_.begin());
    draw_water_rays();
    update_entities(dt);

    for (const auto& k : kelp_)
        draw_kelp(k);
    for (const auto& g : seagrass_)
        draw_seagrass(g);
    for (const auto& a : anemones_)
        draw_anemone(a);
    for (const auto& j : jellyfish_)
        draw_jellyfish(j);
    for (const auto& f : fish_)
        draw_fish(f);
    draw_food();
    if (selected_fish_ >= 0 &&
        selected_fish_ < static_cast<int>(fish_.size()))
        draw_selection_marker(fish_[static_cast<size_t>(selected_fish_)]);
    for (const auto& s : shrimp_)
        draw_shrimp(s);
    for (const auto& c : crabs_)
        draw_crab(c);
    for (const auto& s : seahorses_)
        draw_seahorse(s);
    for (const auto& o : octopus_)
        draw_octopus(o);
    for (const auto& b : bubbles_)
        draw_bubble(b);
    draw_foreground_grass();

    // Slow, subtle color drift across the whole scene — mitigates burn-in
    // from the same colors sitting in the same spot for hours. Cheap: runs
    // once per frame over the low-res cache, not the real screen size.
    apply_color_wash(cache_.data(), RENDER_W, RENDER_H, time_, 0.08f);
}

// ---------------------------------------------------------------------------
// Dynamic drawing
// ---------------------------------------------------------------------------

void FishAquariumEffect::draw_water_rays() {
    uint32_t* buf = cache_.data();
    for (int i = 0; i < 5; ++i) {
        float base_x = 40.0f + i * 80.0f +
                       std::sin(time_ * 0.15f + i * 1.7f) * 18.0f;
        float slant = 0.25f + 0.08f * std::sin(time_ * 0.1f + i);
        for (int y = 0; y < RENDER_H; ++y) {
            float cx = base_x + y * slant;
            float half_w = 5.0f + y * 0.10f;
            int x0 = std::max(0, static_cast<int>(cx - half_w));
            int x1 = std::min(RENDER_W - 1, static_cast<int>(cx + half_w));
            float alpha = 0.045f * (1.0f - static_cast<float>(y) / RENDER_H * 0.5f);
            const uint32_t ray_color = px::rgb(190, 235, 255);
            for (int x = x0; x <= x1; ++x)
                px::blend(buf, RENDER_W, RENDER_H, x, y, ray_color, alpha);
        }
    }
}

void FishAquariumEffect::draw_kelp(const Kelp& k) {
    uint32_t* buf = cache_.data();
    int base_y = floor_y_at(k.base_x) + 2;
    if (k.type == 0) {
        int segments = std::max(6, k.height / 8);
        float step = static_cast<float>(k.height) / segments;
        float prev_x = static_cast<float>(k.base_x);
        float prev_y = static_cast<float>(base_y);
        for (int s = 1; s <= segments; ++s) {
            float t = static_cast<float>(s) / segments;
            float amp = 2.0f + 6.0f * t;
            float sway = std::sin(time_ * k.speed + k.phase + t * 2.2f) * amp;
            float x = k.base_x + sway;
            float y = base_y - s * step;
            px::capsule(buf, RENDER_W, RENDER_H, prev_x, prev_y, x, y,
                        1.7f * (1.0f - 0.35f * t), k.color);
            if (s % 2 == 0 && s < segments) {
                int side = ((s / 2) % 2 == 0) ? 1 : -1;
                float lx = x + side * (5.0f + 2.0f * t);
                float ly = y - 2.0f;
                px::capsule(buf, RENDER_W, RENDER_H, x, y, lx, ly, 1.8f,
                            px::shade(k.color, 1.18f), 0.95f);
                px::capsule(buf, RENDER_W, RENDER_H, x, y, lx, ly, 0.7f,
                            px::shade(k.color, 1.45f), 0.5f);
            }
            prev_x = x;
            prev_y = y;
        }
    } else {
        int branches = 6;
        for (int i = 0; i < branches; ++i) {
            float t = static_cast<float>(i) / (branches - 1);
            float angle = -1.5707963f + (t - 0.5f) * 1.25f;
            float len = k.height * (0.72f + 0.28f * px::hash2(i, k.base_x));
            float px_ = static_cast<float>(k.base_x);
            float py_ = static_cast<float>(base_y);
            for (int s = 1; s <= 4; ++s) {
                float st = static_cast<float>(s) / 4.0f;
                float sway = std::sin(time_ * k.speed + k.phase + st * 2.0f +
                                      i * 0.7f) *
                             (1.5f + 4.0f * st);
                float nx = static_cast<float>(k.base_x) +
                           std::cos(angle) * len * st + sway;
                float ny = static_cast<float>(base_y) +
                           std::sin(angle) * len * st;
                px::capsule(buf, RENDER_W, RENDER_H, px_, py_, nx, ny,
                            1.3f * (1.0f - 0.35f * st), k.color);
                if (s >= 2) {
                    px::circle(buf, RENDER_W, RENDER_H, nx, ny, 1.7f,
                               px::shade(k.color, 1.22f), 0.9f);
                }
                px_ = nx;
                py_ = ny;
            }
        }
    }
}

void FishAquariumEffect::draw_seagrass(const SeaGrass& g) {
    uint32_t* buf = cache_.data();
    int base_y = floor_y_at(g.base_x) + 2;
    for (int i = 0; i < g.blades; ++i) {
        float off = (i - (g.blades - 1) * 0.5f) * 2.2f;
        float h = g.height * (0.72f + 0.28f * px::hash2(i, g.base_x));
        float sway = std::sin(time_ * 1.1f + g.phase + i * 0.7f) *
                     (2.0f + h * 0.12f);
        float x = g.base_x + off;
        uint32_t c = px::shade(g.color, 0.85f + 0.25f * px::hash2(i, 7));
        px::capsule(buf, RENDER_W, RENDER_H, x, static_cast<float>(base_y),
                    x + sway, static_cast<float>(base_y) - h, 1.0f, c, 0.95f);
    }
}

void FishAquariumEffect::draw_anemone(const Anemone& a) {
    uint32_t* buf = cache_.data();
    px::ellipse(buf, RENDER_W, RENDER_H, static_cast<float>(a.x),
                static_cast<float>(a.y + 1), 6.0f, 3.0f,
                px::shade(a.color, 0.65f));
    for (int i = 0; i < a.tentacles; ++i) {
        float t = static_cast<float>(i) / (a.tentacles - 1);
        float angle = -1.5707963f + (t - 0.5f) * 2.1f;
        float len = 11.0f + 4.0f * std::sin(i * 1.7f);
        float px_ = static_cast<float>(a.x) + (t - 0.5f) * 5.0f;
        float py_ = static_cast<float>(a.y);
        for (int s = 1; s <= 4; ++s) {
            float st = static_cast<float>(s) / 4.0f;
            float sway = std::sin(time_ * 1.3f + a.phase + i * 0.6f +
                                  st * 2.2f) *
                         (1.5f + 3.0f * st);
            float nx = static_cast<float>(a.x) + (t - 0.5f) * 5.0f +
                       std::cos(angle) * len * st + sway;
            float ny = static_cast<float>(a.y) + std::sin(angle) * len * st;
            px::capsule(buf, RENDER_W, RENDER_H, px_, py_, nx, ny,
                        1.25f * (1.0f - 0.35f * st), a.color, 0.95f);
            if (s == 4)
                px::circle(buf, RENDER_W, RENDER_H, nx, ny, 1.5f, a.tip, 0.95f);
            px_ = nx;
            py_ = ny;
        }
    }
}

void FishAquariumEffect::draw_fish(const Fish& f) {
    uint32_t* buf = cache_.data();
    float y = f.base_y + std::sin(time_ * f.bob_freq + f.bob_phase) * f.bob_amp;
    float cx = f.x;
    float cy = y;
    bool right = f.speed > 0.0f;
    float dir = right ? 1.0f : -1.0f;
    float len = f.len;
    float h = f.height;
    float wag = std::sin(time_ * 7.0f + f.tail_phase) * 0.35f;

    // Tail fin.
    float tail_base_x = cx - dir * len * 0.82f;
    float tail_tip_x = cx - dir * len * 1.55f;
    float spread = h * (f.kind == FishKind::Guppy ? 1.45f : 0.95f);
    float tail_tip_y = cy + wag * h * 0.5f;
    px::triangle(buf, RENDER_W, RENDER_H, tail_base_x, cy, tail_tip_x,
                 tail_tip_y - spread, tail_tip_x, tail_tip_y + spread, f.fin,
                 0.95f);
    px::triangle(buf, RENDER_W, RENDER_H, tail_base_x, cy,
                 tail_tip_x * 0.9f + tail_base_x * 0.1f,
                 tail_tip_y - spread * 0.55f,
                 tail_tip_x * 0.9f + tail_base_x * 0.1f,
                 tail_tip_y + spread * 0.55f,
                 px::mix(f.fin, px::rgb(255, 255, 255), 0.25f), 0.45f);

    // Dorsal fin (and ventral fin for the tall angelfish).
    float dorsal_h = (f.kind == FishKind::Angelfish) ? 1.9f : 1.35f;
    px::triangle(buf, RENDER_W, RENDER_H, cx - dir * len * 0.15f,
                 cy - h * 0.75f, cx - dir * len * 0.45f, cy - h * dorsal_h,
                 cx + dir * len * 0.25f, cy - h * 0.75f, f.fin, 0.9f);
    if (f.kind == FishKind::Angelfish) {
        px::triangle(buf, RENDER_W, RENDER_H, cx - dir * len * 0.15f,
                     cy + h * 0.75f, cx - dir * len * 0.45f, cy + h * 1.7f,
                     cx + dir * len * 0.25f, cy + h * 0.75f, f.fin, 0.9f);
    }

    // Body. Profile, highlight and solid-pattern values only depend on u, so
    // precompute them once per column instead of running pow()/exp() inside
    // the per-pixel loop; row-dependent colours are mixed once per row.
    int bx0 = static_cast<int>(std::floor(cx - len * 1.1f));
    int bx1 = static_cast<int>(std::ceil(cx + len * 1.1f));
    int by0 = static_cast<int>(std::floor(cy - h * 1.3f));
    int by1 = static_cast<int>(std::ceil(cy + h * 1.3f));
    bx0 = std::max(0, bx0);
    by0 = std::max(0, by0);
    bx1 = std::min(RENDER_W - 1, bx1);
    by1 = std::min(RENDER_H - 1, by1);
    const int bwidth = bx1 - bx0 + 1;
    if (bwidth > 0 && by0 <= by1) {
        static constexpr int MAX_BODY_W = 64;
        float u_col[MAX_BODY_W];
        float prof_col[MAX_BODY_W];
        float spec_x_col[MAX_BODY_W];
        uint32_t solid_col[MAX_BODY_W];
        const int ncols = std::min(bwidth, MAX_BODY_W);
        for (int ci = 0; ci < ncols; ++ci) {
            int px_ = bx0 + ci;
            float u = (px_ + 0.5f - cx) * dir / len;
            u_col[ci] = u;
            float profile = 0.0f;
            if (u >= -1.05f && u <= 1.05f) {
                float uu = std::clamp(u, -1.0f, 1.0f);
                switch (f.kind) {
                    case FishKind::Angelfish:
                        profile = std::pow(std::max(0.0f, 1.0f - std::abs(uu)),
                                           0.55f);
                        break;
                    case FishKind::Puffer:
                        profile = std::sqrt(std::max(0.0f, 1.0f - uu * uu));
                        break;
                    case FishKind::Guppy:
                        profile = std::pow(std::max(0.0f, 1.0f - uu * uu),
                                           0.55f) * 0.85f;
                        break;
                    default:
                        profile = std::pow(std::max(0.0f, 1.0f - uu * uu),
                                           0.55f);
                        break;
                }
            }
            prof_col[ci] = profile;
            float du = u - 0.15f;
            spec_x_col[ci] = std::exp(-(du * du * 8.0f));

            uint32_t solid = 0;
            if (f.kind == FishKind::Clown) {
                const float stripes[3] = {-0.30f, 0.18f, 0.62f};
                for (float s : stripes) {
                    float dd = std::abs(u - s);
                    if (dd < 0.085f) solid = f.accent;
                    else if (dd < 0.125f) solid = px::rgb(30, 25, 25);
                }
            } else if (f.kind == FishKind::Angelfish) {
                const float stripes[3] = {-0.45f, 0.0f, 0.45f};
                for (float s : stripes)
                    if (std::abs(u - s) < 0.10f) solid = f.accent;
            }
            solid_col[ci] = solid;
        }

        const uint32_t tang_dark = px::rgb(20, 40, 100);
        for (int py = by0; py <= by1; ++py) {
            float v = (py + 0.5f - cy) / h;
            float vt = std::clamp(v * 0.5f + 0.5f, 0.0f, 1.0f);
            float shade = 0.80f + 0.28f * (v * 0.5f + 0.5f);
            uint32_t row_base = px::mix(f.body, f.belly, vt * 0.55f);
            float dv = v + 0.45f;
            float spec_y = std::exp(-(dv * dv * 12.0f));
            uint32_t guppy_spot_row = px::mix(row_base, f.accent, 0.5f);
            bool puffer_edge = f.kind == FishKind::Puffer && std::abs(v) > 0.75f;
            uint32_t puffer_edge_base =
                puffer_edge ? px::mix(row_base, f.belly, 0.5f) : row_base;
            uint32_t puffer_edge_accent =
                puffer_edge ? px::mix(f.accent, f.belly, 0.5f) : f.accent;

            for (int ci = 0; ci < ncols; ++ci) {
                float profile = prof_col[ci];
                if (profile <= 0.0f) continue;
                float d = std::abs(v) / profile;
                if (d > 1.0f) continue;
                int px_ = bx0 + ci;
                float cov = std::clamp((1.0f - d) * h * profile + 0.5f, 0.0f, 1.0f);
                float spec = spec_x_col[ci] * spec_y * 0.35f;
                float u = u_col[ci];

                uint32_t pat = solid_col[ci] ? solid_col[ci] : row_base;
                switch (f.kind) {
                    case FishKind::Tang:
                        if (std::abs(u - 0.05f) < 0.08f && v < 0.2f)
                            pat = px::rgb(25, 35, 80);
                        if (u > 0.75f)
                            pat = px::mix(pat, tang_dark, 0.5f);
                        break;
                    case FishKind::Guppy:
                        if (u < -0.35f)
                            pat = f.accent;
                        else if (px::hash2(px_, py) > 0.82f)
                            pat = guppy_spot_row;
                        break;
                    case FishKind::Puffer: {
                        bool spot = px::hash2(px_ / 2, py / 2) > 0.72f;
                        if (puffer_edge)
                            pat = spot ? puffer_edge_accent : puffer_edge_base;
                        else if (spot)
                            pat = f.accent;
                        break;
                    }
                    default:
                        break;
                }

                int r, g, b;
                px::unpack(pat, r, g, b);
                r = static_cast<int>(r * shade + 255.0f * spec);
                g = static_cast<int>(g * shade + 255.0f * spec);
                b = static_cast<int>(b * shade + 255.0f * spec);
                if (d > 0.88f) {
                    r = static_cast<int>(r * 0.75f);
                    g = static_cast<int>(g * 0.75f);
                    b = static_cast<int>(b * 0.75f);
                }
                px::blend(buf, RENDER_W, RENDER_H, px_, py, px::rgb(r, g, b), cov);
            }
        }
    }

    // Gill line.
    px::line(buf, RENDER_W, RENDER_H, cx + dir * len * 0.34f,
             cy - h * 0.35f, cx + dir * len * 0.29f, cy + h * 0.35f,
             px::shade(f.body, 0.68f), 0.5f);

    // Pectoral fin.
    float fin_wag = std::sin(time_ * 6.0f + f.tail_phase) * 0.8f;
    px::triangle(buf, RENDER_W, RENDER_H, cx + dir * len * 0.15f,
                 cy + h * 0.15f, cx - dir * len * 0.15f,
                 cy + h * 0.55f + fin_wag, cx + dir * len * 0.35f,
                 cy + h * 0.35f, f.fin, 0.75f);

    // Eye.
    float ex = cx + dir * len * 0.55f;
    float ey = cy - h * 0.18f;
    float eye_r = std::max(1.3f, h * 0.24f);
    px::circle(buf, RENDER_W, RENDER_H, ex, ey, eye_r, px::rgb(250, 250, 245));
    px::circle(buf, RENDER_W, RENDER_H, ex + dir * eye_r * 0.25f, ey,
               std::max(0.7f, eye_r * 0.55f), px::rgb(15, 15, 20));
    px::circle(buf, RENDER_W, RENDER_H, ex - eye_r * 0.25f, ey - eye_r * 0.25f,
               std::max(0.4f, eye_r * 0.22f), px::rgb(255, 255, 255), 0.9f);

    // Mouth.
    px::line(buf, RENDER_W, RENDER_H, cx + dir * len * 0.92f, cy + h * 0.08f,
             cx + dir * len * 0.78f, cy + h * 0.16f, px::rgb(40, 30, 30), 0.8f);
}

void FishAquariumEffect::draw_shrimp(const Shrimp& s) {
    uint32_t* buf = cache_.data();
    float y = floor_y_at(static_cast<int>(s.x)) - 3.0f +
              std::sin(time_ * 2.0f + s.phase) * 1.0f;
    float dir = s.speed > 0.0f ? 1.0f : -1.0f;
    float cx = s.x;

    // Tail fan.
    float tx = cx - dir * 6.0f;
    for (int i = -1; i <= 1; ++i) {
        px::capsule(buf, RENDER_W, RENDER_H, tx, y, tx - dir * 3.5f,
                    y + i * 2.1f, 1.0f, px::shade(s.color, 0.85f), 0.9f);
    }

    // Curved segmented body.
    float prev_x = tx, prev_y = y;
    for (int i = 1; i <= 6; ++i) {
        float t = static_cast<float>(i) / 6.0f;
        float bx = cx + dir * (t * 12.0f - 6.0f);
        float by = y - std::sin(t * 3.14159265f) * 3.0f;
        float rad = 1.7f + 1.0f * std::sin(t * 3.14159265f);
        px::capsule(buf, RENDER_W, RENDER_H, prev_x, prev_y, bx, by, rad,
                    px::shade(s.color, 0.85f + 0.25f * t), 0.95f);
        if (i % 2 == 0)
            px::circle(buf, RENDER_W, RENDER_H, bx, by - rad * 0.3f, rad * 0.45f,
                       px::shade(s.color, 1.35f), 0.6f);
        prev_x = bx;
        prev_y = by;
    }

    // Legs.
    for (int i = 0; i < 4; ++i) {
        float lx = cx + dir * (-4.0f + i * 2.4f);
        float ly = y + 1.2f;
        float kick = std::sin(time_ * 7.0f + s.phase + i * 1.1f) * 1.2f;
        px::capsule(buf, RENDER_W, RENDER_H, lx, ly, lx + kick, ly + 3.5f, 0.6f,
                    px::shade(s.color, 0.7f), 0.85f);
    }

    // Head, eye, antennae.
    float hx = cx + dir * 6.0f;
    float hy = y - 1.2f;
    px::circle(buf, RENDER_W, RENDER_H, hx, hy, 2.0f, s.color);
    px::circle(buf, RENDER_W, RENDER_H, hx + dir * 0.7f, hy - 0.7f, 0.9f,
               px::rgb(20, 15, 15));
    px::circle(buf, RENDER_W, RENDER_H, hx + dir * 0.5f, hy - 0.9f, 0.4f,
               px::rgb(255, 255, 255), 0.9f);
    float ant = std::sin(time_ * 2.5f + s.phase) * 1.5f;
    px::capsule(buf, RENDER_W, RENDER_H, hx, hy - 1.0f, hx + dir * 7.0f,
                hy - 5.5f + ant, 0.5f, px::shade(s.color, 0.8f), 0.8f);
    px::capsule(buf, RENDER_W, RENDER_H, hx, hy - 1.0f, hx + dir * 6.0f,
                hy - 7.0f - ant, 0.5f, px::shade(s.color, 0.8f), 0.8f);
}

void FishAquariumEffect::draw_octopus(const Octopus& o) {
    uint32_t* buf = cache_.data();
    float x = o.x;
    float y = o.base_y + std::sin(time_ * 0.7f + o.phase) * 4.0f;

    // Tentacles behind the mantle.
    for (int i = 0; i < 7; ++i) {
        float base_x = x + (i - 3) * 2.2f;
        float base_y = y + 2.0f;
        float phase = o.phase + i * 0.8f;
        float len = 16.0f + 4.0f * std::sin(i * 1.3f);
        float prev_x = base_x, prev_y = base_y;
        for (int s = 1; s <= 6; ++s) {
            float t = static_cast<float>(s) / 6.0f;
            float nx = base_x +
                       std::sin(time_ * 1.4f + phase + t * 3.0f) *
                           (3.0f + 4.0f * t) +
                       (i - 3) * t * 2.0f;
            float ny = base_y + t * len;
            float rad = px::lerp(2.2f, 0.8f, t);
            px::capsule(buf, RENDER_W, RENDER_H, prev_x, prev_y, nx, ny, rad,
                        px::mix(o.color, px::rgb(70, 30, 80), t * 0.35f), 0.95f);
            if (s % 2 == 0)
                px::circle(buf, RENDER_W, RENDER_H, nx, ny + 0.5f, 0.6f,
                           px::shade(o.color, 1.5f), 0.7f);
            prev_x = nx;
            prev_y = ny;
        }
    }

    // Mantle.
    px::ellipse(buf, RENDER_W, RENDER_H, x, y - 8.0f, 10.0f, 11.0f, o.color);
    px::ellipse(buf, RENDER_W, RENDER_H, x - 3.0f, y - 12.0f, 4.0f, 5.0f,
                px::shade(o.color, 1.35f), 0.45f);
    px::ellipse(buf, RENDER_W, RENDER_H, x + 2.0f, y - 2.0f, 7.0f, 4.0f,
                px::shade(o.color, 0.72f), 0.55f);
    for (int i = 0; i < 4; ++i) {
        float sx = x - 5.0f + i * 3.4f;
        float sy = y - 13.0f + (i % 2) * 3.0f;
        px::circle(buf, RENDER_W, RENDER_H, sx, sy, 1.1f,
                   px::shade(o.color, 1.45f), 0.55f);
    }

    // Eyes.
    for (int side = -1; side <= 1; side += 2) {
        float ex = x + side * 3.6f;
        float ey = y - 7.0f;
        px::circle(buf, RENDER_W, RENDER_H, ex, ey, 2.2f, px::rgb(250, 248, 235));
        px::circle(buf, RENDER_W, RENDER_H, ex + side * 0.4f, ey, 1.1f,
                   px::rgb(20, 15, 25));
        px::circle(buf, RENDER_W, RENDER_H, ex - 0.5f, ey - 0.6f, 0.45f,
                   px::rgb(255, 255, 255), 0.9f);
    }
}

void FishAquariumEffect::draw_jellyfish(const Jellyfish& j) {
    uint32_t* buf = cache_.data();
    float x = j.x + std::sin(time_ * j.drift + j.phase) * 10.0f;
    float y = j.base_y;
    float pulse = 0.85f + 0.15f * std::sin(time_ * 2.0f + j.phase);
    float rx = 9.0f * pulse;
    float ry = 7.0f * pulse;

    // Trailing tentacles.
    for (int i = 0; i < 5; ++i) {
        float off = (i - 2) * 2.2f;
        float len = 18.0f + 6.0f * std::sin(i * 1.4f);
        float prev_x = x + off;
        float prev_y = y + 2.0f;
        for (int s = 1; s <= 4; ++s) {
            float t = static_cast<float>(s) / 4.0f;
            float nx = x + off +
                       std::sin(time_ * 1.8f + j.phase + i * 0.7f + t * 2.5f) *
                           (2.0f + 3.0f * t);
            float ny = y + 2.0f + t * len;
            px::capsule(buf, RENDER_W, RENDER_H, prev_x, prev_y, nx, ny, 0.7f,
                        j.color, 0.45f);
            prev_x = nx;
            prev_y = ny;
        }
    }

    // Bell.
    int x0 = static_cast<int>(std::floor(x - rx - 1.0f));
    int x1 = static_cast<int>(std::ceil(x + rx + 1.0f));
    int y0 = static_cast<int>(std::floor(y - ry - 1.0f));
    int y1 = static_cast<int>(std::ceil(y + 2.0f));
    for (int py = y0; py <= y1; ++py) {
        for (int px_ = x0; px_ <= x1; ++px_) {
            float dx = (px_ + 0.5f - x) / rx;
            float dy = (py + 0.5f - y) / ry;
            if (dy > 0.25f) continue;
            float d = dx * dx + dy * dy;
            if (d > 1.0f) continue;
            float shade = 0.78f + 0.30f * (1.0f - std::sqrt(d));
            if (dx < -0.2f && dy < -0.2f) shade += 0.15f;
            px::blend(buf, RENDER_W, RENDER_H, px_, py,
                      px::shade(j.color, shade), 0.55f);
        }
    }
    px::ellipse(buf, RENDER_W, RENDER_H, x, y - 1.0f, rx * 0.55f, ry * 0.45f,
                px::shade(j.color, 1.35f), 0.35f);
}

void FishAquariumEffect::draw_crab(const Crab& c) {
    uint32_t* buf = cache_.data();
    float x = c.x;
    float y = floor_y_at(static_cast<int>(x)) - 3.0f +
              std::sin(time_ * 3.0f + c.phase) * 0.5f;
    float dir = c.speed > 0.0f ? 1.0f : -1.0f;

    // Legs.
    for (int side = -1; side <= 1; side += 2) {
        for (int i = 0; i < 3; ++i) {
            float sx = x + side * 3.0f;
            float sy = y + 1.0f;
            float ex = x + side * (7.0f + i * 1.5f);
            float ey = y + 4.0f +
                       std::sin(time_ * 8.0f + c.phase + i * 1.2f + side) * 1.5f;
            px::capsule(buf, RENDER_W, RENDER_H, sx, sy, ex, ey, 0.8f,
                        px::shade(c.color, 0.72f), 0.9f);
        }
    }

    // Claws.
    for (int side = -1; side <= 1; side += 2) {
        float bob = std::sin(time_ * 2.5f + c.phase + side) * 1.0f;
        float ax = x + side * 5.0f;
        float ay = y - 1.0f;
        float cx_ = x + side * 9.0f;
        float cy_ = y - 5.0f + bob;
        px::capsule(buf, RENDER_W, RENDER_H, ax, ay, cx_, cy_, 1.2f,
                    px::shade(c.color, 0.9f));
        px::ellipse(buf, RENDER_W, RENDER_H, cx_ + side * 1.5f, cy_ - 1.0f, 3.0f,
                    2.2f, px::shade(c.color, 1.12f));
        px::line(buf, RENDER_W, RENDER_H, cx_ + side * 1.0f, cy_ - 1.0f,
                 cx_ + side * 4.0f, cy_ - 1.5f, px::shade(c.color, 0.55f), 0.8f);
    }

    // Shell body.
    px::ellipse(buf, RENDER_W, RENDER_H, x, y, 6.5f, 4.2f, c.color);
    px::ellipse(buf, RENDER_W, RENDER_H, x - 1.5f, y - 1.5f, 3.5f, 2.0f,
                px::shade(c.color, 1.3f), 0.55f);
    px::ellipse(buf, RENDER_W, RENDER_H, x + 1.0f, y + 2.0f, 4.5f, 1.6f,
                px::shade(c.color, 0.7f), 0.5f);

    // Eye stalks.
    for (int side = -1; side <= 1; side += 2) {
        float ex = x + side * 2.5f;
        float ey = y - 6.0f;
        px::capsule(buf, RENDER_W, RENDER_H, x + side * 2.0f, y - 3.0f, ex, ey,
                    0.7f, px::shade(c.color, 0.8f));
        px::circle(buf, RENDER_W, RENDER_H, ex, ey, 1.3f, px::rgb(250, 248, 235));
        px::circle(buf, RENDER_W, RENDER_H, ex + dir * 0.3f, ey, 0.65f,
                   px::rgb(20, 15, 15));
    }
}

void FishAquariumEffect::draw_seahorse(const Seahorse& s) {
    uint32_t* buf = cache_.data();
    float x = s.x + std::sin(time_ * 0.5f + s.phase) * 2.0f;
    float y = s.base_y + std::sin(time_ * 0.8f + s.phase) * 3.0f;
    uint32_t c = s.color;

    // Curved body from neck to belly to curled tail.
    const float pts[5][2] = {
        {0.0f, -14.0f}, {2.0f, -8.0f}, {-1.0f, -1.0f}, {1.0f, 6.0f}, {0.0f, 11.0f}};
    float prev_x = x + pts[0][0], prev_y = y + pts[0][1];
    for (int i = 1; i < 5; ++i) {
        float nx = x + pts[i][0];
        float ny = y + pts[i][1];
        float rad = px::lerp(3.2f, 1.4f, static_cast<float>(i) / 4.0f);
        px::capsule(buf, RENDER_W, RENDER_H, prev_x, prev_y, nx, ny, rad, c);
        px::capsule(buf, RENDER_W, RENDER_H, prev_x - 0.8f, prev_y, nx - 0.8f,
                    ny, rad * 0.4f, px::shade(c, 1.35f), 0.55f);
        prev_x = nx;
        prev_y = ny;
    }
    // Curled tail.
    const float tail[5][2] = {{4.0f, 10.0f}, {2.0f, 14.0f}, {-2.0f, 13.0f},
                              {-3.0f, 10.0f}, {-1.0f, 8.0f}};
    prev_x = x;
    prev_y = y + 11.0f;
    for (int i = 0; i < 5; ++i) {
        float nx = x + tail[i][0];
        float ny = y + tail[i][1];
        px::capsule(buf, RENDER_W, RENDER_H, prev_x, prev_y, nx, ny, 1.0f,
                    px::shade(c, 0.9f));
        prev_x = nx;
        prev_y = ny;
    }

    // Belly ridges.
    for (int i = 0; i < 3; ++i)
        px::line(buf, RENDER_W, RENDER_H, x - 2.0f, y - 3.0f + i * 2.5f,
                 x + 2.0f, y - 3.5f + i * 2.5f, px::shade(c, 0.7f), 0.6f);

    // Dorsal fin.
    float flap = 0.6f + 0.4f * std::sin(time_ * 6.0f + s.phase);
    px::ellipse(buf, RENDER_W, RENDER_H, x + 3.5f, y - 4.0f, 2.5f, 4.0f * flap,
                px::shade(c, 1.25f), 0.55f);

    // Head, snout, coronet, eye.
    px::ellipse(buf, RENDER_W, RENDER_H, x, y - 15.0f, 3.5f, 3.0f, c);
    px::capsule(buf, RENDER_W, RENDER_H, x - 2.0f, y - 15.0f, x - 7.0f,
                y - 14.0f, 1.2f, c);
    px::capsule(buf, RENDER_W, RENDER_H, x, y - 18.0f, x + 1.0f, y - 21.0f,
                1.0f, px::shade(c, 1.1f));
    px::circle(buf, RENDER_W, RENDER_H, x - 0.5f, y - 16.0f, 1.0f,
               px::rgb(250, 248, 235));
    px::circle(buf, RENDER_W, RENDER_H, x - 0.8f, y - 16.0f, 0.5f,
               px::rgb(20, 15, 15));
}

void FishAquariumEffect::draw_bubble(const Bubble& b) {
    uint32_t* buf = cache_.data();
    float r = static_cast<float>(b.radius);
    px::circle(buf, RENDER_W, RENDER_H, b.x, b.y, r + 0.5f,
               px::rgb(180, 230, 255), 0.30f);
    px::circle(buf, RENDER_W, RENDER_H, b.x, b.y, r, px::rgb(220, 245, 255),
               0.18f);
    px::circle(buf, RENDER_W, RENDER_H, b.x - r * 0.35f, b.y - r * 0.35f,
               std::max(0.5f, r * 0.32f), px::rgb(255, 255, 255), 0.85f);
}

void FishAquariumEffect::draw_foreground_grass() {
    uint32_t* buf = cache_.data();
    // A few clumps of dark sea grass framing the bottom edge, leaving gaps so
    // the sand, shells and starfish stay visible.
    for (int c = 0; c < 14; ++c) {
        float cx = (c + 0.5f) * static_cast<float>(RENDER_W) / 14.0f +
                   (px::hash2(c, 3) - 0.5f) * 18.0f;
        int blades = 2 + static_cast<int>(px::hash2(c, 5) * 3.0f);
        for (int i = 0; i < blades; ++i) {
            float x = cx + (i - (blades - 1) * 0.5f) * 2.4f;
            float h = 6.0f + 13.0f * px::hash2(c * 7 + i, 7);
            float phase = px::hash2(c * 5 + i, 11) * TAU;
            float sway = std::sin(time_ * 1.0f + phase) * 3.5f;
            uint32_t col = px::mix(px::rgb(24, 74, 58), px::rgb(46, 112, 72),
                                   px::hash2(c * 3 + i, 13));
            px::capsule(buf, RENDER_W, RENDER_H, x,
                        static_cast<float>(RENDER_H + 2), x + sway,
                        static_cast<float>(RENDER_H) - h, 1.1f, col, 0.88f);
        }
    }
}

void FishAquariumEffect::render(uint32_t* buffer, int width, int height) {
    if (!initialized_)
        init_scene();

    // Nearest-neighbour upscale to the real output size, via a LUT so we
    // divide once per column instead of once per pixel per frame. The scene
    // itself is built in update() — once per frame, not once per monitor.
    if (lut_w_ != width) {
        x_lut_.resize(width);
        for (int x = 0; x < width; ++x)
            x_lut_[x] = x * RENDER_W / width;
        lut_w_ = width;
    }

    for (int y = 0; y < height; ++y) {
        int sy = y * RENDER_H / height;
        const uint32_t* src = &cache_[static_cast<size_t>(sy) * RENDER_W];
        uint32_t* dst = &buffer[static_cast<size_t>(y) * width];
        for (int x = 0; x < width; ++x)
            dst[x] = src[x_lut_[x]];
    }
}
