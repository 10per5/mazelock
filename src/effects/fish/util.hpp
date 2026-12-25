#pragma once

#include <cmath>

namespace fish {

inline constexpr float TAU = 6.28318530718f;

int rand_int(int lo, int hi);
float rand_float(float lo, float hi);

inline int floor_y_at(int x) {
    return 186 + static_cast<int>(3.0f * std::sin(x * 0.045f) +
                                  2.0f * std::sin(x * 0.11f + 1.3f));
}

} // namespace fish
