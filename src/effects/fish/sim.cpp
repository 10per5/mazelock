#include "effects/fish/aquarium.hpp"
#include "effects/fish/util.hpp"
#include "util/rng.hpp"
#include "cfg/constants.hpp"
#include "effects/pixel_art.hpp"

#include <algorithm>
#include <cmath>

namespace fish {

float AquariumEffect::fish_mood(const Fish& f) const {
    return (f.hunger + f.social + f.fun) / 3.0f;
}

float AquariumEffect::fish_scale(const Fish& f) const {
    float base = (f.growth <= 0) ? 0.72f : (f.growth == 1) ? 1.0f : 1.28f;
    if (has_mutation(f, MUT_SIZE)) base *= 1.15f;
    return base;
}

int AquariumEffect::mutation_count(uint8_t m) {
    int n = 0;
    while (m != 0) {
        n += static_cast<int>(m & 1u);
        m >>= 1;
    }
    return n;
}

bool AquariumEffect::has_mutation(const Fish& f, uint8_t m) {
    return (f.mutations & m) != 0;
}

int AquariumEffect::bond_tier(float bond) {
    if (bond >= 85.0f) return 3;
    if (bond >= 55.0f) return 2;
    if (bond >= 25.0f) return 1;
    return 0;
}

float AquariumEffect::bond_between(int a, int b) const {
    if (a < 0 || b < 0 || a >= MAX_FISH || b >= MAX_FISH || a == b)
        return 0.0f;
    return bonds_[static_cast<size_t>(a)][static_cast<size_t>(b)];
}

int AquariumEffect::best_partner(int idx, float min_bond) const {
    if (idx < 0 || idx >= static_cast<int>(fish_.size())) return -1;
    int best = -1;
    float best_bond = min_bond;
    int n = std::min(static_cast<int>(fish_.size()), MAX_FISH);
    for (int j = 0; j < n; ++j) {
        if (j == idx) continue;
        float b = bonds_[static_cast<size_t>(idx)][static_cast<size_t>(j)];
        if (b >= best_bond) {
            best_bond = b;
            best = j;
        }
    }
    return best;
}

int AquariumEffect::fish_index(const Fish& f) const {
    if (fish_.empty()) return -1;
    const Fish* base = fish_.data();
    const Fish* end = base + fish_.size();
    if (&f < base || &f >= end) return -1;
    return static_cast<int>(&f - base);
}

void AquariumEffect::reset_bonds(int idx) {
    if (idx < 0 || idx >= MAX_FISH) return;
    for (int j = 0; j < MAX_FISH; ++j) {
        bonds_[static_cast<size_t>(idx)][static_cast<size_t>(j)] = 0.0f;
        bonds_[static_cast<size_t>(j)][static_cast<size_t>(idx)] = 0.0f;
    }
}

void AquariumEffect::constrain_fish_y(Fish& f) const {
    f.base_y = std::clamp(f.base_y, fish_top_y(), fish_bottom_y(f.x));
}

void AquariumEffect::turn_fish(Fish& f, float dir, float boost) {
    if (dir == 0.0f || f.turn_timer > 0.0f) return;
    bool going_right = f.speed >= 0.0f;
    if ((dir > 0.0f) == going_right) return;
    float sp = std::clamp(std::abs(f.speed) * boost, 12.0f, 46.0f);
    f.speed = dir > 0.0f ? sp : -sp;
    f.turn_timer = 0.32f;
}

void AquariumEffect::update_separation() {
    int n = std::min(static_cast<int>(fish_.size()), MAX_FISH);
    for (int i = 0; i < n; ++i) {
        for (int j = i + 1; j < n; ++j) {
            Fish& a = fish_[static_cast<size_t>(i)];
            Fish& b = fish_[static_cast<size_t>(j)];
            if (a.x < 0.0f || a.x > RENDER_W || b.x < 0.0f || b.x > RENDER_W)
                continue;
            float min_dist =
                13.0f * (fish_scale(a) + fish_scale(b)) * 0.5f;
            float dx = a.x - b.x;
            float dy = a.base_y - b.base_y;
            float d2 = dx * dx + dy * dy;
            if (d2 >= min_dist * min_dist || d2 < 1e-4f) continue;
            float d = std::sqrt(d2);
            float nx = dx / d;
            float ny = dy / d;
            if (std::abs(ny) < 0.15f)
                ny = ((i + j) % 2 == 0) ? 1.0f : -1.0f;
            float push = (min_dist - d) * 0.45f;
            a.x = std::clamp(a.x + nx * push, 10.0f,
                             static_cast<float>(RENDER_W - 10));
            b.x = std::clamp(b.x - nx * push, 10.0f,
                             static_cast<float>(RENDER_W - 10));
            a.base_y += ny * push;
            b.base_y -= ny * push;
            constrain_fish_y(a);
            constrain_fish_y(b);
        }
    }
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
        e.x = f.x + util::rand_float(-5.0f, 5.0f);
        e.y = fy - f.height * 1.2f + util::rand_float(-3.0f, 3.0f);
        e.vx = util::rand_float(-6.0f, 6.0f);
        e.vy = util::rand_float(-16.0f, -9.0f);
        e.max_life = util::rand_float(0.9f, 1.5f);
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
    feed_at(f.x + util::rand_float(-3.0f, 3.0f),
            std::clamp(fish_y(f) - 14.0f, 18.0f, 168.0f));
}

bool AquariumEffect::grant_mutation(Fish& f) {
    if (mutation_count(f.mutations) >= MAX_MUTATIONS) return false;
    const uint8_t options[4] = {MUT_SIZE, MUT_SWIFT, MUT_GLOW, MUT_FINS};
    float weights[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    if (f.hunger > 70.0f) weights[0] += 1.0f;
    if (f.fun > 65.0f) weights[1] += 1.0f;
    if (f.tameness > 0.5f) weights[2] += 1.0f;
    if (f.social > 65.0f) weights[3] += 1.0f;

    float total = 0.0f;
    for (int i = 0; i < 4; ++i) {
        if (has_mutation(f, options[i])) weights[i] = 0.0f;
        total += weights[i];
    }
    if (total <= 0.0f) return false;

    float roll = util::rand_float(0.0f, total);
    uint8_t chosen = options[0];
    for (int i = 0; i < 4; ++i) {
        roll -= weights[i];
        if (roll <= 0.0f && weights[i] > 0.0f) {
            chosen = options[i];
            break;
        }
    }
    f.mutations |= chosen;
    f.hop_timer = HOP_DURATION;
    f.fun = std::min(100.0f, f.fun + 12.0f);
    show_bubble(f, BubbleKind::Happy, 2.4f);
    spawn_emotes(f, Icon::Sparkle, 8);
    return true;
}

void AquariumEffect::eat_food(Fish& f, Food& fd) {
    fd.eaten = true;
    float nutrition = (f.trait == Trait::Greedy) ? 24.0f : 16.0f;
    float growth_gain = 0.0f;
    switch (fd.kind) {
        case FoodKind::Flake:
            growth_gain = 0.17f;
            break;
        case FoodKind::GrowthPellet:
            nutrition = 10.0f;
            growth_gain = 0.55f;
            f.fun = std::min(100.0f, f.fun + 3.0f);
            break;
        case FoodKind::Loveberry:
            nutrition = 8.0f;
            f.fun = std::min(100.0f, f.fun + 8.0f);
            f.social = std::min(100.0f, f.social + 10.0f);
            {
                int idx = fish_index(f);
                if (idx >= 0) try_breed(f, static_cast<size_t>(idx));
            }
            break;
        case FoodKind::EvoSnack:
            nutrition = 10.0f;
            if (f.growth >= 2 && !grant_mutation(f)) {
                f.fun = std::min(100.0f, f.fun + 12.0f);
                show_bubble(f, BubbleKind::Happy, 2.0f);
                spawn_emotes(f, Icon::Sparkle, 4);
            } else if (f.growth < 2) {
                f.fun = std::min(100.0f, f.fun + 12.0f);
                show_bubble(f, BubbleKind::Happy, 2.0f);
                spawn_emotes(f, Icon::Heart, 3);
            }
            break;
    }
    f.hunger = std::min(100.0f, f.hunger + nutrition);
    if (fd.kind != FoodKind::Loveberry)
        f.fun = std::min(100.0f, f.fun + 2.0f);
    if (growth_gain > 0.0f && f.growth < 2) {
        f.growth_progress += growth_gain;
        if (f.growth_progress >= 1.0f) {
            f.growth_progress = 0.0f;
            ++f.growth;
            show_bubble(f, BubbleKind::Happy, 2.2f);
            spawn_emotes(f, Icon::Sparkle, 6);
        }
    }
}

void AquariumEffect::try_breed(Fish& eater, size_t idx) {
    if (idx >= fish_.size()) return;
    Fish& a = fish_[idx];
    if (a.growth < 1 || a.breed_cooldown > 0.0f) {
        show_bubble(eater, BubbleKind::Happy, 1.8f);
        spawn_emotes(eater, Icon::Heart, 3);
        return;
    }
    int partner = best_partner(static_cast<int>(idx), 85.0f);
    if (partner < 0) {
        show_bubble(eater, BubbleKind::Happy, 1.8f);
        spawn_emotes(eater, Icon::Heart, 3);
        return;
    }
    Fish& b = fish_[static_cast<size_t>(partner)];
    if (b.growth < 1 || b.breed_cooldown > 0.0f ||
        fish_.size() >= static_cast<size_t>(MAX_FISH) || eggs_.size() >= 4) {
        show_bubble(eater, BubbleKind::Happy, 1.8f);
        spawn_emotes(eater, Icon::Heart, 3);
        return;
    }
    spawn_egg(static_cast<int>(idx), partner);
    a.breed_cooldown = 50.0f;
    b.breed_cooldown = 50.0f;
    a.hop_timer = HOP_DURATION;
    b.hop_timer = HOP_DURATION;
    show_bubble(a, BubbleKind::Lonely, 2.4f);
    show_bubble(b, BubbleKind::Lonely, 2.4f);
    spawn_emotes(a, Icon::Heart, 4);
    spawn_emotes(b, Icon::Heart, 4);
}

void AquariumEffect::spawn_egg(int a, int b) {
    if (a < 0 || b < 0 || a >= static_cast<int>(fish_.size()) ||
        b >= static_cast<int>(fish_.size()))
        return;
    const Fish& fa = fish_[static_cast<size_t>(a)];
    const Fish& fb = fish_[static_cast<size_t>(b)];
    Egg e;
    e.x = (fa.x + fb.x) * 0.5f;
    e.y = (fish_y(fa) + fish_y(fb)) * 0.5f - 4.0f;
    e.vy = 5.0f;
    e.phase = util::rand_float(0.0f, TAU);
    e.hatch_timer = 18.0f;
    e.parent_a = a;
    e.parent_b = b;
    eggs_.push_back(e);
}

void AquariumEffect::spawn_baby(int a, int b, float x, float y) {
    if (fish_.size() >= static_cast<size_t>(MAX_FISH)) return;
    if (a < 0 || b < 0 || a >= static_cast<int>(fish_.size()) ||
        b >= static_cast<int>(fish_.size()))
        return;
    const Fish& pa = fish_[static_cast<size_t>(a)];
    const Fish& pb = fish_[static_cast<size_t>(b)];

    Fish baby;
    respawn_fish(baby, false);
    baby.kind = (util::rand_int(0, 1) == 0) ? pa.kind : pb.kind;
    baby.trait = (util::rand_int(0, 1) == 0) ? pa.trait : pb.trait;
    auto inherit_color = [](uint32_t ca, uint32_t cb) {
        uint32_t mixed = px::mix(ca, cb, util::rand_float(0.35f, 0.65f));
        return px::shade(mixed, util::rand_float(0.9f, 1.12f));
    };
    baby.body = inherit_color(pa.body, pb.body);
    baby.belly = inherit_color(pa.belly, pb.belly);
    baby.accent = inherit_color(pa.accent, pb.accent);
    baby.fin = inherit_color(pa.fin, pb.fin);

    uint8_t points[4] = {MUT_SIZE, MUT_SWIFT, MUT_GLOW, MUT_FINS};
    for (uint8_t m : points) {
        bool in_a = has_mutation(pa, m);
        bool in_b = has_mutation(pb, m);
        bool take = (in_a || in_b) && util::rand_int(0, 1) == 0;
        if (!take && mutation_count(baby.mutations) < MAX_MUTATIONS &&
            util::rand_float(0.0f, 1.0f) < 0.15f)
            take = true;
        if (take) baby.mutations |= m;
        if (mutation_count(baby.mutations) >= MAX_MUTATIONS) break;
    }

    baby.growth = 0;
    baby.growth_progress = 0.0f;
    baby.hunger = 85.0f;
    baby.social = 72.0f;
    baby.fun = 72.0f;
    baby.tameness = 0.3f;
    baby.breed_cooldown = 35.0f;
    baby.x = std::clamp(x, 20.0f, static_cast<float>(RENDER_W - 20));
    baby.base_y = std::clamp(y, 30.0f, 150.0f);
    baby.speed = (util::rand_int(0, 1) == 0) ? 20.0f : -20.0f;
    baby.has_target = false;
    baby.rest_timer = 0.0f;
    fish_.push_back(baby);
}

void AquariumEffect::hatch_egg(const Egg& e) {
    spawn_baby(e.parent_a, e.parent_b, e.x, e.y);
    for (int i = 0; i < 8; ++i) {
        Emote em;
        em.x = e.x + util::rand_float(-4.0f, 4.0f);
        em.y = e.y + util::rand_float(-3.0f, 3.0f);
        em.vx = util::rand_float(-10.0f, 10.0f);
        em.vy = util::rand_float(-18.0f, -8.0f);
        em.max_life = util::rand_float(0.7f, 1.3f);
        em.life = em.max_life;
        em.icon = Icon::Sparkle;
        emotes_.push_back(em);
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
        e.x = x + util::rand_float(-3.0f, 3.0f);
        e.y = y + util::rand_float(-2.0f, 2.0f);
        e.vx = util::rand_float(-8.0f, 8.0f);
        e.vy = util::rand_float(-18.0f, -8.0f);
        e.max_life = util::rand_float(0.6f, 1.0f);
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
        if (f.breed_cooldown > 0.0f) f.breed_cooldown -= dt;
        if (f.turn_timer > 0.0f) f.turn_timer -= dt;
        float sp = std::clamp(std::abs(f.speed), 8.0f, 48.0f);
        f.speed = (f.speed >= 0.0f) ? sp : -sp;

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
                f.call_cooldown = util::rand_float(11.0f, 18.0f);
            } else if (f.social < 45.0f) {
                show_bubble(f, BubbleKind::Lonely, 2.6f);
                f.hop_timer = HOP_DURATION;
                f.call_cooldown = util::rand_float(11.0f, 18.0f);
            } else if (f.fun < 45.0f) {
                show_bubble(f, BubbleKind::Bored, 2.6f);
                f.hop_timer = HOP_DURATION;
                f.call_cooldown = util::rand_float(11.0f, 18.0f);
            }
        }

        // Fed adults shed a coin now and then.
        if (f.growth >= 1 && f.rest_timer <= 0.0f) {
            f.coin_timer -= dt;
            if (f.coin_timer <= 0.0f) {
                f.coin_timer = util::rand_float(11.0f, 20.0f);
                if (f.hunger > 55.0f && coins_.size() < 12) {
                    Coin c;
                    c.x = f.x + util::rand_float(-4.0f, 4.0f);
                    c.y = fish_y(f) + 2.0f;
                    c.vy = util::rand_float(5.0f, 9.0f);
                    c.phase = util::rand_float(0.0f, TAU);
                    c.life = 45.0f;
                    coins_.push_back(c);
                }
            }
        }
    }
}

