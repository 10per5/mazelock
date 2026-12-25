#include "world.hpp"
#include "cfg/config.hpp"
#include "cfg/constants.hpp"
#include "game/singleton.hpp"
#include "terminal.hpp"

#include "player/player.hpp"
#include "algorithm/scheduler.hpp"
#include "entity/entity_thread.hpp"
#include "painter/drawer.hpp"
#include "graphics/framebuffer.hpp"
#include "painter/render_manager.hpp"
#include "graphics/texture_manager.hpp"
#include "algorithm/maze.hpp"
#include "graphics/raycaster.hpp"
#include "security/password_overlay.hpp"
#include "ui/game_keys.hpp"
#include "ui/heart_display.hpp"
#include "ui/key_symbol.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <random>
#include <string>
#include <string_view>

#include <unistd.h>

World::~World() {
    delete g_logger;
    g_logger = nullptr;
}

namespace {

enum class Content { none, maze, effect };

std::string trim_copy(std::string_view s) {
    size_t start = s.find_first_not_of(" \t\r\n");
    if (start == std::string_view::npos) return "";
    size_t end = s.find_last_not_of(" \t\r\n");
    return std::string(s.substr(start, end - start + 1));
}

std::string lower_copy(std::string_view s) {
    std::string out(s);
    std::transform(out.begin(), out.end(), out.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return out;
}

bool valid_effect_name(std::string_view name) {
    if (name == EFFECT_RANDOM || name == EFFECT_MAZE || name == EFFECT_NONE)
        return true;
    for (std::string_view fx : RANDOM_EFFECTS)
        if (name == fx)
            return true;
    return false;
}

bool apply_effect_spec(std::string_view raw, std::string& primary,
                       std::string& secondary) {
    std::string spec = trim_copy(raw);
    if (spec.empty()) return false;

    size_t comma = spec.find(',');
    std::string name = lower_copy(trim_copy(
        comma == std::string::npos ? spec : spec.substr(0, comma)));
    std::string target = lower_copy(trim_copy(
        comma == std::string::npos ? TARGET_ALL : std::string_view(spec).substr(comma + 1)));
    if (target.empty()) target.assign(TARGET_ALL);

    if (!valid_effect_name(name)) {
        g_logger->log("[CONFIG] unknown effect '%s' (see --help)", name.c_str());
        return false;
    }

    bool apply_primary = false;
    bool apply_secondary = false;
    if (target == TARGET_ALL || target == TARGET_BOTH) {
        apply_primary = true;
        apply_secondary = true;
    } else if (target == TARGET_PRIMARY) {
        apply_primary = true;
    } else if (target == TARGET_SECONDARY) {
        apply_secondary = true;
    } else {
        g_logger->log("[CONFIG] unknown effect target '%s' (see --help)",
                      target.c_str());
        return false;
    }

    if (apply_primary) primary = name;
    if (apply_secondary) secondary = name;
    return true;
}

Content content_from_name(const std::string& name) {
    if (name == EFFECT_MAZE) return Content::maze;
    if (name == EFFECT_NONE) return Content::none;
    return Content::effect;
}

std::string next_content(std::string_view current) {
    for (size_t i = 0; i < RANDOM_EFFECTS.size(); ++i) {
        if (current == RANDOM_EFFECTS[i])
            return std::string(RANDOM_EFFECTS[(i + 1) % RANDOM_EFFECTS.size()]);
    }
    return std::string(RANDOM_EFFECTS.front());
}

bool maze_handles_key(KeySymbol ks) {
    if (gamekeys::is_movement_key(ks)) return true;
    switch (ks) {
    case KEY_TAB:
    case KEY_F1:
    case KEY_F10:
    case KEY_F11:
    case KEY_F12:
        return true;
    default:
        return false;
    }
}

} // namespace

World::World(Config& cfg, int argc, char* argv[])
    : cfg_(cfg)
    , fb_(std::make_unique<Framebuffer>())
    , texman_(std::make_unique<TextureManager>())
    , maze_(std::make_unique<MazeGenerator>(cfg.maze_width(), cfg.maze_height()))
    , scheduler_(std::make_unique<Scheduler>())
    , entities_(std::make_unique<EntityThread>())
    , raycaster_(std::make_unique<Raycaster>())
    , pw_overlay_(std::make_unique<PasswordOverlay>())
    , player_(std::make_unique<Player>())
    , drawer_(std::make_unique<Drawer>()) {
    (void)argc; (void)argv;
    g_logger = cfg.debug_mode()
        ? static_cast<Logger*>(new DebugLogger)
        : static_cast<Logger*>(new NullLogger);
    fb_->blackout_other_windows(true);
    fx_mgr_.init(*fb_);

    texman_->init("textures");
    raycaster_->set_textures(*texman_);
    entities_->set_sprites(*texman_);
    entities_->init(*maze_);

    if (cfg.debug_mode()) {
        g_logger->debug("Maze: %dx%d  Start=(0,0)  Finish=(%d,%d)",
               maze_->width(), maze_->height(),
               maze_->width() - 1, maze_->height() - 1);
        maze_->print();
    }

    player_->init(*maze_, *entities_);

    renderer_ = std::make_unique<RenderManager>(*raycaster_, *entities_,
                                                  *drawer_, *maze_, *player_);
    hearts_ = std::make_unique<HeartDisplay>(*pw_overlay_, *texman_);
}



void World::run() {
    TerminalGuard tguard;

    auto last_time = std::chrono::high_resolution_clock::now();
    auto idle_start = last_time;
    auto screensaver_start = std::chrono::steady_clock::now();

    bool running = true;

    // Resolve per-display content. Default: one random effect on all displays.
    std::string primary_choice{DEFAULT_EFFECT};
    std::string secondary_choice{DEFAULT_EFFECT};
    for (const auto& spec : cfg_.effect_specs())
        apply_effect_spec(spec, primary_choice, secondary_choice);

    if (primary_choice == EFFECT_RANDOM || secondary_choice == EFFECT_RANDOM) {
        std::mt19937 effect_rng{std::random_device{}()};
        int choice = std::uniform_int_distribution<int>(
            0, static_cast<int>(RANDOM_EFFECTS.size()) - 1)(effect_rng);
        std::string_view picked = RANDOM_EFFECTS[static_cast<size_t>(choice)];
        if (primary_choice == EFFECT_RANDOM) primary_choice.assign(picked);
        if (secondary_choice == EFFECT_RANDOM) secondary_choice.assign(picked);
    }

    Content primary_content = content_from_name(primary_choice);
    Content secondary_content = content_from_name(secondary_choice);
    g_logger->debug("[CONFIG] primary display: %s, secondary displays: %s",
                    primary_choice.c_str(), secondary_choice.c_str());

    auto apply_content = [&]() {
        primary_content = content_from_name(primary_choice);
        secondary_content = content_from_name(secondary_choice);
        fx_mgr_.configure(
            primary_content == Content::effect ? primary_choice : "",
            secondary_content == Content::effect ? secondary_choice : "",
            *texman_);
    };

    auto cycle_content = [&]() {
        primary_choice = next_content(primary_choice);
        secondary_choice = next_content(secondary_choice);
        apply_content();
        g_logger->debug("[WORLD] F4 — primary: %s, secondary: %s",
                        primary_choice.c_str(), secondary_choice.c_str());
    };

    apply_content();

    while (running) {
        auto now = std::chrono::high_resolution_clock::now();
        float dt = std::chrono::duration<float>(now - last_time).count();
        last_time = now;

        // ---- Event polling ----
        if (!fb_->handle_events(input_mgr_)) break;

        // ---- Input routing / early exit ----
        // Keys/pointer bound by the current content belong to its game.
        // Unbound input dismisses the screensaver during the first 15 seconds
        // without asking for a password; after that it goes through the normal
        // lock/password flow.
        Effect* primary_fx = (primary_content == Content::effect)
                                 ? fx_mgr_.primary_effect()
                                 : nullptr;
        const float elapsed = std::chrono::duration<float>(
            std::chrono::steady_clock::now() - screensaver_start).count();
        constexpr float EARLY_EXIT_WINDOW = 15.0f;
        const bool early_window = elapsed < EARLY_EXIT_WINDOW;
        bool early_exit = false;

        {
            bool content_uses_pointer =
                state_machine_.state() != GameStateMachine::State::LOCKED &&
                primary_fx && primary_fx->wants_pointer();
            bool pointer_activity = input_mgr_.consume_pointer_activity();
            PointerEvent pev;
            while (input_mgr_.consume_pointer_event(pev)) {
                if (content_uses_pointer && pev.button >= 0)
                    primary_fx->on_pointer(pev.x, pev.y, pev.button, pev.press);
            }
            if (!content_uses_pointer && pointer_activity && early_window)
                early_exit = true;
        }

        if (!early_exit) {
            KeyEvent kev;
            while (input_mgr_.consume_key_event(kev)) {
                bool locked_state =
                    state_machine_.state() == GameStateMachine::State::LOCKED;
                if (!locked_state && kev.press && kev.key == KEY_F4) {
                    cycle_content();
                    primary_fx = (primary_content == Content::effect)
                                     ? fx_mgr_.primary_effect()
                                     : nullptr;
                    continue;
                }
                bool handled_effect = false;
                if (!locked_state && primary_content == Content::effect &&
                    primary_fx && primary_fx->handles_key(kev.key)) {
                    handled_effect = true;
                    primary_fx->on_key(kev.key, kev.press);
                }
                bool handled_maze = !locked_state &&
                                    primary_content == Content::maze &&
                                    maze_handles_key(kev.key);
                if (!kev.press) continue;
                if (handled_effect || handled_maze) continue;

                if (early_window) {
                    early_exit = true;
                    break;
                }

                auto st = state_machine_.state();
                if (st == GameStateMachine::State::RUNNING &&
                    ((kev.key >= KEY_SPACE && kev.key <= KEY_ASCII_TILDE) ||
                     kev.key == KEY_ESCAPE)) {
                    if (cfg_.no_password()) {
                        early_exit = true;
                        break;
                    }
                    state_machine_.lock();
                    lock_escape_cooldown_ = 30; // ~500ms at 60fps
                    pw_overlay_->activate();
                    if (kev.key != KEY_ESCAPE)
                        pw_overlay_->handle_key(kev.key);
                    player_->enable_autowalk();
                    idle_start = now;
                } else if (st == GameStateMachine::State::LOCKED) {
                    // Debounce Escape via frame cooldown — key repeat
                    // fires ~30ms apart, so ignore for ~500ms
                    if (kev.key != KEY_ESCAPE || lock_escape_cooldown_ <= 0)
                        pw_overlay_->handle_key(kev.key);
                    idle_start = now;
                }
            }
        }
        if (early_exit) {
            g_logger->debug("[WORLD] early exit after %.2fs due to unbound input",
                            elapsed);
            running = false;
            break;
        }

        // ---- F10/F11 combo handling ----
        if (state_machine_.state() != GameStateMachine::State::LOCKED &&
            primary_content == Content::maze) {
            const auto& keys = input_mgr_.state();

            if (keys.f10_combo >= 3) {
                god_mode_ = !god_mode_;
                player_->set_god_mode(god_mode_);
                input_mgr_.reset_f10_combo();
                g_logger->debug("[WORLD] god_mode=%d", god_mode_);
            }

            if (keys.f11_combo >= 3) {
                player_->pathfind_to_finish();
                input_mgr_.reset_f11_combo();
            }

            static bool f11_edge = false;
            if (keys.f11_combo == 1 && !f11_edge) {
                f11_edge = true;
                player_->enable_autowalk();
            } else if (keys.f11_combo == 0) {
                f11_edge = false;
            }
        }

        // ---- F1 — reset to start ----
        if (primary_content == Content::maze) {
            const auto& keys = input_mgr_.state();
            static bool f1_edge = false;
            if (keys.f1_pressed && !f1_edge) {
                f1_edge = true;
                player_->reset();
                entities_->init(*maze_);
                g_logger->debug("[WORLD] F1 — reset to start");
            } else if (!keys.f1_pressed) {
                f1_edge = false;
            }
        }

        // ---- Force quit (gated on --debug) ----
        if (input_mgr_.state().quit_requested && cfg_.debug_mode()) {
            running = false;
            break;
        }

        // ---- Screensaver effects update ----
        fx_mgr_.update(dt);

        // ---- LOCKED state update (password overlay) ----
        if (state_machine_.state() == GameStateMachine::State::LOCKED) {
            pw_overlay_->update(dt);

            if (pw_overlay_->exit_requested()) {
                running = false;
                break;
            }
            if (!pw_overlay_->active()) {
                state_machine_.unlock();
                input_mgr_.reset_state();
            }
        }

        // ---- FPS capping ----
        auto idle_sec = std::chrono::duration<float>(now - idle_start).count();
        bool deep_idle = (idle_sec > cfg_.deep_idle_time() &&
                          state_machine_.state() != GameStateMachine::State::LOCKED);
        float target_fps = deep_idle ? cfg_.idle_fps() : cfg_.target_fps();
        float frame_time = 1.0f / target_fps;
        if (dt < frame_time) {
            ::usleep(static_cast<useconds_t>((frame_time - dt) * 1'000'000));
            dt = frame_time;
        }

        // ---- Arrow key processing ----
        {
            const auto& keys = input_mgr_.state();

            static bool prev_up = false, prev_down = false;
            static bool prev_left = false, prev_right = false;

            if (state_machine_.state() != GameStateMachine::State::LOCKED &&
                primary_content == Content::maze) {
                bool k_up    = keys.up    || (gamekeys::wasd_enabled() && keys.w);
                bool k_down  = keys.down  || (gamekeys::wasd_enabled() && keys.s);
                bool k_left  = keys.left  || (gamekeys::wasd_enabled() && keys.a);
                bool k_right = keys.right || (gamekeys::wasd_enabled() && keys.d);

                bool edge_up    = k_up    && !prev_up;
                bool edge_down  = k_down  && !prev_down;
                bool edge_left  = k_left  && !prev_left;
                bool edge_right = k_right && !prev_right;

                if (edge_up)    player_->move_forward();
                if (edge_down)  player_->move_back();
                if (edge_left)  player_->turn_left();
                if (edge_right) player_->turn_right();

                int held = 0;
                if (k_up)        held = 1;
                else if (k_down) held = 2;
                else if (k_left) held = 3;
                else if (k_right)held = 4;
                player_->set_held_dir(held);

                player_->set_speed_mult(keys.tab ? 3.0f : 1.0f);
                prev_up = k_up;
                prev_down = k_down;
                prev_left = k_left;
                prev_right = k_right;
            } else {
                prev_up = false;
                prev_down = false;
                prev_left = false;
                prev_right = false;
            }
        }

        // ---- Game state / simulation update ----
        state_machine_.update(dt, *player_, *scheduler_);

        if (state_machine_.consume_regenerate_flag()) {
            maze_->regenerate();
            entities_->init(*maze_);
            player_->reset();
            pw_overlay_->reset_bad_attempts();
        }

        // ---- Rendering ----
        auto render_state = state_machine_.state();
        float wall_height = state_machine_.wall_height();
        bool locked = (render_state == GameStateMachine::State::LOCKED);
        size_t n_blackouts = fb_->num_blackouts();

        bool need_maze = (primary_content == Content::maze) ||
                         (secondary_content == Content::maze && n_blackouts > 0);
        if (need_maze)
            renderer_->prepare(wall_height);

        // Primary display: maze, effect, or black.
        {
            Surface surface = fb_->primary_surface();
            if (surface.valid()) {
                if (primary_content == Content::maze) {
                    renderer_->draw(surface, render_state, wall_height);
                } else if (primary_content == Content::effect) {
                    fx_mgr_.render_primary(*fb_);
                } else {
                    surface.clear(0xFF000000);
                }

                if (locked)
                    pw_overlay_->apply_overlay(surface.pixels, surface.width,
                                               surface.height, surface.stride);
                hearts_->draw(surface);
            }
            fb_->present();
        }

        // Secondary displays: maze, effect, or black, with password overlay.
        if (n_blackouts > 0) {
            if (secondary_content == Content::effect)
                fx_mgr_.render_secondary(*fb_);

            for (size_t i = 0; i < n_blackouts; ++i) {
                Surface surface = fb_->blackout_surface(static_cast<int>(i));
                if (!surface.valid()) continue;

                if (secondary_content == Content::maze) {
                    renderer_->draw(surface, render_state, wall_height);
                } else if (secondary_content == Content::none) {
                    surface.clear(0xFF000000);
                }

                if (locked)
                    pw_overlay_->apply_overlay(surface.pixels, surface.width,
                                               surface.height, surface.stride);
                fb_->present_blackout(static_cast<int>(i));
            }
        }

        if (lock_escape_cooldown_ > 0)
            --lock_escape_cooldown_;
    }

    fx_mgr_.shutdown(*fb_);
    fb_->blackout_other_windows(false);
}
