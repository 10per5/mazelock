#pragma once

#include "ui/key_symbol.hpp"

// WASD movement is enabled by default. Define WASD_MOVEMENT=0 at compile
// time (or configure with `premake5 --no-wasd gmake2`) to disable it while
// keeping the arrow keys active.
#ifndef WASD_MOVEMENT
#define WASD_MOVEMENT 1
#endif

namespace gamekeys {

inline constexpr bool wasd_enabled() { return WASD_MOVEMENT != 0; }

inline bool is_up(KeySymbol ks) {
    if (ks == KEY_UP) return true;
#if WASD_MOVEMENT
    return ks == 'w' || ks == 'W';
#else
    return false;
#endif
}

inline bool is_down(KeySymbol ks) {
    if (ks == KEY_DOWN) return true;
#if WASD_MOVEMENT
    return ks == 's' || ks == 'S';
#else
    return false;
#endif
}

inline bool is_left(KeySymbol ks) {
    if (ks == KEY_LEFT) return true;
#if WASD_MOVEMENT
    return ks == 'a' || ks == 'A';
#else
    return false;
#endif
}

inline bool is_right(KeySymbol ks) {
    if (ks == KEY_RIGHT) return true;
#if WASD_MOVEMENT
    return ks == 'd' || ks == 'D';
#else
    return false;
#endif
}

inline bool is_movement_key(KeySymbol ks) {
    return is_up(ks) || is_down(ks) || is_left(ks) || is_right(ks);
}

} // namespace gamekeys