void AquariumEffect::update_relationships(float dt) {
    int n = std::min(static_cast<int>(fish_.size()), MAX_FISH);
    for (int i = 0; i < n; ++i) {
        for (int j = i + 1; j < n; ++j) {
            Fish& a = fish_[static_cast<size_t>(i)];
            Fish& b = fish_[static_cast<size_t>(j)];
            float dx = a.x - b.x;
            float dy = a.base_y - b.base_y;
            float dist = std::sqrt(dx * dx + dy * dy);
            float old_bond = bonds_[static_cast<size_t>(i)][static_cast<size_t>(j)];
            float bond = old_bond;
            float compat = (a.trait == b.trait) ? 1.5f : 0.85f;
            bool resting = a.rest_timer > 0.0f || b.rest_timer > 0.0f;
            if (!resting && dist < 50.0f)
                bond += 1.1f * compat * dt;
            else if (!resting && dist < 95.0f)
                bond += 0.25f * compat * dt;
            else if (dist > 135.0f)
                bond -= 0.2f * dt;
            bond = std::clamp(bond, 0.0f, 100.0f);
            bonds_[static_cast<size_t>(i)][static_cast<size_t>(j)] = bond;
            bonds_[static_cast<size_t>(j)][static_cast<size_t>(i)] = bond;

            if (bond_tier(bond) > bond_tier(old_bond)) {
                spawn_emotes(a, Icon::Heart, 3);
                spawn_emotes(b, Icon::Heart, 3);
                if (awake_timer_ > 0.0f) {
                    show_bubble(a, BubbleKind::Lonely, 2.2f);
                    show_bubble(b, BubbleKind::Lonely, 2.2f);
                }
                if (bond_tier(bond) == 3) {
                    a.hop_timer = HOP_DURATION;
                    b.hop_timer = HOP_DURATION;
                }
            }
        }
    }
}

