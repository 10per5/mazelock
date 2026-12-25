#include "effects/fish/aquarium.hpp"
#include "effects/fish/util.hpp"
#include "util/rng.hpp"
#include "cfg/constants.hpp"
#include "effects/pixel_art.hpp"

#include <algorithm>
#include <cmath>

namespace fish {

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


void AquariumEffect::init_scene() {
    cache_.assign(static_cast<size_t>(RENDER_W) * RENDER_H, 0xFF04223A);
    build_background();

    bonds_ = {};
    eggs_.clear();
    emotes_.clear();
    coins_.clear();
    selected_treat_ = TREAT_FLAKE;
    tool_ = Tool::Context;

    fish_.resize(8);
    for (auto& f : fish_)
        respawn_fish(f, /*at_edge=*/false);

    shrimp_.clear();
    for (int i = 0; i < 3; ++i) {
        Shrimp s;
        s.x = util::rand_float(20.0f, RENDER_W - 20.0f);
        s.speed = util::rand_float(5.0f, 12.0f) * (util::rand_int(0, 1) ? 1.0f : -1.0f);
        s.phase = util::rand_float(0.0f, TAU);
        s.color = (i == 0) ? px::rgb(245, 135, 120)
                           : (i == 1 ? px::rgb(255, 170, 110)
                                     : px::rgb(235, 105, 145));
        shrimp_.push_back(s);
    }

    octopus_.clear();
    octopus_.push_back({205.0f, 168.0f, util::rand_float(0.0f, TAU), 5.0f,
                        px::rgb(180, 82, 165)});

    jellyfish_.clear();
    for (int i = 0; i < 2; ++i) {
        Jellyfish j;
        j.x = util::rand_float(40.0f, RENDER_W - 40.0f);
        j.base_y = util::rand_float(40.0f, 150.0f);
        j.phase = util::rand_float(0.0f, TAU);
        j.speed = util::rand_float(4.0f, 8.0f);
        j.drift = util::rand_float(0.5f, 1.1f);
        j.color = (i == 0) ? px::rgb(235, 150, 220) : px::rgb(140, 200, 245);
        jellyfish_.push_back(j);
    }

    crabs_.clear();
    crabs_.push_back({110.0f, 0.0f, 9.0f, util::rand_float(0.0f, TAU),
                      px::rgb(235, 92, 62)});

    seahorses_.clear();
    seahorses_.push_back({300.0f, 140.0f, util::rand_float(0.0f, TAU),
                          px::rgb(245, 185, 70)});

    kelp_.clear();
    kelp_.push_back({24, 82, util::rand_float(0.0f, TAU), util::rand_float(0.6f, 1.0f), 0,
                     px::rgb(64, 128, 62)});
    kelp_.push_back({88, 34, util::rand_float(0.0f, TAU), util::rand_float(0.7f, 1.1f), 1,
                     px::rgb(160, 62, 92)});
    kelp_.push_back({148, 66, util::rand_float(0.0f, TAU), util::rand_float(0.6f, 1.0f), 0,
                     px::rgb(74, 140, 68)});
    kelp_.push_back({238, 38, util::rand_float(0.0f, TAU), util::rand_float(0.7f, 1.1f), 1,
                     px::rgb(175, 72, 105)});
    kelp_.push_back({352, 88, util::rand_float(0.0f, TAU), util::rand_float(0.6f, 1.0f), 0,
                     px::rgb(60, 122, 60)});
    kelp_.push_back({372, 30, util::rand_float(0.0f, TAU), util::rand_float(0.7f, 1.1f), 1,
                     px::rgb(150, 58, 88)});

    seagrass_.clear();
    const int grass_x[] = {44, 132, 182, 262, 312, 366};
    for (int gx : grass_x) {
        SeaGrass g;
        g.base_x = gx;
        g.height = util::rand_int(14, 30);
        g.phase = util::rand_float(0.0f, TAU);
        g.blades = util::rand_int(4, 7);
        g.color = (util::rand_int(0, 1) == 0) ? px::rgb(62, 150, 72)
                                        : px::rgb(80, 168, 84);
        seagrass_.push_back(g);
    }

    anemones_.clear();
    anemones_.push_back({142, floor_y_at(142) - 2, util::rand_float(0.0f, TAU), 12,
                         px::rgb(225, 110, 160), px::rgb(255, 190, 220)});
    anemones_.push_back({256, floor_y_at(256) - 2, util::rand_float(0.0f, TAU), 12,
                         px::rgb(120, 190, 150), px::rgb(210, 245, 190)});

    bubbles_.resize(14);
    for (auto& b : bubbles_)
        respawn_bubble(b);

    initialized_ = true;
}

void AquariumEffect::build_background() {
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
        int x = util::rand_int(4, RENDER_W - 4);
        int y = floor_y_at(x) + util::rand_int(2, 20);
        int r = util::rand_int(1, 3);
        int shade = util::rand_int(90, 150);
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

void AquariumEffect::respawn_fish(Fish& f, bool at_edge) {
    int kind_roll = util::rand_int(0, 9);
    if (kind_roll < 2) f.kind = FishKind::Clown;
    else if (kind_roll < 4) f.kind = FishKind::Tang;
    else if (kind_roll < 6) f.kind = FishKind::Angelfish;
    else if (kind_roll < 8) f.kind = FishKind::Guppy;
    else f.kind = FishKind::Puffer;

    float speed_lo = 14.0f, speed_hi = 34.0f;
    float y_lo = 40.0f, y_hi = 150.0f;
    switch (f.kind) {
        case FishKind::Clown:
            f.len = util::rand_float(10.0f, 13.0f);
            f.height = util::rand_float(6.0f, 8.0f);
            f.body = px::rgb(255, 120, 30);
            f.belly = px::rgb(255, 175, 85);
            f.accent = px::rgb(255, 245, 230);
            f.fin = px::rgb(240, 90, 20);
            break;
        case FishKind::Tang:
            f.len = util::rand_float(11.0f, 14.0f);
            f.height = util::rand_float(7.0f, 9.0f);
            f.body = px::rgb(40, 110, 220);
            f.belly = px::rgb(90, 160, 245);
            f.accent = px::rgb(255, 215, 60);
            f.fin = px::rgb(255, 215, 60);
            break;
        case FishKind::Angelfish:
            f.len = util::rand_float(9.0f, 11.0f);
            f.height = util::rand_float(10.0f, 12.0f);
            f.body = px::rgb(245, 225, 140);
            f.belly = px::rgb(255, 245, 200);
            f.accent = px::rgb(45, 45, 55);
            f.fin = px::rgb(230, 190, 90);
            speed_lo = 12.0f;
            speed_hi = 24.0f;
            break;
        case FishKind::Guppy: {
            f.len = util::rand_float(6.0f, 8.0f);
            f.height = util::rand_float(4.0f, 5.0f);
            const uint32_t bodies[] = {px::rgb(70, 190, 190), px::rgb(150, 100, 220),
                                       px::rgb(240, 150, 60), px::rgb(90, 200, 120)};
            const uint32_t tails[] = {px::rgb(255, 120, 190), px::rgb(255, 220, 90),
                                      px::rgb(120, 220, 255), px::rgb(255, 150, 90)};
            int pick = util::rand_int(0, 3);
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
            f.len = util::rand_float(8.0f, 10.0f);
            f.height = util::rand_float(8.0f, 10.0f);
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

    bool goes_right = util::rand_int(0, 1) == 0;
    float speed = util::rand_float(speed_lo, speed_hi);
    f.speed = goes_right ? speed : -speed;
    f.x = at_edge ? (goes_right ? -f.len * 2.0f : RENDER_W + f.len * 2.0f)
                  : util::rand_float(0.0f, static_cast<float>(RENDER_W));
    f.base_y = util::rand_float(y_lo, y_hi);
    f.bob_phase = util::rand_float(0.0f, TAU);
    f.bob_freq = util::rand_float(1.2f, 2.2f);
    f.bob_amp = util::rand_float(3.0f, 7.0f);
    f.tail_phase = util::rand_float(0.0f, TAU);

    switch (f.kind) {
        case FishKind::Clown: f.trait = Trait::Playful; break;
        case FishKind::Tang: f.trait = Trait::Active; break;
        case FishKind::Angelfish: f.trait = Trait::Shy; break;
        case FishKind::Guppy: f.trait = Trait::Greedy; break;
        default: f.trait = Trait::Lazy; break;
    }
    f.growth = (util::rand_int(0, 2) == 0) ? 0 : 1;
    f.growth_progress = 0.0f;
    f.hunger = util::rand_float(58.0f, 90.0f);
    f.social = util::rand_float(55.0f, 85.0f);
    f.fun = util::rand_float(55.0f, 85.0f);
    f.tameness = util::rand_float(0.2f, 0.4f);
    f.coin_timer = util::rand_float(8.0f, 20.0f);
    f.call_cooldown = util::rand_float(4.0f, 12.0f);
    f.hop_timer = 0.0f;
    f.rest_timer = 0.0f;
    f.play_timer = 0.0f;
    f.has_target = false;
    f.turn_timer = 0.0f;
    f.bubble = BubbleKind::None;
    f.bubble_timer = 0.0f;
    f.mutations = 0;
    f.breed_cooldown = util::rand_float(10.0f, 30.0f);
    reset_bonds(fish_index(f));
}

void AquariumEffect::respawn_bubble(Bubble& b) {
    b.x = util::rand_float(10.0f, RENDER_W - 10.0f);
    b.y = util::rand_float(RENDER_H - 15.0f, RENDER_H + 20.0f);
    b.speed = util::rand_float(10.0f, 24.0f);
    b.phase = util::rand_float(0.0f, TAU);
    b.radius = util::rand_int(1, 3);
}


void AquariumEffect::draw_water_rays() {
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

void AquariumEffect::draw_kelp(const Kelp& k) {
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

void AquariumEffect::draw_seagrass(const SeaGrass& g) {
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

void AquariumEffect::draw_anemone(const Anemone& a) {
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


void AquariumEffect::draw_foreground_grass() {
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


} // namespace fish
