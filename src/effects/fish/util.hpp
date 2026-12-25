#pragma once

#include <cmath>

namespace fish {

inline int floor_y_at(int x) {
    return 186 + static_cast<int>(3.0f * std::sin(x * 0.045f) +
                                  2.0f * std::sin(x * 0.11f + 1.3f));
}

} // namespace fish
