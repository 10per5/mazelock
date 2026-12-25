#pragma once

#include <array>
#include <string_view>

constexpr float PI = 3.14159265358979f;
constexpr float PI_2 = 1.57079632679f;
constexpr float TAU = 6.28318530718f;

// Display content / effect names
inline constexpr std::string_view EFFECT_RANDOM = "random";
inline constexpr std::string_view EFFECT_MAZE   = "maze";
inline constexpr std::string_view EFFECT_PIPE   = "pipe";
inline constexpr std::string_view EFFECT_FISH   = "fish";
inline constexpr const char* EFFECT_FISH_TITLE  = "Fish Aquarium";
inline constexpr std::string_view EFFECT_FLOWER = "flower";
inline constexpr std::string_view EFFECT_NONE   = "none";

inline constexpr std::string_view DEFAULT_EFFECT = EFFECT_RANDOM;

inline constexpr std::array RANDOM_EFFECTS = {
    EFFECT_MAZE,
    EFFECT_PIPE,
    EFFECT_FISH,
    EFFECT_FLOWER,
};

// --effect target selectors
inline constexpr std::string_view TARGET_ALL       = "all";
inline constexpr std::string_view TARGET_BOTH      = "both";
inline constexpr std::string_view TARGET_PRIMARY   = "primary";
inline constexpr std::string_view TARGET_SECONDARY = "secondary";
