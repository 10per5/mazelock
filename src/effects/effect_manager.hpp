#pragma once

#include "effect.hpp"
#include "graphics/surface.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

class Framebuffer;
class TextureManager;

class EffectManager {
public:
    ~EffectManager();

    void init(Framebuffer& fb);
    void shutdown(Framebuffer& fb);

    // Content names: "pipe", "fish", "flower" create/show an effect; anything
    // else (empty, "maze", "none") leaves that target without an effect.
    void configure(std::string_view primary_content,
                   std::string_view secondary_content,
                   const TextureManager& texman);

    bool active() const { return !effects_.empty(); }
    Effect* primary_effect() const { return primary_; }
    void update(float dt);
    void render_primary(Framebuffer& fb);
    void render_secondary(Framebuffer& fb);

private:
    struct Entry {
        std::string name;
        std::unique_ptr<Effect> effect;
    };

    struct Monitor {
        int width = 0;
        int height = 0;
    };

    Effect* get_or_create(std::string_view name, const TextureManager& texman);
    void render_effect(Effect& effect, Surface surface);

    std::vector<Entry> effects_;
    Effect* primary_ = nullptr;
    Effect* secondary_ = nullptr;
    std::vector<Monitor> monitors_;
    std::vector<uint32_t> scratch_;
};
