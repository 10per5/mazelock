#pragma once

#include "effect.hpp"

#include <cstdint>
#include <vector>

class TextureManager;

// A small living garden: sky, hills, fence, grass, and a bed of flowers that
// open from buds, sway in the breeze, and attract a few butterflies. The
// scene is composed at a fixed 16:9 internal resolution and letterboxed /
// pillarboxed into whatever aspect ratio the real output has.
class FlowerMagnifierEffect : public Effect {
public:
    explicit FlowerMagnifierEffect(const TextureManager& textures);
    ~FlowerMagnifierEffect() override = default;

    void update(float dt) override;
    void render(uint32_t* buffer, int width, int height) override;
    const char* name() const override { return "Flower Garden"; }

private:
    struct Plant {
        float x = 0.0f;
        float base_y = 0.0f;
        float height = 0.0f;
        float scale = 1.0f;
        int species = 0;
        float sway_phase = 0.0f;
        float sway_speed = 0.0f;
        float sway_amp = 0.0f;
        float bloom_offset = 0.0f;
        float bloom_period = 30.0f;
        float leaf_phase = 0.0f;
    };

    struct Butterfly {
        float base_x = 0.0f;
        float base_y = 0.0f;
        float phase = 0.0f;
        float speed = 1.0f;
        float amp_x = 20.0f;
        float amp_y = 10.0f;
        float size = 4.0f;
        uint32_t color1 = 0;
        uint32_t color2 = 0;
    };

    struct Cloud {
        float x = 0.0f;
        float y = 0.0f;
        float speed = 0.0f;
        float scale = 1.0f;
    };

    void init_scene();
    void build_background();
    void draw_clouds();
    void draw_plant(const Plant& p);
    void draw_butterfly(const Butterfly& b);
    void draw_foreground_grass();
    float plant_bloom(const Plant& p) const;
    void stem_point(const Plant& p, float t, float sway, float& out_x,
                    float& out_y) const;

    const TextureManager& textures_;
    std::vector<Plant> plants_;
    std::vector<Butterfly> butterflies_;
    std::vector<Cloud> clouds_;
    std::vector<uint32_t> cache_;
    std::vector<uint32_t> bg_;

    float time_ = 0.0f;
    bool initialized_ = false;

    static constexpr int CACHE_W = 384;
    static constexpr int CACHE_H = 216;

    // Upscale LUTs, rebuilt only when the destination viewport size changes.
    std::vector<int> x_lut_;
    std::vector<int> y_lut_;
    int lut_w_ = -1;
    int lut_h_ = -1;
};