void AquariumEffect::update_eggs(float dt) {
    for (size_t i = 0; i < eggs_.size();) {
        Egg& e = eggs_[i];
        e.phase += dt * 1.6f;
        int gx = std::clamp(static_cast<int>(e.x), 4, RENDER_W - 5);
        float rest_y = static_cast<float>(floor_y_at(gx) - 4);
        if (e.y < rest_y) e.y = std::min(rest_y, e.y + e.vy * dt);
        e.hatch_timer -= dt;
        if (e.hatch_timer <= 0.0f) {
            Egg copy = e;
            eggs_.erase(eggs_.begin() + static_cast<std::ptrdiff_t>(i));
            hatch_egg(copy);
        } else {
            ++i;
        }
    }
}

void AquariumEffect::spawn_treat(FoodKind kind, float cx, float cy) {
    if (food_.size() >= 28) return;
    Food fd;
    fd.kind = kind;
    fd.x = std::clamp(cx, 8.0f, static_cast<float>(RENDER_W - 8));
    fd.y = std::clamp(cy, 16.0f, 168.0f);
    fd.phase = util::rand_float(0.0f, TAU);
    fd.life = 24.0f;
    switch (kind) {
        case FoodKind::GrowthPellet:
            fd.vy = 5.2f;
            fd.size = 2.0f;
            fd.color = px::rgb(126, 196, 84);
            break;
        case FoodKind::Loveberry:
            fd.vy = 4.6f;
            fd.size = 1.9f;
            fd.color = px::rgb(232, 78, 110);
            break;
        case FoodKind::EvoSnack:
            fd.vy = 4.8f;
            fd.size = 1.8f;
            fd.color = px::rgb(178, 124, 246);
            break;
        default:
            fd.vy = 7.0f;
            fd.size = 1.3f;
            fd.color = px::rgb(224, 176, 96);
            break;
    }
    food_.push_back(fd);
}

