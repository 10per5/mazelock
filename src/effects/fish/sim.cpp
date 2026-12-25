#include "effects/fish/aquarium.hpp"
#include "effects/fish/util.hpp"

#include <algorithm>
#include <cmath>

namespace fish {

float AquariumEffect::fish_mood(const Fish& f) const {
    return (f.hunger + f.social + f.fun) / 3.0f;
}

float AquariumEffect::fish_scale(const Fish& f) const {
    if (f.growth <= 0) return 0.72f;
    if (f.growth == 1) return 1.0f;
    return 1.28f;
}

float AquariumEffect::fish_y(const Fish& f) const {
    float y = f.base_y + std::sin(time_ * f.bob_freq + f.bob_phase) * f.bob_amp;
    if (f.hop_timer > 0.0f) {
        float t = 1.0f - std::clamp(f.hop_timer / HOP_DURATION, 0.0f, 1.0f);
        y -= std::sin(t * 3.14159265f) * 4.5f;
    }
    return y;
}

void AquariumEffect::show_bubble(Fish& f, BubbleKind b, float seconds) {
    f.bubble = b;
    f.bubble_timer = seconds;
}

void AquariumEffect::spawn_emotes(const Fish& f, Icon icon, int count) {
    if (emotes_.size() >= 64) return;
    float fy = fish_y(f);
    for (int i = 0; i < count; ++i) {
        Emote e;
        e.x = f.x + rand_float(-5.0f, 5.0f);
        e.y = fy - f.height * 1.2f + rand_float(-3.0f, 3.0f);
        e.vx = rand_float(-6.0f, 6.0f);
        e.vy = rand_float(-16.0f, -9.0f);
        e.max_life = rand_float(0.9f, 1.5f);
        e.life = e.max_life;
        e.icon = icon;
        emotes_.push_back(e);
    }
}

void AquariumEffect::pet_fish(size_t i) {
    Fish& f = fish_[i];
    f.social = std::min(100.0f, f.social + 22.0f);
    f.fun = std::min(100.0f, f.fun + 4.0f);
    float gain = (f.trait == Trait::Shy) ? 0.04f : 0.06f;
    f.tameness = std::min(1.0f, f.tameness + gain);
    f.hop_timer = HOP_DURATION;
    f.rest_timer = 0.0f;
    show_bubble(f, BubbleKind::Happy, 1.8f);
    spawn_emotes(f, Icon::Heart, 4);
}

void AquariumEffect::play_fish(size_t i) {
    Fish& f = fish_[i];
    float gain = (f.trait == Trait::Playful) ? 30.0f : 24.0f;
    f.fun = std::min(100.0f, f.fun + gain);
    f.social = std::min(100.0f, f.social + 6.0f);
    f.hop_timer = HOP_DURATION;
    f.play_timer = 1.2f;
    f.rest_timer = 0.0f;
    show_bubble(f, BubbleKind::Bored, 1.8f);
    spawn_emotes(f, Icon::Bubbles, 5);
}

void AquariumEffect::rest_fish(size_t i) {
    Fish& f = fish_[i];
    f.rest_timer = 7.0f;
    f.has_target = false;
    f.hop_timer = 0.0f;
    show_bubble(f, BubbleKind::Sleepy, 7.0f);
}

void AquariumEffect::feed_fish(size_t i) {
    Fish& f = fish_[i];
    feed_at(f.x + rand_float(-3.0f, 3.0f),
            std::clamp(fish_y(f) - 14.0f, 18.0f, 168.0f));
}

void AquariumEffect::eat_food(Fish& f, Food& fd) {
    fd.eaten = true;
    float nutrition = (f.trait == Trait::Greedy) ? 24.0f : 16.0f;
    f.hunger = std::min(100.0f, f.hunger + nutrition);
    f.fun = std::min(100.0f, f.fun + 2.0f);
    if (f.growth < 2) {
        f.growth_progress += 0.17f;
        if (f.growth_progress >= 1.0f) {
            f.growth_progress = 0.0f;
            ++f.growth;
            show_bubble(f, BubbleKind::Happy, 2.2f);
            spawn_emotes(f, Icon::Sparkle, 6);
        }
    }
}

void AquariumEffect::collect_coin(size_t idx) {
    if (idx >= coins_.size()) return;
    float x = coins_[idx].x;
    float y = coins_[idx].y;
    coins_.erase(coins_.begin() + static_cast<std::ptrdiff_t>(idx));
    ++coins_collected_;
    coin_counter_timer_ = 4.0f;
    for (int i = 0; i < 4; ++i) {
        Emote e;
        e.x = x + rand_float(-3.0f, 3.0f);
        e.y = y + rand_float(-2.0f, 2.0f);
        e.vx = rand_float(-8.0f, 8.0f);
        e.vy = rand_float(-18.0f, -8.0f);
        e.max_life = rand_float(0.6f, 1.0f);
        e.life = e.max_life;
        e.icon = Icon::Sparkle;
        emotes_.push_back(e);
    }
}

void AquariumEffect::update_needs(float dt) {
    for (auto& f : fish_) {
        if (f.hop_timer > 0.0f) f.hop_timer -= dt;
        if (f.play_timer > 0.0f) f.play_timer -= dt;
        if (f.rest_timer > 0.0f) f.rest_timer -= dt;
        if (f.bubble_timer > 0.0f) {
            f.bubble_timer -= dt;
            if (f.bubble_timer <= 0.0f) f.bubble = BubbleKind::None;
        }
        if (f.call_cooldown > 0.0f) f.call_cooldown -= dt;

        float decay = (f.rest_timer > 0.0f) ? 0.4f : 1.0f;
        float hunger_rate = (f.trait == Trait::Greedy) ? 0.68f : 0.5f;
        float social_rate = (f.trait == Trait::Lazy) ? 0.32f : 0.42f;
        float fun_rate = (f.trait == Trait::Playful) ? 0.38f : 0.48f;
        f.hunger = std::max(NEED_FLOOR, f.hunger - hunger_rate * decay * dt);
        f.social = std::max(NEED_FLOOR, f.social - social_rate * decay * dt);
        f.fun = std::max(NEED_FLOOR, f.fun - fun_rate * decay * dt);

        // Unattended fish slowly self-soothe back to a content baseline by
        // schooling, chasing bubbles and nibbling, so a long-idle tank stays
        // pleasant instead of drifting sad.
        if (awake_timer_ <= 0.0f && f.social < 58.0f && f.rest_timer <= 0.0f)
            f.social = std::min(58.0f, f.social + 1.4f * dt);
        if (awake_timer_ <= 0.0f && f.fun < 58.0f && f.rest_timer <= 0.0f)
            f.fun = std::min(58.0f, f.fun + 1.2f * dt);

        // Attention call while the tank is awake.
        if (awake_timer_ > 0.0f && f.call_cooldown <= 0.0f &&
            f.rest_timer <= 0.0f) {
            if (f.hunger < 45.0f) {
                show_bubble(f, BubbleKind::Hungry, 2.6f);
                f.hop_timer = HOP_DURATION;
                f.call_cooldown = rand_float(11.0f, 18.0f);
            } else if (f.social < 45.0f) {
                show_bubble(f, BubbleKind::Lonely, 2.6f);
                f.hop_timer = HOP_DURATION;
                f.call_cooldown = rand_float(11.0f, 18.0f);
            } else if (f.fun < 45.0f) {
                show_bubble(f, BubbleKind::Bored, 2.6f);
                f.hop_timer = HOP_DURATION;
                f.call_cooldown = rand_float(11.0f, 18.0f);
            }
        }

        // Fed adults shed a coin now and then.
        if (f.growth >= 1 && f.rest_timer <= 0.0f) {
            f.coin_timer -= dt;
            if (f.coin_timer <= 0.0f) {
                f.coin_timer = rand_float(11.0f, 20.0f);
                if (f.hunger > 55.0f && coins_.size() < 12) {
                    Coin c;
                    c.x = f.x + rand_float(-4.0f, 4.0f);
                    c.y = fish_y(f) + 2.0f;
                    c.vy = rand_float(5.0f, 9.0f);
                    c.phase = rand_float(0.0f, TAU);
                    c.life = 45.0f;
                    coins_.push_back(c);
                }
            }
        }
    }
}

void AquariumEffect::update_coins(float dt) {
    for (auto& c : coins_) {
        c.phase += dt * 2.4f;
        if (!c.settled) {
            c.y += c.vy * dt;
            c.x += std::sin(time_ * 1.4f + c.phase) * 3.0f * dt;
            int x = std::clamp(static_cast<int>(c.x), 4, RENDER_W - 5);
            float floor = static_cast<float>(floor_y_at(x) - 2);
            if (c.y >= floor) {
                c.y = floor;
                c.settled = true;
            }
        }
        c.life -= dt;
    }
    coins_.erase(std::remove_if(coins_.begin(), coins_.end(),
                                [](const Coin& c) { return c.life <= 0.0f; }),
                 coins_.end());
}

void AquariumEffect::update_emotes(float dt) {
    for (auto& e : emotes_) {
        e.life -= dt;
        e.x += e.vx * dt;
        e.y += e.vy * dt;
        e.vy *= (1.0f - dt * 0.8f);
    }
    emotes_.erase(std::remove_if(emotes_.begin(), emotes_.end(),
                                 [](const Emote& e) { return e.life <= 0.0f; }),
                  emotes_.end());
}

void AquariumEffect::update_food(float dt) {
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


void AquariumEffect::update_fish_control(Fish& f, size_t fi, float dt) {
    float vx = (key_right_ ? 1.0f : 0.0f) - (key_left_ ? 1.0f : 0.0f);
    float vy = (key_down_ ? 1.0f : 0.0f) - (key_up_ ? 1.0f : 0.0f);
    if (vx == 0.0f && vy == 0.0f) {
        update_fish_ai(f, fi, dt);
        return;
    }
    f.has_target = false;
    if (f.rest_timer > 0.0f) {
        f.rest_timer = 0.0f;
        if (f.bubble == BubbleKind::Sleepy) f.bubble = BubbleKind::None;
    }
    if (vx != 0.0f) {
        f.speed = vx > 0.0f ? std::max(std::abs(f.speed), 46.0f)
                            : -std::max(std::abs(f.speed), 46.0f);
        f.x += vx * 64.0f * dt;
    } else {
        f.x += f.speed * 0.22f * dt;
    }
    if (vy != 0.0f) f.base_y += vy * 46.0f * dt;
    f.x = std::clamp(f.x, 16.0f, static_cast<float>(RENDER_W - 16));
    f.base_y = std::clamp(f.base_y, 24.0f, 158.0f);
    float scale = fish_scale(f);
    for (auto& fd : food_) {
        if (!fd.eaten && std::abs(fd.x - f.x) < f.len * scale * 0.9f &&
            std::abs(fd.y - f.base_y) < f.height * scale * 1.2f)
            eat_food(f, fd);
    }
}

void AquariumEffect::update_fish_ai(Fish& f, size_t fi, float dt) {
    if (f.rest_timer > 0.0f) {
        float rest_y = std::clamp(
            static_cast<float>(floor_y_at(static_cast<int>(f.x)) - 10), 120.0f,
            158.0f);
        f.base_y += (rest_y - f.base_y) * std::min(1.0f, dt * 1.6f);
        f.x += f.speed * 0.12f * dt;
        if (f.x < 22.0f) f.speed = std::abs(f.speed);
        else if (f.x > RENDER_W - 22.0f) f.speed = -std::abs(f.speed);
        return;
    }

    if (f.has_target) {
        float dx = f.target_x - f.x;
        float dy = f.target_y - f.base_y;
        if (std::abs(dx) < 5.0f && std::abs(dy) < 5.0f) {
            f.has_target = false;
        } else {
            float sp = std::max(std::abs(f.speed), 28.0f);
            f.speed = (dx >= 0.0f) ? sp : -sp;
            f.x += f.speed * dt;
            f.base_y += std::clamp(dy, -1.0f, 1.0f) * 38.0f * dt;
            f.base_y = std::clamp(f.base_y, 24.0f, 158.0f);
            return;
        }
    }

    float scale = fish_scale(f);
    float mood_mult = 0.82f + 0.28f * (fish_mood(f) / 100.0f);
    if (f.trait == Trait::Active) mood_mult *= 1.18f;
    if (f.trait == Trait::Lazy) mood_mult *= 0.82f;

    // Food is always worth a detour.
    if (!food_.empty()) {
        int target = -1;
        float range = (f.trait == Trait::Greedy) ? 150.0f : 110.0f;
        float best = range * range;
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
            if (std::abs(dx) > f.len * scale * 0.35f) {
                float want = dx > 0.0f ? 1.0f : -1.0f;
                if ((f.speed > 0.0f) != (want > 0.0f))
                    f.speed = -f.speed * 1.12f;
            }
            f.base_y += std::clamp(dy, -1.0f, 1.0f) * 42.0f * dt;
            f.base_y = std::clamp(f.base_y, 24.0f, 158.0f);
            if (std::abs(dx) < f.len * scale * 0.75f &&
                std::abs(dy) < f.height * scale * 1.15f)
                eat_food(f, fd);
            f.x += f.speed * dt;
            if (f.speed > 0.0f && f.x > RENDER_W + f.len * 2.0f + 4.0f)
                respawn_fish(f, true);
            else if (f.speed < 0.0f && f.x < -f.len * 2.0f - 4.0f)
                respawn_fish(f, true);
            return;
        }
    }

    if (f.hunger < 45.0f) {
        float goal = 34.0f + std::sin(time_ * 0.7f + f.bob_phase) * 4.0f;
        f.base_y += std::clamp(goal - f.base_y, -1.0f, 1.0f) * 20.0f * dt;
    } else if (f.social < 45.0f && fish_.size() > 1) {
        int nearest = -1;
        float best = 1e9f;
        for (size_t j = 0; j < fish_.size(); ++j) {
            if (j == fi) continue;
            float dx = fish_[j].x - f.x;
            float dy = fish_[j].base_y - f.base_y;
            float d2 = dx * dx + dy * dy;
            if (d2 < best) {
                best = d2;
                nearest = static_cast<int>(j);
            }
        }
        if (nearest >= 0) {
            const Fish& other = fish_[static_cast<size_t>(nearest)];
            float dx = other.x - f.x;
            float dy = other.base_y - f.base_y;
            if (std::abs(dx) > 24.0f) {
                float want = dx > 0.0f ? 1.0f : -1.0f;
                if ((f.speed > 0.0f) != (want > 0.0f)) f.speed = -f.speed;
            }
            f.base_y += std::clamp(dy, -1.0f, 1.0f) * 18.0f * dt;
            if (std::abs(dx) < 34.0f && std::abs(dy) < 20.0f)
                f.social = std::min(70.0f, f.social + 3.5f * dt);
        }
    } else if (f.fun < 45.0f && !bubbles_.empty()) {
        int nearest = -1;
        float best = 1e9f;
        for (size_t j = 0; j < bubbles_.size(); ++j) {
            float dx = bubbles_[j].x - f.x;
            float dy = bubbles_[j].y - f.base_y;
            float d2 = dx * dx + dy * dy;
            if (d2 < best) {
                best = d2;
                nearest = static_cast<int>(j);
            }
        }
        if (nearest >= 0) {
            const Bubble& b = bubbles_[static_cast<size_t>(nearest)];
            float dx = b.x - f.x;
            float dy = b.y - f.base_y;
            if (std::abs(dx) > 4.0f) {
                float want = dx > 0.0f ? 1.0f : -1.0f;
                if ((f.speed > 0.0f) != (want > 0.0f)) f.speed = -f.speed;
            }
            f.base_y += std::clamp(dy, -1.0f, 1.0f) * 22.0f * dt;
            if (std::abs(dx) < 12.0f && std::abs(dy) < 12.0f)
                f.fun = std::min(70.0f, f.fun + 9.0f * dt);
        }
    }

    f.x += f.speed * mood_mult * dt;
    f.base_y = std::clamp(f.base_y, 24.0f, 158.0f);
    if (f.speed > 0.0f && f.x > RENDER_W + f.len * 2.0f + 4.0f)
        respawn_fish(f, true);
    else if (f.speed < 0.0f && f.x < -f.len * 2.0f - 4.0f)
        respawn_fish(f, true);
}

void AquariumEffect::update_entities(float dt) {
    update_needs(dt);
    for (size_t fi = 0; fi < fish_.size(); ++fi) {
        Fish& f = fish_[fi];
        if (static_cast<int>(fi) == selected_fish_)
            update_fish_control(f, fi, dt);
        else
            update_fish_ai(f, fi, dt);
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


} // namespace fish
