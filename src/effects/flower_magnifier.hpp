#pragma once

#include "effect.hpp"

#include <array>
#include <cstdint>
#include <vector>

class TextureManager;

// A small living garden that loops through a four-season year: plants sprout
// and grow in spring, bloom through summer, wilt to seed heads and drop
// leaves in autumn, then rest under snow in winter. Vines slowly creep up
// both sides and along the top corners to frame the garden. The scene is
// composed at a fixed 16:9 internal resolution and letterboxed / pillarboxed
// into whatever aspect ratio the real output has.
class FlowerMagnifierEffect : public Effect {
public:
    explicit FlowerMagnifierEffect(const TextureManager& textures);
    ~FlowerMagnifierEffect() override = default;

    void update(float dt) override;
    void render(uint32_t* buffer, int width, int height) override;
    const char* name() const override { return "Flower Garden"; }

    bool handles_key(KeySymbol ks) const override;
    void on_key(KeySymbol ks, bool press) override;
    bool wants_pointer() const override { return true; }
    void on_pointer(float nx, float ny, int button, bool press) override;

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
        float life_offset = 0.0f;
        float leaf_phase = 0.0f;
        float grow_anim = 1.0f;
    };

    struct Burst {
        float x = 0.0f;
        float y = 0.0f;
        float vx = 0.0f;
        float vy = 0.0f;
        float life = 1.0f;
        float max_life = 1.0f;
        float size = 1.5f;
        uint32_t color = 0;
    };

    struct Bug {
        bool active = false;
        bool jumping = false;
        int plant = -1;
        int target = -1;
        float x = 0.0f;
        float y = 0.0f;
        float sx = 0.0f;
        float sy = 0.0f;
        float jump_t = 0.0f;
        float jump_dur = 0.4f;
        float cooldown = 0.0f;
        float facing = 1.0f;
        float phase = 0.0f;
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

    struct Vine {
        int kind = 0; // 0 = climbing up a side, 1 = creeping along the top
        float base_x = 0.0f;
        float base_y = 0.0f;
        float dir = 1.0f;
        float length = 0.0f;
        float drift = 0.0f;
        float amp = 0.0f;
        float freq = 1.0f;
        float phase = 0.0f;
        float delay = 0.0f;
        float thickness = 1.5f;
        float seed = 0.0f;
        float regrow = 1.0f;
    };

    struct Particle {
        float x = 0.0f;
        float y = 0.0f;
        float vx = 0.0f;
        float vy = 0.0f;
        float phase = 0.0f;
        float spin = 0.0f;
        float size = 1.0f;
        uint32_t color = 0;
        int kind = 0; // 0 = spring petal, 1 = autumn leaf, 2 = snow
    };

    void init_scene();
    void build_background(int season, std::vector<uint32_t>& out);
    void compose_background();
    std::array<float, 4> season_weights() const;
    void plant_stage(const Plant& p, float& growth, float& bloom) const;
    void draw_clouds();
    void draw_plant(const Plant& p);
    void draw_butterfly(const Butterfly& b);
    void draw_vines();
    void vine_point(const Vine& v, float t, float& out_x,
                    float& out_y) const;
    void init_particles();
    void update_particles(float dt);
    void draw_particles();
    void draw_foreground_grass();
    void cut_at(float cx, float cy);
    void cut_vine_at(float cx, float cy);
    void update_bursts(float dt);
    void draw_bursts();
    void plant_head(const Plant& p, float& hx, float& hy) const;
    void bug_hop(int dx_dir, int dy_dir);
    void bug_rehost();
    void update_bug(float dt);
    void draw_bug();
    void stem_point(const Plant& p, float t, float sway, float growth,
                    float& out_x, float& out_y) const;

    const TextureManager& textures_;
    std::vector<Plant> plants_;
    std::vector<Butterfly> butterflies_;
    std::vector<Cloud> clouds_;
    std::vector<Vine> vines_;
    std::vector<Particle> particles_;
    std::vector<Burst> bursts_;
    Bug bug_;
    std::array<std::vector<uint32_t>, 4> bg_seasons_;
    std::vector<uint32_t> cache_;

    // Viewport rectangle in normalised output coordinates, saved by render()
    // so pointer clicks can be mapped back into the garden.
    float vp_x_ = 0.0f;
    float vp_y_ = 0.0f;
    float vp_w_ = 1.0f;
    float vp_h_ = 1.0f;

    float time_ = 0.0f;
    float vine_growth_ = 0.0f;
    bool initialized_ = false;

    static constexpr int CACHE_W = 384;
    static constexpr int CACHE_H = 216;
    static constexpr float SEASON_LEN = 32.0f;

    // Upscale LUTs, rebuilt only when the destination viewport size changes.
    std::vector<int> x_lut_;
    std::vector<int> y_lut_;
    int lut_w_ = -1;
    int lut_h_ = -1;
};
