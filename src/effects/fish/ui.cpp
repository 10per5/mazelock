#include "effects/fish/aquarium.hpp"
#include "effects/fish/util.hpp"
#include "util/rng.hpp"
#include "cfg/constants.hpp"
#include "effects/pixel_art.hpp"

#include <algorithm>
#include <cmath>

namespace fish {

bool AquariumEffect::handle_click_ui(float cx, float cy) {
    if (awake_timer_ <= 0.0f) return false;

    if (radial_open_ && selected_fish_ >= 0 &&
        selected_fish_ < static_cast<int>(fish_.size())) {
        const Fish& f = fish_[static_cast<size_t>(selected_fish_)];
        float sx[4], sy[4];
        radial_slots(f, sx, sy);
        auto actions = radial_actions(f);
        for (int i = 0; i < 4; ++i) {
            float dx = cx - sx[i];
            float dy = cy - sy[i];
            if (dx * dx + dy * dy > 8.5f * 8.5f) continue;
            switch (actions[i]) {
                case 0: feed_fish(static_cast<size_t>(selected_fish_)); break;
                case 1: pet_fish(static_cast<size_t>(selected_fish_)); break;
                case 2: play_fish(static_cast<size_t>(selected_fish_)); break;
                default: rest_fish(static_cast<size_t>(selected_fish_)); break;
            }
            radial_open_ = false;
            return true;
        }
    }

    if (tool_ == Tool::Feed) {
        int ty0 = TREAT_Y + DOCK_PAD;
        if (cy >= ty0 && cy <= ty0 + DOCK_CELL) {
            for (int i = 0; i < 4; ++i) {
                int x0 = DOCK_X + DOCK_PAD + i * (DOCK_CELL + DOCK_GAP);
                if (cx < x0 || cx > x0 + DOCK_CELL) continue;
                if (i == TREAT_FLAKE || coins_collected_ >= treat_cost(i))
                    selected_treat_ = i;
                return true;
            }
        }
    }

    int y0 = DOCK_Y + DOCK_PAD;
    if (cy >= y0 && cy <= y0 + DOCK_CELL) {
        for (int i = 0; i < 4; ++i) {
            int x0 = DOCK_X + DOCK_PAD + i * (DOCK_CELL + DOCK_GAP);
            if (cx >= x0 && cx <= x0 + DOCK_CELL) {
                tool_ = static_cast<Tool>(i);
                if (tool_ != Tool::Context) radial_open_ = false;
                return true;
            }
        }
    }
    return false;
}

std::array<int, 4> AquariumEffect::radial_actions(const Fish& f) const {
    // Action ids: 0 feed, 1 pet, 2 play, 3 rest. Ordered by urgency so the
    // most wanted interaction lands on the top slot.
    float scores[4] = {
        100.0f - f.hunger,
        100.0f - f.social,
        100.0f - f.fun,
        15.0f,
    };
    std::array<int, 4> order = {0, 1, 2, 3};
    for (int i = 0; i < 4; ++i) {
        for (int j = i + 1; j < 4; ++j) {
            if (scores[order[j]] > scores[order[i]])
                std::swap(order[i], order[j]);
        }
    }
    return order;
}

std::array<Icon, 4>
AquariumEffect::radial_icons(const Fish& f) const {
    auto actions = radial_actions(f);
    std::array<Icon, 4> icons{};
    for (int i = 0; i < 4; ++i) {
        switch (actions[i]) {
            case 0: icons[i] = Icon::Flake; break;
            case 1: icons[i] = Icon::Heart; break;
            case 2: icons[i] = Icon::Bubbles; break;
            default: icons[i] = Icon::Zzz; break;
        }
    }
    return icons;
}

void AquariumEffect::radial_slots(const Fish& f, float out_x[4],
                                      float out_y[4]) const {
    float fx = f.x;
    float fy = fish_y(f);
    float r = 20.0f * std::max(0.85f, fish_scale(f));
    const float ox[4] = {0.0f, r, 0.0f, -r};
    const float oy[4] = {-r, 0.0f, r, 0.0f};
    for (int i = 0; i < 4; ++i) {
        out_x[i] = std::clamp(fx + ox[i], 12.0f,
                              static_cast<float>(RENDER_W - 12));
        out_y[i] = std::clamp(fy + oy[i], 12.0f,
                              static_cast<float>(RENDER_H - 12));
    }
}


void AquariumEffect::draw_selection_marker(const Fish& f) {
    uint32_t* buf = cache_.data();
    float fy = fish_y(f);
    float scale = fish_scale(f);
    float rx = std::max(12.0f, f.len * 1.65f * scale + 4.0f);
    float ry = std::max(10.0f, f.height * 2.05f * scale + 3.0f);
    float ua = ui_alpha();
    for (int k = 0; k < 24; k += 2) {
        float ang = static_cast<float>(k) * (TAU / 24.0f) + time_ * 0.7f;
        px::circle(buf, RENDER_W, RENDER_H, f.x + std::cos(ang) * rx,
                   fy + std::sin(ang) * ry, 1.25f, px::rgb(255, 242, 156),
                   0.98f * ua);
    }
    // Small pointer above the fish.
    float tip_y = fy - ry - 5.0f - std::sin(time_ * 4.0f) * 1.0f;
    px::triangle(buf, RENDER_W, RENDER_H, f.x - 3.4f, tip_y - 3.6f,
                 f.x + 3.4f, tip_y - 3.6f, f.x, tip_y + 1.6f,
                 px::rgb(255, 242, 166), 0.98f * ua);
}

void AquariumEffect::draw_icon(uint32_t* buf, float cx, float cy,
                                   float r, Icon icon, float a) {
    switch (icon) {
        case Icon::Flake: {
            uint32_t c = px::rgb(244, 186, 96);
            px::circle(buf, RENDER_W, RENDER_H, cx, cy, r * 0.48f, c, a);
            px::circle(buf, RENDER_W, RENDER_H, cx - r * 0.62f, cy - r * 0.2f,
                       r * 0.26f, px::shade(c, 0.85f), a);
            px::circle(buf, RENDER_W, RENDER_H, cx + r * 0.55f, cy - r * 0.42f,
                       r * 0.24f, px::shade(c, 0.85f), a);
            px::circle(buf, RENDER_W, RENDER_H, cx + r * 0.2f, cy + r * 0.62f,
                       r * 0.22f, px::shade(c, 0.85f), a);
            break;
        }
        case Icon::Heart: {
            uint32_t c = px::rgb(238, 84, 112);
            px::circle(buf, RENDER_W, RENDER_H, cx - r * 0.34f, cy - r * 0.18f,
                       r * 0.44f, c, a);
            px::circle(buf, RENDER_W, RENDER_H, cx + r * 0.34f, cy - r * 0.18f,
                       r * 0.44f, c, a);
            px::triangle(buf, RENDER_W, RENDER_H, cx - r * 0.74f, cy,
                         cx + r * 0.74f, cy, cx, cy + r * 0.92f, c, a);
            px::circle(buf, RENDER_W, RENDER_H, cx - r * 0.36f, cy - r * 0.3f,
                       r * 0.14f, px::rgb(255, 210, 220), a * 0.8f);
            break;
        }
        case Icon::Bubbles: {
            uint32_t c = px::rgb(150, 224, 245);
            px::circle(buf, RENDER_W, RENDER_H, cx - r * 0.25f, cy + r * 0.2f,
                       r * 0.48f, c, a * 0.8f);
            px::circle(buf, RENDER_W, RENDER_H, cx + r * 0.45f, cy - r * 0.32f,
                       r * 0.32f, c, a * 0.8f);
            px::circle(buf, RENDER_W, RENDER_H, cx + r * 0.3f, cy + r * 0.52f,
                       r * 0.22f, c, a * 0.8f);
            px::circle(buf, RENDER_W, RENDER_H, cx - r * 0.42f, cy - r * 0.05f,
                       r * 0.15f, px::rgb(255, 255, 255), a);
            break;
        }
        case Icon::Sparkle: {
            uint32_t c = px::rgb(255, 236, 140);
            px::line(buf, RENDER_W, RENDER_H, cx, cy - r * 0.9f, cx,
                     cy + r * 0.9f, c, a);
            px::line(buf, RENDER_W, RENDER_H, cx - r * 0.9f, cy,
                     cx + r * 0.9f, cy, c, a);
            px::circle(buf, RENDER_W, RENDER_H, cx, cy, r * 0.32f,
                       px::rgb(255, 250, 220), a);
            break;
        }
        case Icon::Zzz: {
            uint32_t c = px::rgb(170, 220, 255);
            for (int i = 0; i < 3; ++i) {
                float t = static_cast<float>(i);
                float x = cx - r * 0.55f + t * r * 0.42f;
                float y = cy + r * 0.5f - t * r * 0.45f;
                float s = r * 0.34f;
                px::line(buf, RENDER_W, RENDER_H, x - s, y - s, x + s, y - s, c, a);
                px::line(buf, RENDER_W, RENDER_H, x + s, y - s, x - s, y + s, c, a);
                px::line(buf, RENDER_W, RENDER_H, x - s, y + s, x + s, y + s, c, a);
            }
            break;
        }
        case Icon::Alert: {
            uint32_t c = px::rgb(255, 232, 130);
            px::capsule(buf, RENDER_W, RENDER_H, cx, cy - r * 0.8f, cx,
                        cy + r * 0.1f, r * 0.2f, c, a);
            px::circle(buf, RENDER_W, RENDER_H, cx, cy + r * 0.62f, r * 0.22f,
                       c, a);
            break;
        }
        case Icon::Context: {
            uint32_t c = px::rgb(226, 242, 250);
            for (int i = 0; i < 8; ++i) {
                float ang = static_cast<float>(i) * (TAU / 8.0f);
                px::circle(buf, RENDER_W, RENDER_H, cx + std::cos(ang) * r * 0.8f,
                           cy + std::sin(ang) * r * 0.8f, r * 0.16f, c, a);
            }
            px::circle(buf, RENDER_W, RENDER_H, cx, cy, r * 0.26f, c, a);
            break;
        }
        case Icon::Move: {
            uint32_t c = px::rgb(190, 240, 255);
            px::line(buf, RENDER_W, RENDER_H, cx - r * 0.85f, cy, cx + r * 0.35f,
                     cy, c, a);
            px::triangle(buf, RENDER_W, RENDER_H, cx + r * 0.85f, cy,
                         cx + r * 0.3f, cy - r * 0.5f, cx + r * 0.3f,
                         cy + r * 0.5f, c, a);
            break;
        }
        case Icon::Pellet: {
            uint32_t c = px::rgb(132, 200, 88);
            px::circle(buf, RENDER_W, RENDER_H, cx, cy, r * 0.82f,
                       px::rgb(48, 78, 32), a * 0.85f);
            px::circle(buf, RENDER_W, RENDER_H, cx, cy, r * 0.62f, c, a);
            px::circle(buf, RENDER_W, RENDER_H, cx - r * 0.22f,
                       cy - r * 0.22f, r * 0.2f, px::rgb(224, 250, 190), a);
            break;
        }
        case Icon::Berry: {
            uint32_t c = px::rgb(236, 82, 112);
            px::circle(buf, RENDER_W, RENDER_H, cx, cy + r * 0.12f, r * 0.72f, c,
                       a);
            px::triangle(buf, RENDER_W, RENDER_H, cx, cy - r * 0.55f,
                         cx - r * 0.55f, cy - r * 0.95f, cx + r * 0.35f,
                         cy - r * 0.8f, px::rgb(104, 184, 92), a);
            px::circle(buf, RENDER_W, RENDER_H, cx - r * 0.25f,
                       cy - r * 0.1f, r * 0.18f, px::rgb(255, 206, 220), a);
            break;
        }
        case Icon::Evo: {
            px::circle(buf, RENDER_W, RENDER_H, cx, cy, r * 1.05f,
                       px::rgb(150, 110, 240), a * 0.25f);
            px::circle(buf, RENDER_W, RENDER_H, cx, cy, r * 0.72f,
                       px::rgb(178, 124, 246), a);
            px::line(buf, RENDER_W, RENDER_H, cx - r * 0.55f, cy,
                     cx + r * 0.55f, cy, px::rgb(250, 240, 255), a);
            px::line(buf, RENDER_W, RENDER_H, cx, cy - r * 0.55f, cx,
                     cy + r * 0.55f, px::rgb(250, 240, 255), a);
            break;
        }
    }
}


void AquariumEffect::draw_thought_bubble(const Fish& f) {
    uint32_t* buf = cache_.data();
    float scale = fish_scale(f);
    float fx = f.x;
    float top = fish_y(f) - f.height * 1.55f * scale - 8.0f +
                std::sin(time_ * 2.2f + f.bob_phase) * 1.2f;
    float bx = std::clamp(fx, 10.0f, static_cast<float>(RENDER_W - 10));
    float by = std::clamp(top, 10.0f, static_cast<float>(RENDER_H - 26));
    float fade = std::clamp(f.bubble_timer / 0.35f, 0.0f, 1.0f);
    float a = ui_alpha() * fade;

    px::circle(buf, RENDER_W, RENDER_H, fx, top + 10.0f, 1.5f,
               px::rgb(240, 248, 252), 0.8f * a);
    px::circle(buf, RENDER_W, RENDER_H, (fx + bx) * 0.5f, top + 6.5f, 2.0f,
               px::rgb(240, 248, 252), 0.8f * a);
    px::circle(buf, RENDER_W, RENDER_H, bx, by, 7.2f, px::rgb(14, 34, 52),
               0.8f * a);
    px::circle(buf, RENDER_W, RENDER_H, bx, by, 6.1f, px::rgb(236, 246, 250),
               0.92f * a);

    Icon icon = Icon::Flake;
    switch (f.bubble) {
        case BubbleKind::Hungry: icon = Icon::Flake; break;
        case BubbleKind::Lonely: icon = Icon::Heart; break;
        case BubbleKind::Bored: icon = Icon::Bubbles; break;
        case BubbleKind::Happy: icon = Icon::Sparkle; break;
        case BubbleKind::Sleepy: icon = Icon::Zzz; break;
        case BubbleKind::Alert: icon = Icon::Alert; break;
        default: break;
    }
    draw_icon(buf, bx, by, 3.8f, icon, a);
}

void AquariumEffect::draw_dock() {
    uint32_t* buf = cache_.data();
    float a = ui_alpha();
    if (a <= 0.0f) return;
    px::fill_rect(buf, RENDER_W, RENDER_H, DOCK_X, DOCK_Y, DOCK_X + DOCK_W - 1,
                  DOCK_Y + DOCK_H - 1, px::rgb(8, 26, 40), 0.62f * a);
    px::fill_rect(buf, RENDER_W, RENDER_H, DOCK_X, DOCK_Y, DOCK_X + DOCK_W - 1,
                  DOCK_Y, px::rgb(130, 170, 190), 0.55f * a);
    px::fill_rect(buf, RENDER_W, RENDER_H, DOCK_X, DOCK_Y + DOCK_H - 1,
                  DOCK_X + DOCK_W - 1, DOCK_Y + DOCK_H - 1,
                  px::rgb(130, 170, 190), 0.35f * a);
    for (int i = 0; i < 4; ++i) {
        int x0 = DOCK_X + DOCK_PAD + i * (DOCK_CELL + DOCK_GAP);
        int y0 = DOCK_Y + DOCK_PAD;
        bool active = (static_cast<int>(tool_) == i);
        if (active) {
            px::fill_rect(buf, RENDER_W, RENDER_H, x0, y0, x0 + DOCK_CELL - 1,
                          y0 + DOCK_CELL - 1, px::rgb(120, 190, 210),
                          0.38f * a);
            px::fill_rect(buf, RENDER_W, RENDER_H, x0, y0, x0 + DOCK_CELL - 1,
                          y0, px::rgb(255, 242, 160), 0.85f * a);
        }
        float cx = static_cast<float>(x0) + DOCK_CELL * 0.5f;
        float cy = static_cast<float>(y0) + DOCK_CELL * 0.5f;
        Icon icon = Icon::Context;
        switch (i) {
            case 0: icon = Icon::Context; break;
            case 1: icon = Icon::Heart; break;
            case 2: icon = Icon::Move; break;
            default: icon = Icon::Flake; break;
        }
        draw_icon(buf, cx, cy, 4.4f, icon, a * (active ? 1.0f : 0.72f));
    }
}

void AquariumEffect::draw_treat_strip() {
    if (tool_ != Tool::Feed) return;
    uint32_t* buf = cache_.data();
    float a = ui_alpha();
    if (a <= 0.0f) return;
    px::fill_rect(buf, RENDER_W, RENDER_H, DOCK_X, TREAT_Y, DOCK_X + DOCK_W - 1,
                  TREAT_Y + DOCK_H - 1, px::rgb(8, 26, 40), 0.62f * a);
    px::fill_rect(buf, RENDER_W, RENDER_H, DOCK_X, TREAT_Y,
                  DOCK_X + DOCK_W - 1, TREAT_Y, px::rgb(130, 170, 190),
                  0.55f * a);
    for (int i = 0; i < 4; ++i) {
        int x0 = DOCK_X + DOCK_PAD + i * (DOCK_CELL + DOCK_GAP);
        int y0 = TREAT_Y + DOCK_PAD;
        bool active = (selected_treat_ == i);
        int cost = treat_cost(i);
        bool affordable = (cost == 0 || coins_collected_ >= cost);
        if (active) {
            px::fill_rect(buf, RENDER_W, RENDER_H, x0, y0, x0 + DOCK_CELL - 1,
                          y0 + DOCK_CELL - 1, px::rgb(120, 190, 210),
                          0.38f * a);
            px::fill_rect(buf, RENDER_W, RENDER_H, x0, y0, x0 + DOCK_CELL - 1,
                          y0, px::rgb(255, 242, 160), 0.85f * a);
        }
        float cx = static_cast<float>(x0) + DOCK_CELL * 0.5f;
        float cy = static_cast<float>(y0) + DOCK_CELL * 0.5f - 1.2f;
        Icon icon = Icon::Flake;
        switch (i) {
            case TREAT_GROWTH: icon = Icon::Pellet; break;
            case TREAT_LOVE: icon = Icon::Berry; break;
            case TREAT_EVO: icon = Icon::Evo; break;
            default: icon = Icon::Flake; break;
        }
        float ia = a * (affordable ? (active ? 1.0f : 0.78f) : 0.35f);
        draw_icon(buf, cx, cy, 4.2f, icon, ia);
        for (int p = 0; p < cost; ++p) {
            px::circle(buf, RENDER_W, RENDER_H,
                       static_cast<float>(x0 + 3 + p * 3),
                       static_cast<float>(y0 + DOCK_CELL - 2), 0.9f,
                       px::rgb(246, 204, 78), ia);
        }
    }
}

void AquariumEffect::draw_radial() {
    if (!radial_open_ || selected_fish_ < 0 ||
        selected_fish_ >= static_cast<int>(fish_.size()))
        return;
    uint32_t* buf = cache_.data();
    float a = ui_alpha();
    if (a <= 0.0f) return;
    const Fish& f = fish_[static_cast<size_t>(selected_fish_)];
    float sx[4], sy[4];
    radial_slots(f, sx, sy);
    auto icons = radial_icons(f);
    for (int i = 0; i < 4; ++i) {
        px::circle(buf, RENDER_W, RENDER_H, sx[i], sy[i], 8.4f,
                   px::rgb(8, 26, 40), 0.66f * a);
        for (int k = 0; k < 12; ++k) {
            float ang = static_cast<float>(k) * (TAU / 12.0f) + time_ * 0.4f;
            px::circle(buf, RENDER_W, RENDER_H,
                       sx[i] + std::cos(ang) * 8.0f,
                       sy[i] + std::sin(ang) * 8.0f, 0.55f,
                       px::rgb(170, 212, 228), 0.55f * a);
        }
        draw_icon(buf, sx[i], sy[i], 4.4f, icons[i], a);
    }
}

void AquariumEffect::draw_coin_counter() {
    if (coin_counter_timer_ <= 0.0f || coins_collected_ <= 0) return;
    uint32_t* buf = cache_.data();
    float a = ui_alpha() *
              std::clamp(coin_counter_timer_ / 0.6f, 0.0f, 1.0f);
    if (a <= 0.0f) return;
    const int x0 = 4;
    const int y0 = RENDER_H - 20;
    px::fill_rect(buf, RENDER_W, RENDER_H, x0, y0, x0 + 46, y0 + 16,
                  px::rgb(8, 26, 40), 0.6f * a);
    draw_icon(buf, static_cast<float>(x0 + 8), static_cast<float>(y0 + 8),
              4.4f, Icon::Sparkle, a);
    px::circle(buf, RENDER_W, RENDER_H, x0 + 8, y0 + 8, 3.0f,
               px::rgb(246, 204, 78), a);
    int pips = std::min(coins_collected_, 12);
    for (int i = 0; i < pips; ++i) {
        int col = i % 6;
        int row = i / 6;
        px::circle(buf, RENDER_W, RENDER_H, static_cast<float>(x0 + 18 + col * 4),
                   static_cast<float>(y0 + 5 + row * 5), 1.1f,
                   px::rgb(246, 204, 78), a);
    }
}


} // namespace fish
