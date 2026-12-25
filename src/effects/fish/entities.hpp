#pragma once

#include <cstdint>

namespace fish {

enum class FishKind : uint8_t { Clown, Tang, Angelfish, Guppy, Puffer };
enum class Trait : uint8_t { Playful, Active, Shy, Greedy, Lazy };
enum class BubbleKind : uint8_t {
    None,
    Hungry,
    Lonely,
    Bored,
    Happy,
    Sleepy,
    Alert
};
enum class Icon : uint8_t {
    Flake,
    Heart,
    Bubbles,
    Sparkle,
    Zzz,
    Alert,
    Context,
    Move
};

struct Fish {
    float x = 0.0f;
    float base_y = 0.0f;
    float speed = 0.0f;
    float bob_phase = 0.0f;
    float bob_freq = 0.0f;
    float bob_amp = 0.0f;
    float len = 8.0f;
    float height = 5.0f;
    FishKind kind = FishKind::Clown;
    uint32_t body = 0;
    uint32_t belly = 0;
    uint32_t accent = 0;
    uint32_t fin = 0;
    float tail_phase = 0.0f;

    Trait trait = Trait::Playful;
    float hunger = 78.0f;
    float social = 70.0f;
    float fun = 70.0f;
    float tameness = 0.3f;
    int growth = 1; // 0 juvenile, 1 adult, 2 chonky
    float growth_progress = 0.0f;
    float coin_timer = 12.0f;
    float call_cooldown = 8.0f;
    float hop_timer = 0.0f;
    float rest_timer = 0.0f;
    float play_timer = 0.0f;
    float target_x = 0.0f;
    float target_y = 0.0f;
    bool has_target = false;
    BubbleKind bubble = BubbleKind::None;
    float bubble_timer = 0.0f;
};

struct Food {
    float x = 0.0f;
    float y = 0.0f;
    float vy = 0.0f;
    float phase = 0.0f;
    float life = 12.0f;
    float size = 1.2f;
    uint32_t color = 0;
    bool eaten = false;
};

struct Coin {
    float x = 0.0f;
    float y = 0.0f;
    float vy = 0.0f;
    float phase = 0.0f;
    float life = 45.0f;
    bool settled = false;
};

struct Emote {
    float x = 0.0f;
    float y = 0.0f;
    float vx = 0.0f;
    float vy = 0.0f;
    float life = 1.0f;
    float max_life = 1.0f;
    Icon icon = Icon::Heart;
};

} // namespace fish
