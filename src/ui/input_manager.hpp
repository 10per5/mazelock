#pragma once

#include <chrono>
#include <vector>

#include "ui/key_symbol.hpp"

struct KeyState {
    bool f1_pressed = false;
    bool up = false, down = false, left = false, right = false;
    bool w = false, a = false, s = false, d = false;
    bool tab = false;
    bool quit_requested = false;
    int f11_combo = 0;
    int f10_combo = 0;
};

struct KeyEvent {
    KeySymbol key = KEY_NONE;
    bool press = false;
};

// Normalised pointer coordinates in [0,1], button 0 = left, 1 = right,
// 2 = middle, -1 = motion only.
struct PointerEvent {
    float x = 0.0f;
    float y = 0.0f;
    int button = -1;
    bool press = false;
};

class InputManager {
public:
    void on_event(KeySymbol ks, bool press);
    void on_pointer_activity();
    void on_pointer_motion(float nx, float ny);
    void on_pointer_button(float nx, float ny, int button, bool press);

    const KeyState& state();
    bool consume_key_event(KeyEvent& out);
    bool consume_pointer_event(PointerEvent& out);
    bool consume_activity();
    bool consume_pointer_activity();

    void reset_state();
    void reset_f11_combo();
    void reset_f10_combo();

private:
    KeyState state_;
    std::vector<KeyEvent> key_events_;
    std::vector<PointerEvent> pointer_events_;
    bool activity_ = false;
    bool pointer_activity_ = false;
    float pointer_x_ = 0.5f;
    float pointer_y_ = 0.5f;
    std::chrono::steady_clock::time_point last_f11_time_;
    std::chrono::steady_clock::time_point last_f10_time_;
    int f11_combo_state_ = 0;
    int f10_combo_state_ = 0;
};
