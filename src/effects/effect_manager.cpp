#include "effect_manager.hpp"
#include "cfg/constants.hpp"
#include "effect.hpp"
#include "fish/aquarium.hpp"
#include "flower_magnifier.hpp"
#include "pipe_effect.hpp"
#include "graphics/framebuffer.hpp"
#include "graphics/texture_manager.hpp"

#include <algorithm>
#include <cstring>

EffectManager::~EffectManager() = default;

void EffectManager::init(Framebuffer& fb) {
    size_t n = fb.num_blackouts();
    monitors_.resize(n);
    for (size_t i = 0; i < n; ++i) {
        monitors_[i].width  = fb.blackout_width(static_cast<int>(i));
        monitors_[i].height = fb.blackout_height(static_cast<int>(i));
    }
}

void EffectManager::shutdown(Framebuffer& /*fb*/) {
    monitors_.clear();
    effects_.clear();
    primary_ = nullptr;
    secondary_ = nullptr;
    scratch_.clear();
}

Effect* EffectManager::get_or_create(std::string_view name,
                                     const TextureManager& texman) {
    if (name.empty() || name == EFFECT_MAZE || name == EFFECT_NONE)
        return nullptr;

    for (auto& entry : effects_)
        if (entry.name == name)
            return entry.effect.get();

    std::unique_ptr<Effect> effect;
    if (name == EFFECT_PIPE)
        effect = std::make_unique<PipeEffect>();
    else if (name == EFFECT_FISH)
        effect = std::make_unique<fish::AquariumEffect>();
    else if (name == EFFECT_FLOWER)
        effect = std::make_unique<FlowerMagnifierEffect>(texman);
    else
        return nullptr;

    Effect* raw = effect.get();
    effects_.push_back({std::string(name), std::move(effect)});
    return raw;
}

void EffectManager::configure(std::string_view primary_content,
                              std::string_view secondary_content,
                              const TextureManager& texman) {
    // Drop any references first, then destroy the previous effect instances
    // before creating replacements. unique_ptr owns every effect, so this
    // frees their caches and state immediately with no leaks.
    primary_ = nullptr;
    secondary_ = nullptr;
    effects_.clear();
    scratch_.clear();
    scratch_.shrink_to_fit();

    primary_ = get_or_create(primary_content, texman);
    secondary_ = get_or_create(secondary_content, texman);
}

void EffectManager::update(float dt) {
    for (auto& entry : effects_)
        if (entry.effect)
            entry.effect->update(dt);
}

void EffectManager::render_effect(Effect& effect, Surface surface) {
    if (!surface.valid()) return;

    if (surface.stride == surface.width) {
        effect.render(surface.pixels, surface.width, surface.height);
        return;
    }

    scratch_.resize(static_cast<size_t>(surface.width) *
                    static_cast<size_t>(surface.height));
    effect.render(scratch_.data(), surface.width, surface.height);
    for (int y = 0; y < surface.height; ++y) {
        std::memcpy(surface.pixels +
                        static_cast<size_t>(y) * static_cast<size_t>(surface.stride),
                    scratch_.data() +
                        static_cast<size_t>(y) * static_cast<size_t>(surface.width),
                    static_cast<size_t>(surface.width) * sizeof(uint32_t));
    }
}

void EffectManager::render_primary(Framebuffer& fb) {
    if (!primary_) return;
    render_effect(*primary_, fb.primary_surface());
}

void EffectManager::render_secondary(Framebuffer& fb) {
    if (!secondary_) return;

    // Most multi-monitor rigs have at least one pair of identical panels.
    // Render once per distinct (width, height) and copy the finished frame
    // to any other monitor that matches, instead of re-running the effect.
    int last_w = -1, last_h = -1;
    const uint32_t* last_px = nullptr;
    int last_stride = 0;

    for (size_t i = 0; i < monitors_.size(); ++i) {
        Surface surface = fb.blackout_surface(static_cast<int>(i));
        if (!surface.valid()) continue;

        int w = monitors_[i].width;
        int h = monitors_[i].height;
        if (last_px && w == last_w && h == last_h) {
            int copy_w = std::min(surface.width, last_w);
            int copy_h = std::min(surface.height, last_h);
            for (int y = 0; y < copy_h; ++y) {
                std::memcpy(surface.pixels +
                                static_cast<size_t>(y) * static_cast<size_t>(surface.stride),
                            last_px + static_cast<size_t>(y) * static_cast<size_t>(last_stride),
                            static_cast<size_t>(copy_w) * sizeof(uint32_t));
            }
        } else {
            render_effect(*secondary_, surface);
        }

        last_px = surface.pixels;
        last_stride = surface.stride;
        last_w = surface.width;
        last_h = surface.height;
    }
}