void AquariumEffect::drop_selected_treat(float cx, float cy) {
    if (selected_treat_ == TREAT_FLAKE) {
        feed_at(cx, cy);
        return;
    }
    int cost = treat_cost(selected_treat_);
    if (coins_collected_ < cost) return;
    coins_collected_ -= cost;
    coin_counter_timer_ = 4.0f;
    FoodKind kind = FoodKind::Flake;
    if (selected_treat_ == TREAT_GROWTH) kind = FoodKind::GrowthPellet;
    else if (selected_treat_ == TREAT_LOVE) kind = FoodKind::Loveberry;
    else if (selected_treat_ == TREAT_EVO) kind = FoodKind::EvoSnack;
    spawn_treat(kind, cx, cy);
    if (coins_collected_ < cost) selected_treat_ = TREAT_FLAKE;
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
    float speed_boost = has_mutation(f, MUT_SWIFT) ? 1.16f : 1.0f;
    if (vx != 0.0f) {
        f.speed = vx > 0.0f ? std::max(std::abs(f.speed), 46.0f)
                            : -std::max(std::abs(f.speed), 46.0f);
        f.x += vx * 64.0f * speed_boost * dt;
    } else {
        f.x += f.speed * 0.22f * speed_boost * dt;
    }
    if (vy != 0.0f) f.base_y += vy * 46.0f * dt;
    f.x = std::clamp(f.x, 16.0f, static_cast<float>(RENDER_W - 16));
    constrain_fish_y(f);
    float scale = fish_scale(f);
    float eat_reach_y = std::max(f.height * scale * 1.3f, 11.0f);
    for (auto& fd : food_) {
        if (!fd.eaten && std::abs(fd.x - f.x) < f.len * scale * 0.9f &&
            std::abs(fd.y - f.base_y) < eat_reach_y)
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
        bool at_x = std::abs(dx) < 6.0f;
        bool at_y = std::abs(dy) < 8.0f;
        bool at_floor = f.base_y >= fish_bottom_y(f.x) - 1.0f &&
                        f.target_y > f.base_y;
        if (at_x && (at_y || at_floor)) {
            f.has_target = false;
        } else {
            float want_dir = dx >= 0.0f ? 1.0f : -1.0f;
            turn_fish(f, want_dir, 1.0f);
            if ((f.speed >= 0.0f) == (want_dir > 0.0f) &&
                std::abs(f.speed) < 28.0f)
                f.speed = want_dir * 28.0f;
            f.x += f.speed * dt;
            f.base_y += std::clamp(dy, -1.0f, 1.0f) * 38.0f * dt;
            constrain_fish_y(f);
            return;
        }
    }

    float scale = fish_scale(f);
    float mood_mult = 0.82f + 0.28f * (fish_mood(f) / 100.0f);
    if (f.trait == Trait::Active) mood_mult *= 1.18f;
    if (f.trait == Trait::Lazy) mood_mult *= 0.82f;
    if (has_mutation(f, MUT_SWIFT)) mood_mult *= 1.16f;
    mood_mult = std::min(mood_mult, 1.35f);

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
                turn_fish(f, want, 1.10f);
            }
            f.base_y += std::clamp(dy, -1.0f, 1.0f) * 42.0f * dt;
            constrain_fish_y(f);
            if (std::abs(dx) < f.len * scale * 0.75f &&
                std::abs(dy) < std::max(f.height * scale * 1.3f, 11.0f))
                eat_food(f, fd);
            f.x += f.speed * mood_mult * dt;
            if (f.speed > 0.0f && f.x > RENDER_W + f.len * 2.0f + 4.0f)
                respawn_fish(f, true);
            else if (f.speed < 0.0f && f.x < -f.len * 2.0f - 4.0f)
                respawn_fish(f, true);
            return;
        }
    }

    int partner = best_partner(static_cast<int>(fi), 25.0f);
    float social_threshold = (partner >= 0) ? 62.0f : 45.0f;
    if (f.hunger < 45.0f) {
        float goal = 34.0f + std::sin(time_ * 0.7f + f.bob_phase) * 4.0f;
        f.base_y += std::clamp(goal - f.base_y, -1.0f, 1.0f) * 20.0f * dt;
    } else if (f.social < social_threshold && fish_.size() > 1) {
        int nearest = partner;
        if (nearest < 0) {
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
        }
        if (nearest >= 0) {
            const Fish& other = fish_[static_cast<size_t>(nearest)];
            float dx = other.x - f.x;
            float dy = other.base_y - f.base_y;
            if (std::abs(dx) > 26.0f) {
                float want = dx > 0.0f ? 1.0f : -1.0f;
                turn_fish(f, want);
            }
            f.base_y += std::clamp(dy, -1.0f, 1.0f) * 18.0f * dt;
            if (std::abs(dx) < 34.0f && std::abs(dy) < 20.0f)
                f.social = std::min(80.0f, f.social + 3.5f * dt);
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
            if (std::abs(dx) > 6.0f) {
                float want = dx > 0.0f ? 1.0f : -1.0f;
                turn_fish(f, want);
            }
            f.base_y += std::clamp(dy, -1.0f, 1.0f) * 22.0f * dt;
            if (std::abs(dx) < 12.0f && std::abs(dy) < 12.0f)
                f.fun = std::min(70.0f, f.fun + 9.0f * dt);
        }
    }

    f.x += f.speed * mood_mult * dt;
    constrain_fish_y(f);
    if (f.speed > 0.0f && f.x > RENDER_W + f.len * 2.0f + 4.0f)
        respawn_fish(f, true);
    else if (f.speed < 0.0f && f.x < -f.len * 2.0f - 4.0f)
        respawn_fish(f, true);
}

void AquariumEffect::update_entities(float dt) {
    update_needs(dt);
    update_relationships(dt);
    for (size_t fi = 0; fi < fish_.size(); ++fi) {
        Fish& f = fish_[fi];
        if (static_cast<int>(fi) == selected_fish_)
            update_fish_control(f, fi, dt);
        else
            update_fish_ai(f, fi, dt);
    }
    update_separation();
    update_eggs(dt);

    for (auto& s : shrimp_) {
        s.x += s.speed * dt;
        if (s.speed > 0.0f && s.x > RENDER_W + 12.0f) {
            s.x = -12.0f;
            s.speed = util::rand_float(5.0f, 12.0f);
        } else if (s.speed < 0.0f && s.x < -12.0f) {
            s.x = RENDER_W + 12.0f;
            s.speed = -util::rand_float(5.0f, 12.0f);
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
            j.x = util::rand_float(30.0f, RENDER_W - 30.0f);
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
