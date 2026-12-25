#pragma once

#include "graphics/surface.hpp"

class PasswordOverlay;
class TextureManager;

class HeartDisplay {
public:
    HeartDisplay(PasswordOverlay& overlay, TextureManager& texman);

    void draw(Surface surface) const;

private:
    PasswordOverlay& overlay_;
    TextureManager& texman_;

    static constexpr int TEX = 16;
};
