#include "effects/fish/aquarium.hpp"
#include "effects/fish/util.hpp"
#include "util/rng.hpp"
#include "cfg/constants.hpp"
#include "effects/pixel_art.hpp"

#include <algorithm>
#include <cmath>

namespace fish {

void AquariumEffect::draw_food() {
    uint32_t* buf = cache_.data();
    for (const auto& fd : food_) {
        float a = (fd.life < 2.0f) ? fd.life / 2.0f : 1.0f;
        float bob = std::sin(time_ * 1.8f + fd.phase) * 0.35f;
        float x = fd.x;
        float y = fd.y + bob;
        if (fd.kind == FoodKind::Flake) {
            px::circle(buf, RENDER_W, RENDER_H, x, y, fd.size + 0.45f,
                       px::shade(fd.color, 0.5f), a * 0.75f);
            px::circle(buf, RENDER_W, RENDER_H, x, y, fd.size, fd.color, a);
            px::circle(buf, RENDER_W, RENDER_H, x - fd.size * 0.3f,
                       y - fd.size * 0.3f, fd.size * 0.42f,
                       px::rgb(255, 242, 208), a * 0.8f);
            continue;
        }
        if (fd.kind == FoodKind::GrowthPellet) {
            px::circle(buf, RENDER_W, RENDER_H, x, y, fd.size + 0.5f,
                       px::rgb(44, 74, 28), a * 0.8f);
            px::circle(buf, RENDER_W, RENDER_H, x, y, fd.size, fd.color, a);
            px::circle(buf, RENDER_W, RENDER_H, x - fd.size * 0.35f,
                       y - fd.size * 0.35f, fd.size * 0.35f,
                       px::rgb(220, 248, 180), a * 0.85f);
            continue;
        }
        if (fd.kind == FoodKind::Loveberry) {
            px::circle(buf, RENDER_W, RENDER_H, x, y, fd.size + 0.4f,
                       px::rgb(96, 22, 40), a * 0.85f);
            px::circle(buf, RENDER_W, RENDER_H, x, y, fd.size, fd.color, a);
            px::circle(buf, RENDER_W, RENDER_H, x - fd.size * 0.3f,
                       y - fd.size * 0.3f, fd.size * 0.32f,
                       px::rgb(255, 196, 210), a * 0.85f);
            px::triangle(buf, RENDER_W, RENDER_H, x, y - fd.size - 0.2f,
                         x - fd.size * 0.55f, y - fd.size - 1.5f,
                         x + fd.size * 0.55f, y - fd.size - 1.3f,
                         px::rgb(96, 176, 84), a);
            continue;
        }
        // EvoSnack: softly glowing orb.
        float pulse = 0.75f + 0.25f * std::sin(time_ * 4.0f + fd.phase);
        px::circle(buf, RENDER_W, RENDER_H, x, y, fd.size + 2.4f,
                   px::rgb(150, 110, 240), a * 0.18f * pulse);
        px::circle(buf, RENDER_W, RENDER_H, x, y, fd.size + 0.4f,
                   px::rgb(48, 30, 92), a * 0.85f);
        px::circle(buf, RENDER_W, RENDER_H, x, y, fd.size, fd.color, a);
        px::line(buf, RENDER_W, RENDER_H, x - fd.size * 1.2f, y,
                 x + fd.size * 1.2f, y, px::rgb(246, 236, 255), a * 0.8f);
        px::line(buf, RENDER_W, RENDER_H, x, y - fd.size * 1.2f, x,
                 y + fd.size * 1.2f, px::rgb(246, 236, 255), a * 0.8f);
    }
}

void AquariumEffect::draw_eggs() {
    uint32_t* buf = cache_.data();
    for (const auto& e : eggs_) {
        float wobble = std::sin(time_ * 5.0f + e.phase) * 1.1f;
        float x = e.x + wobble;
        float y = e.y;
        float rx = 4.2f;
        float ry = 5.6f;
        px::ellipse(buf, RENDER_W, RENDER_H, x, y, rx + 0.6f, ry + 0.6f,
                    px::rgb(70, 58, 48), 0.75f);
        px::ellipse(buf, RENDER_W, RENDER_H, x, y, rx, ry,
                    px::rgb(242, 236, 214));
        px::ellipse(buf, RENDER_W, RENDER_H, x - 1.2f, y - 1.8f, 1.4f, 1.8f,
                    px::rgb(255, 253, 240), 0.8f);
        px::circle(buf, RENDER_W, RENDER_H, x + 1.5f, y + 0.6f, 0.9f,
                   px::rgb(214, 196, 160), 0.8f);
        px::circle(buf, RENDER_W, RENDER_H, x - 1.4f, y + 2.2f, 0.7f,
                   px::rgb(214, 196, 160), 0.75f);
        if (e.hatch_timer < 5.0f) {
            px::line(buf, RENDER_W, RENDER_H, x - 2.2f, y - 1.0f, x - 0.2f,
                     y + 0.4f, px::rgb(120, 100, 78), 0.8f);
            px::line(buf, RENDER_W, RENDER_H, x - 0.2f, y + 0.4f, x + 1.6f,
                     y - 0.8f, px::rgb(120, 100, 78), 0.8f);
        }
    }
}


void AquariumEffect::draw_fish(const Fish& f) {
    uint32_t* buf = cache_.data();
    float cx = f.x;
    float cy = fish_y(f);
    bool right = f.speed > 0.0f;
    float dir = right ? 1.0f : -1.0f;
    float scale = fish_scale(f);
    float len = f.len * scale;
    float h = f.height * scale;
    float mood = fish_mood(f) / 100.0f;
    uint32_t mute = px::rgb(120, 130, 140);
    float desat = 0.26f * (1.0f - mood);
    uint32_t body = px::mix(f.body, mute, desat);
    uint32_t belly = px::mix(f.belly, mute, desat);
    uint32_t accent = px::mix(f.accent, mute, desat);
    uint32_t fin = px::mix(f.fin, mute, desat);
    bool glow = has_mutation(f, MUT_GLOW);
    bool fancy_fins = has_mutation(f, MUT_FINS);
    if (glow) {
        uint32_t light = px::rgb(255, 248, 208);
        body = px::mix(body, light, 0.2f);
        belly = px::mix(belly, light, 0.24f);
        accent = px::mix(accent, light, 0.22f);
        fin = px::mix(fin, light, 0.22f);
        float pulse = 0.75f + 0.25f * std::sin(time_ * 3.0f + f.bob_phase);
        px::ellipse(buf, RENDER_W, RENDER_H, cx, cy, len * 1.55f, h * 1.75f,
                    px::rgb(255, 240, 170), 0.13f * pulse);
    }
    float wag_speed = (f.play_timer > 0.0f) ? 14.0f : 7.0f;
    float wag = std::sin(time_ * wag_speed + f.tail_phase) * 0.35f;

    // Tail fin.
    float tail_base_x = cx - dir * len * 0.82f;
    float tail_reach = fancy_fins ? 1.95f : 1.55f;
    float tail_tip_x = cx - dir * len * tail_reach;
    float spread = h * (f.kind == FishKind::Guppy ? 1.45f : 0.95f);
    if (fancy_fins) spread *= 1.22f;
    float tail_tip_y = cy + wag * h * 0.5f;
    px::triangle(buf, RENDER_W, RENDER_H, tail_base_x, cy, tail_tip_x,
                 tail_tip_y - spread, tail_tip_x, tail_tip_y + spread, fin,
                 0.95f);
    px::triangle(buf, RENDER_W, RENDER_H, tail_base_x, cy,
                 tail_tip_x * 0.9f + tail_base_x * 0.1f,
                 tail_tip_y - spread * 0.55f,
                 tail_tip_x * 0.9f + tail_base_x * 0.1f,
                 tail_tip_y + spread * 0.55f,
                 px::mix(fin, px::rgb(255, 255, 255), 0.25f), 0.45f);

    // Dorsal fin (and ventral fin for the tall angelfish).
    float dorsal_h = (f.kind == FishKind::Angelfish) ? 1.9f : 1.35f;
    if (fancy_fins) dorsal_h *= 1.3f;
    px::triangle(buf, RENDER_W, RENDER_H, cx - dir * len * 0.15f,
                 cy - h * 0.75f, cx - dir * len * 0.45f, cy - h * dorsal_h,
                 cx + dir * len * 0.25f, cy - h * 0.75f, fin, 0.9f);
    if (fancy_fins) {
        px::triangle(buf, RENDER_W, RENDER_H, cx + dir * len * 0.05f,
                     cy - h * 0.7f, cx + dir * len * 0.25f,
                     cy - h * (dorsal_h + 0.35f), cx + dir * len * 0.45f,
                     cy - h * 0.7f, fin, 0.85f);
    }
    if (f.kind == FishKind::Angelfish) {
        px::triangle(buf, RENDER_W, RENDER_H, cx - dir * len * 0.15f,
                     cy + h * 0.75f, cx - dir * len * 0.45f, cy + h * 1.7f,
                     cx + dir * len * 0.25f, cy + h * 0.75f, fin, 0.9f);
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
                    if (dd < 0.085f) solid = accent;
                    else if (dd < 0.125f) solid = px::rgb(30, 25, 25);
                }
            } else if (f.kind == FishKind::Angelfish) {
                const float stripes[3] = {-0.45f, 0.0f, 0.45f};
                for (float s : stripes)
                    if (std::abs(u - s) < 0.10f) solid = accent;
            }
            solid_col[ci] = solid;
        }

        const uint32_t tang_dark = px::rgb(20, 40, 100);
        for (int py = by0; py <= by1; ++py) {
            float v = (py + 0.5f - cy) / h;
            float vt = std::clamp(v * 0.5f + 0.5f, 0.0f, 1.0f);
            float shade = 0.80f + 0.28f * (v * 0.5f + 0.5f);
            uint32_t row_base = px::mix(body, belly, vt * 0.55f);
            float dv = v + 0.45f;
            float spec_y = std::exp(-(dv * dv * 12.0f));
            uint32_t guppy_spot_row = px::mix(row_base, accent, 0.5f);
            bool puffer_edge = f.kind == FishKind::Puffer && std::abs(v) > 0.75f;
            uint32_t puffer_edge_base =
                puffer_edge ? px::mix(row_base, belly, 0.5f) : row_base;
            uint32_t puffer_edge_accent =
                puffer_edge ? px::mix(accent, belly, 0.5f) : accent;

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
                            pat = accent;
                        else if (px::hash2(px_, py) > 0.82f)
                            pat = guppy_spot_row;
                        break;
                    case FishKind::Puffer: {
                        bool spot = px::hash2(px_ / 2, py / 2) > 0.72f;
                        if (puffer_edge)
                            pat = spot ? puffer_edge_accent : puffer_edge_base;
                        else if (spot)
                            pat = accent;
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
             px::shade(body, 0.68f), 0.5f);

    // Pectoral fin.
    float fin_wag = std::sin(time_ * 6.0f + f.tail_phase) * 0.8f;
    px::triangle(buf, RENDER_W, RENDER_H, cx + dir * len * 0.15f,
                 cy + h * 0.15f, cx - dir * len * 0.15f,
                 cy + h * 0.55f + fin_wag, cx + dir * len * 0.35f,
                 cy + h * 0.35f, fin, 0.75f);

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

void AquariumEffect::draw_shrimp(const Shrimp& s) {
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

void AquariumEffect::draw_octopus(const Octopus& o) {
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

void AquariumEffect::draw_jellyfish(const Jellyfish& j) {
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

void AquariumEffect::draw_crab(const Crab& c) {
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

void AquariumEffect::draw_seahorse(const Seahorse& s) {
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

void AquariumEffect::draw_bubble(const Bubble& b) {
    uint32_t* buf = cache_.data();
    float r = static_cast<float>(b.radius);
    px::circle(buf, RENDER_W, RENDER_H, b.x, b.y, r + 0.5f,
               px::rgb(180, 230, 255), 0.30f);
    px::circle(buf, RENDER_W, RENDER_H, b.x, b.y, r, px::rgb(220, 245, 255),
               0.18f);
    px::circle(buf, RENDER_W, RENDER_H, b.x - r * 0.35f, b.y - r * 0.35f,
               std::max(0.5f, r * 0.32f), px::rgb(255, 255, 255), 0.85f);
}


void AquariumEffect::draw_coins() {
    uint32_t* buf = cache_.data();
    for (const auto& c : coins_) {
        float fade = (c.life < 3.0f) ? c.life / 3.0f : 1.0f;
        float bob = c.settled ? std::sin(time_ * 2.0f + c.phase) * 0.4f : 0.0f;
        float x = c.x;
        float y = c.y + bob;
        px::circle(buf, RENDER_W, RENDER_H, x, y, 3.0f, px::rgb(120, 84, 20),
                   fade * 0.9f);
        px::circle(buf, RENDER_W, RENDER_H, x, y, 2.3f, px::rgb(246, 204, 78),
                   fade);
        px::circle(buf, RENDER_W, RENDER_H, x - 0.7f, y - 0.7f, 0.8f,
                   px::rgb(255, 246, 190), fade);
        if (std::sin(time_ * 3.4f + c.phase) > 0.55f) {
            px::line(buf, RENDER_W, RENDER_H, x - 4.5f, y, x + 4.5f, y,
                     px::rgb(255, 250, 210), fade * 0.7f);
            px::line(buf, RENDER_W, RENDER_H, x, y - 4.5f, x, y + 4.5f,
                     px::rgb(255, 250, 210), fade * 0.7f);
        }
    }
}

void AquariumEffect::draw_emotes() {
    uint32_t* buf = cache_.data();
    for (const auto& e : emotes_) {
        float a = std::clamp(e.life / 0.4f, 0.0f, 1.0f);
        draw_icon(buf, e.x, e.y, 2.7f, e.icon, a);
    }
}


} // namespace fish
