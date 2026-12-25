#pragma once

#include "effects/effect.hpp"
#include "effects/fish/entities.hpp"
#include "effects/fish/decor.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace fish {

// Slow-swimming reef aquarium screensaver. Everything is simulated at a fixed
// low internal resolution (RENDER_W x RENDER_H) and nearest-neighbour
// upscaled to the actual monitor size, same approach as PipeEffect.
class AquariumEffect : public Effect {
public:
    AquariumEffect();
    ~AquariumEffect() override = default;

    void update(float dt) override;
    void render(uint32_t* buffer, int width, int height) override;
    const char* name() const override;

    bool handles_key(KeySymbol ks) const override;
    void on_key(KeySymbol ks, bool press) override;
    bool wants_pointer() const override { return true; }
    void on_pointer(float nx, float ny, int button, bool press) override;

private:
    enum class Tool : uint8_t { Context, Pet, Move, Feed };
    enum { TREAT_FLAKE = 0, TREAT_GROWTH = 1, TREAT_LOVE = 2, TREAT_EVO = 3 };

    static constexpr int MAX_FISH = 12;
    static constexpr int MAX_MUTATIONS = 2;

    static constexpr int treat_cost(int index) {
        return index == TREAT_GROWTH ? 2
             : index == TREAT_LOVE   ? 3
             : index == TREAT_EVO    ? 4
                                     : 0;
    }

    void init_scene();
    void build_background();
    void respawn_fish(Fish& f, bool at_edge);
    void respawn_bubble(Bubble& b);
    void update_entities(float dt);
    void update_needs(float dt);
    void update_relationships(float dt);
    void update_coins(float dt);
    void update_emotes(float dt);
    void update_eggs(float dt);
    void update_fish_ai(Fish& f, size_t fi, float dt);
    void update_fish_control(Fish& f, size_t fi, float dt);
    void update_separation();
    void constrain_fish_y(Fish& f) const;
    void turn_fish(Fish& f, float dir, float boost = 1.0f);
    void eat_food(Fish& f, Food& fd);
    void try_breed(Fish& eater, size_t idx);
    void spawn_egg(int a, int b);
    void hatch_egg(const Egg& e);
    void spawn_baby(int a, int b, float x, float y);
    void spawn_treat(FoodKind kind, float cx, float cy);
    void drop_selected_treat(float cx, float cy);
    bool grant_mutation(Fish& f);
    static int mutation_count(uint8_t m);
    static bool has_mutation(const Fish& f, uint8_t m);
    static int bond_tier(float bond);
    float bond_between(int a, int b) const;
    int best_partner(int idx, float min_bond) const;
    void reset_bonds(int idx);
    int fish_index(const Fish& f) const;
    void collect_coin(size_t idx);
    void wake_up();
    float ui_alpha() const;
    float fish_mood(const Fish& f) const;
    float fish_scale(const Fish& f) const;
    float fish_y(const Fish& f) const;
    int fish_at(float cx, float cy) const;
    void pet_fish(size_t i);
    void play_fish(size_t i);
    void rest_fish(size_t i);
    void feed_fish(size_t i);
    void show_bubble(Fish& f, BubbleKind b, float seconds);
    void spawn_emotes(const Fish& f, Icon icon, int count);
    std::array<int, 4> radial_actions(const Fish& f) const;
    std::array<Icon, 4> radial_icons(const Fish& f) const;
    void radial_slots(const Fish& f, float out_x[4], float out_y[4]) const;
    bool handle_click_ui(float cx, float cy);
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
    void select_next();
    void draw_selection_marker(const Fish& f);
    void draw_foreground_grass();
    void draw_coins();
    void draw_emotes();
    void draw_thought_bubble(const Fish& f);
    void draw_dock();
    void draw_treat_strip();
    void draw_radial();
    void draw_coin_counter();
    void draw_eggs();
    static void draw_icon(uint32_t* buf, float cx, float cy, float r, Icon icon,
                          float a);

    static constexpr int RENDER_W = 384;
    static constexpr int RENDER_H = 216;

    static constexpr float AWAKE_DURATION = 60.0f;
    static constexpr float NEED_FLOOR = 30.0f;
    static constexpr float HOP_DURATION = 0.45f;

    static constexpr int DOCK_CELL = 15;
    static constexpr int DOCK_GAP = 2;
    static constexpr int DOCK_PAD = 3;
    static constexpr int DOCK_W = 4 * DOCK_CELL + 3 * DOCK_GAP + 2 * DOCK_PAD;
    static constexpr int DOCK_H = DOCK_CELL + 2 * DOCK_PAD;
    static constexpr int DOCK_X = RENDER_W - DOCK_W - 4;
    static constexpr int DOCK_Y = RENDER_H - DOCK_H - 4;
    static constexpr int TREAT_Y = DOCK_Y - DOCK_H - 2;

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
    std::vector<Coin> coins_;
    std::vector<Emote> emotes_;
    std::vector<Egg> eggs_;
    std::array<std::array<float, MAX_FISH>, MAX_FISH> bonds_{};

    int selected_fish_ = -1;
    bool radial_open_ = false;
    Tool tool_ = Tool::Context;
    int selected_treat_ = TREAT_FLAKE;
    float awake_timer_ = 0.0f;
    int coins_collected_ = 0;
    float coin_counter_timer_ = 0.0f;
    bool key_up_ = false;
    bool key_down_ = false;
    bool key_left_ = false;
    bool key_right_ = false;

    float time_ = 0.0f;
    bool initialized_ = false;

    std::vector<int> x_lut_;
    int lut_w_ = -1;
};

} // namespace fish
