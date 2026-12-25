#pragma once

#include <cstdint>

namespace fish {

struct Shrimp {
    float x = 0.0f;
    float base_y = 0.0f;
    float speed = 0.0f;
    float phase = 0.0f;
    uint32_t color = 0;
};

struct Octopus {
    float x = 0.0f;
    float base_y = 0.0f;
    float phase = 0.0f;
    float speed = 0.0f;
    uint32_t color = 0;
};

struct Jellyfish {
    float x = 0.0f;
    float base_y = 0.0f;
    float phase = 0.0f;
    float speed = 0.0f;
    float drift = 0.0f;
    uint32_t color = 0;
};

struct Crab {
    float x = 0.0f;
    float base_y = 0.0f;
    float speed = 0.0f;
    float phase = 0.0f;
    uint32_t color = 0;
};

struct Seahorse {
    float x = 0.0f;
    float base_y = 0.0f;
    float phase = 0.0f;
    uint32_t color = 0;
};

struct Kelp {
    int base_x = 0;
    int height = 0;
    float phase = 0.0f;
    float speed = 0.0f;
    int type = 0; // 0 = tall kelp, 1 = bushy red algae
    uint32_t color = 0;
};

struct SeaGrass {
    int base_x = 0;
    int height = 0;
    float phase = 0.0f;
    int blades = 4;
    uint32_t color = 0;
};

struct Anemone {
    int x = 0;
    int y = 0;
    float phase = 0.0f;
    int tentacles = 12;
    uint32_t color = 0;
    uint32_t tip = 0;
};

struct Bubble {
    float x = 0.0f;
    float y = 0.0f;
    float speed = 0.0f;
    float phase = 0.0f;
    int radius = 1;
};

} // namespace fish
