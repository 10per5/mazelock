#pragma once

#include <chrono>
#include <vector>

#include "ui/key_symbol.hpp"

struct KeyState {
    bool f1_pressed = false;
    bool up = false, down = false, left = false, right = false;
    bool tab = false;
    bool quit_requested = false;
    int f11_combo = 0;
    int f10_combo = 0;
};

class InputManager {
public:
    void on_event(KeySymbol ks, bool press);
    void on_pointer_activity();

    const KeyState& state();
    KeySymbol consume_press();
    bool consume_activity();

    void reset_state();
    void reset_f11_combo();
    void reset_f10_combo();

private:
    KeyState state_;
    std::vector<KeySymbol> press_queue_;
    bool activity_ = false;
    std::chrono::steady_clock::time_point last_f11_time_;
    std::chrono::steady_clock::time_point last_f10_time_;
    int f11_combo_state_ = 0;
    int f10_combo_state_ = 0;
};
