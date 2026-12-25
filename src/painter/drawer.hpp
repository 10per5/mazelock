#pragma once

#include "graphics/surface.hpp"

#include <cstdint>
#include <vector>

class Raycaster;

class Drawer {
    std::vector<uint32_t> row_buf_;
    std::vector<int> x_lut_;
public:
    void frame(Surface surface, Raycaster& raycaster,
               float wall_height,
               uint32_t overlay_color = 0, float overlay_alpha = 0.0f);
};
