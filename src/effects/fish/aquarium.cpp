#include "effects/fish/aquarium.hpp"
#include "effects/fish/util.hpp"
#include "util/rng.hpp"
#include "cfg/constants.hpp"
#include "effects/color_wash.hpp"
#include "effects/pixel_art.hpp"
#include "ui/game_keys.hpp"

#include <algorithm>
#include <cmath>

namespace fish {

AquariumEffect::AquariumEffect() = default;

bool AquariumEffect::handles_key(KeySymbol ks) const {
    return gamekeys::is_movement_key(ks) || ks == KEY_TAB ||
           (ks >= KEY_1 && ks <= KEY_4);
}

void AquariumEffect::on_key(KeySymbol ks, bool press) {
    if (press) wake_up();
    if (ks >= KEY_1 && ks <= KEY_4) {
        if (press) {
            tool_ = static_cast<Tool>(ks - KEY_1);
            if (tool_ != Tool::Context) radial_open_ = false;
        }
        return;
    }
    if (gamekeys::is_up(ks)) key_up_ = press;
    else if (gamekeys::is_down(ks)) key_down_ = press;
    else if (gamekeys::is_left(ks)) key_left_ = press;
    else if (gamekeys::is_right(ks)) key_right_ = press;
    else if (ks == KEY_TAB && press) select_next();
}

void AquariumEffect::wake_up() {
    awake_timer_ = AWAKE_DURATION;
}

float AquariumEffect::ui_alpha() const {
    return std::clamp(awake_timer_ / 1.5f, 0.0f, 1.0f);
}

void AquariumEffect::on_pointer(float nx, float ny, int button,
                                    bool press) {
    if (!press) return;
    bool ui_visible = awake_timer_ > 0.0f;
    wake_up();
    float cx = std::clamp(nx, 0.0f, 1.0f) * static_cast<float>(RENDER_W);
    float cy = std::clamp(ny, 0.0f, 1.0f) * static_cast<float>(RENDER_H);
    if (button == 1) {
        feed_at(cx, cy);
        return;
    }
    if (button != 0) return;
    if (ui_visible && handle_click_ui(cx, cy)) return;

    for (size_t i = 0; i < coins_.size(); ++i) {
        float dx = coins_[i].x - cx;
        float dy = coins_[i].y - cy;
        if (dx * dx + dy * dy < 7.0f * 7.0f) {
            collect_coin(i);
            return;
        }
    }

    int hit = fish_at(cx, cy);
    switch (tool_) {
        case Tool::Context:
            if (hit >= 0) {
                selected_fish_ = hit;
                radial_open_ = true;
            } else if (radial_open_) {
                radial_open_ = false;
            } else {
                selected_fish_ = -1;
            }
            break;
        case Tool::Pet:
            if (hit >= 0) {
                selected_fish_ = hit;
                pet_fish(static_cast<size_t>(hit));
            } else {
                selected_fish_ = -1;
            }
            break;
        case Tool::Move:
            if (hit >= 0) {
                selected_fish_ = hit;
                radial_open_ = false;
            } else if (selected_fish_ >= 0 &&
                       selected_fish_ < static_cast<int>(fish_.size())) {
                Fish& f = fish_[static_cast<size_t>(selected_fish_)];
                f.target_x = std::clamp(cx, 14.0f,
                                        static_cast<float>(RENDER_W - 14));
                f.target_y = std::clamp(cy, fish_top_y(),
                                        fish_bottom_y(f.target_x));
                f.has_target = true;
                f.turn_timer = 0.0f;
                f.rest_timer = 0.0f;
            }
            break;
        case Tool::Feed:
            drop_selected_treat(cx, cy);
            break;
    }
}


const char* AquariumEffect::name() const {
    return EFFECT_FISH_TITLE;
}

void AquariumEffect::feed_at(float cx, float cy) {
    if (food_.size() >= 28) return;
    const uint32_t flake_cols[] = {
        px::rgb(224, 176, 96), px::rgb(198, 128, 70),
        px::rgb(164, 184, 84), px::rgb(224, 116, 74)};
    float bx = std::clamp(cx, 10.0f, static_cast<float>(RENDER_W - 10));
    float by = std::clamp(cy, 18.0f, 168.0f);
    for (int i = 0; i < 5; ++i) {
        Food fd;
        fd.x = std::clamp(bx + util::rand_float(-7.0f, 7.0f), 6.0f,
                          static_cast<float>(RENDER_W - 6));
        fd.y = by + util::rand_float(-5.0f, 5.0f);
        fd.vy = util::rand_float(4.0f, 9.0f);
        fd.phase = util::rand_float(0.0f, TAU);
        fd.life = util::rand_float(11.0f, 16.0f);
        fd.size = util::rand_float(1.0f, 1.8f);
        fd.color = flake_cols[util::rand_int(0, 3)];
        food_.push_back(fd);
    }
}

int AquariumEffect::fish_at(float cx, float cy) const {
    int best = -1;
    float best_d = 1e9f;
    for (size_t i = 0; i < fish_.size(); ++i) {
        const Fish& f = fish_[i];
        float scale = fish_scale(f);
        float fy = fish_y(f);
        float rx = std::max(8.0f, f.len * 1.65f * scale);
        float ry = std::max(6.0f, f.height * 2.1f * scale);
        float dx = (cx - f.x) / rx;
        float dy = (cy - fy) / ry;
        float d = dx * dx + dy * dy;
        if (d <= 1.0f && d < best_d) {
            best_d = d;
            best = static_cast<int>(i);
        }
    }
    return best;
}

void AquariumEffect::select_next() {
    if (fish_.empty()) {
        selected_fish_ = -1;
        radial_open_ = false;
        return;
    }
    int n = static_cast<int>(fish_.size());
    selected_fish_ = (selected_fish_ < 0) ? 0 : (selected_fish_ + 1) % n;
    radial_open_ = (tool_ == Tool::Context);
}

void AquariumEffect::update(float dt) {
    if (!initialized_)
        init_scene();

    time_ += dt;
    if (awake_timer_ > 0.0f) {
        awake_timer_ = std::max(0.0f, awake_timer_ - dt);
        if (awake_timer_ <= 0.0f) {
            radial_open_ = false;
            selected_fish_ = -1;
            for (auto& f : fish_) {
                f.bubble = BubbleKind::None;
                f.bubble_timer = 0.0f;
            }
        }
    }
    if (coin_counter_timer_ > 0.0f) coin_counter_timer_ -= dt;

    update_food(dt);
    update_coins(dt);
    update_emotes(dt);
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
    draw_eggs();
    draw_food();
    draw_coins();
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
    draw_emotes();
    draw_foreground_grass();

    // Slow, subtle color drift across the whole scene — mitigates burn-in
    // from the same colors sitting in the same spot for hours. Cheap: runs
    // once per frame over the low-res cache, not the real screen size.
    apply_color_wash(cache_.data(), RENDER_W, RENDER_H, time_, 0.08f);

    if (awake_timer_ > 0.0f) {
        for (const auto& f : fish_) {
            if (f.bubble != BubbleKind::None && f.bubble_timer > 0.0f)
                draw_thought_bubble(f);
        }
        if (selected_fish_ >= 0 &&
            selected_fish_ < static_cast<int>(fish_.size()))
            draw_selection_marker(fish_[static_cast<size_t>(selected_fish_)]);
        draw_dock();
        draw_treat_strip();
        draw_radial();
        draw_coin_counter();
    }
}

void AquariumEffect::render(uint32_t* buffer, int width, int height) {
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

} // namespace fish
