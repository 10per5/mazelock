#pragma once

#include <cstdint>

// Backend-neutral key symbols. Values match the standard X11/XKB keysyms so
// both the X11 and Wayland backends can feed the same InputManager.
using KeySymbol = uint32_t;

inline constexpr KeySymbol KEY_NONE = 0;
inline constexpr KeySymbol KEY_BACKSPACE = 0xff08;
inline constexpr KeySymbol KEY_TAB = 0xff09;
inline constexpr KeySymbol KEY_RETURN = 0xff0d;
inline constexpr KeySymbol KEY_ESCAPE = 0xff1b;
inline constexpr KeySymbol KEY_SPACE = 0x0020;
inline constexpr KeySymbol KEY_1 = 0x0031;
inline constexpr KeySymbol KEY_2 = 0x0032;
inline constexpr KeySymbol KEY_3 = 0x0033;
inline constexpr KeySymbol KEY_4 = 0x0034;
inline constexpr KeySymbol KEY_ASCII_TILDE = 0x007e;
inline constexpr KeySymbol KEY_LEFT = 0xff51;
inline constexpr KeySymbol KEY_UP = 0xff52;
inline constexpr KeySymbol KEY_RIGHT = 0xff53;
inline constexpr KeySymbol KEY_DOWN = 0xff54;
inline constexpr KeySymbol KEY_KP_ENTER = 0xff8d;
inline constexpr KeySymbol KEY_F1 = 0xffbe;
inline constexpr KeySymbol KEY_F4 = 0xffc1;
inline constexpr KeySymbol KEY_F10 = 0xffc7;
inline constexpr KeySymbol KEY_F11 = 0xffc8;
inline constexpr KeySymbol KEY_F12 = 0xffc9;
