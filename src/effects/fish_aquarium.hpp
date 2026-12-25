#pragma once

#include "effect.hpp"

#include <cstdint>
#include <vector>

// Slow-swimming reef aquarium screensaver. Everything is simulated at a fixed
// low internal resolution (RENDER_W x RENDER_H) and nearest-neighbour
// upscaled to the actual monitor size, same approach as PipeEffect.
class FishAquariumEffect : public Effect {
public:
    FishAquariumEffect();
    ~FishAquariumEffect() override = default;

    void update(float dt) override;
    void render(uint32_t* buffer, int width, int height) override;
    const char* name() const override { return "Fish Aquarium"; }

    bool handles_key(KeySymbol ks) const override;
    void on_key(KeySymbol ks, bool press) override;
    bool wants_pointer() const override { return true; }
    void on_pointer(float nx, float ny, int button, bool press) override;

private:
    enum class FishKind : uint8_t { Clown, Tang, Angelfish, Guppy, Puffer };

    struct Fish {
        float x = 0.0f;
        float base_y = 0.0f;
        float speed = 0.0f;
        float bob_phase = 0.0f;
        float bob_freq = 0.0f;
        float bob_amp = 0.0f;
        float len = 8.0f;
        float height = 5.0f;
        FishKind kind = FishKind::Clown;
        uint32_t body = 0;
        uint32_t belly = 0;
        uint32_t accent = 0;
        uint32_t fin = 0;
        float tail_phase = 0.0f;
    };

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

    struct Food {
        float x = 0.0f;
        float y = 0.0f;
        float vy = 0.0f;
        float phase = 0.0f;
        float life = 12.0f;
        float size = 1.2f;
        uint32_t color = 0;
        bool eaten = false;
    };

    void init_scene();
    void build_background();
    void respawn_fish(Fish& f, bool at_edge);
    void respawn_bubble(Bubble& b);
    void update_entities(float dt);
    void draw_water_rays();
    void draw_kelp(const Kelp& k);
    void draw_seagrass(const SeaGrass& g);
    void draw_anemone(const Anemone& a);
    void draw_fish(const Fish& f);
    void draw_shrimp(const Shrimp& s);
    void draw_octopus(const Octopus& o);
    void draw_jellyfish(const Jellyfish& j);
    void draw_crab(const Crab& c);
    void draw_seahorse(const Seahorse& s);
    void draw_bubble(const Bubble& b);
    void draw_food();
    void update_food(float dt);
    void feed_at(float cx, float cy);
    void select_at(float cx, float cy);
    void select_next();
    void draw_selection_marker(const Fish& f);
    void draw_foreground_grass();

    static constexpr int RENDER_W = 384;
    static constexpr int RENDER_H = 216;

    std::vector<uint32_t> cache_;
    std::vector<uint32_t> bg_;
    std::vector<Fish> fish_;
    std::vector<Shrimp> shrimp_;
    std::vector<Octopus> octopus_;
    std::vector<Jellyfish> jellyfish_;
    std::vector<Crab> crabs_;
    std::vector<Seahorse> seahorses_;
    std::vector<Kelp> kelp_;
    std::vector<SeaGrass> seagrass_;
    std::vector<Anemone> anemones_;
    std::vector<Bubble> bubbles_;
    std::vector<Food> food_;

    int selected_fish_ = -1;
    bool key_up_ = false;
    bool key_down_ = false;
    bool key_left_ = false;
    bool key_right_ = false;

    float time_ = 0.0f;
    bool initialized_ = false;

    // Nearest-neighbour upscale LUT — built once per output size instead of
    // dividing on every pixel every frame.
    std::vector<int> x_lut_;
    int lut_w_ = -1;
};
