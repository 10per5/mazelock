#include "input_manager.hpp"

#include "ui/game_keys.hpp"

#include <algorithm>

void InputManager::on_event(KeySymbol ks, bool press) {
    if (press) {
        key_events_.push_back({ks, true});
        activity_ = true;
    } else {
        key_events_.push_back({ks, false});
    }

    switch (ks) {
    case KEY_F1:       state_.f1_pressed = press; break;
    case KEY_UP:       state_.up    = press; break;
    case KEY_DOWN:     state_.down  = press; break;
    case KEY_LEFT:     state_.left  = press; break;
    case KEY_RIGHT:    state_.right = press; break;
    case 'w': case 'W': state_.w = press; break;
    case 'a': case 'A': state_.a = press; break;
    case 's': case 'S': state_.s = press; break;
    case 'd': case 'D': state_.d = press; break;
    case KEY_TAB:      state_.tab = press; break;
    case KEY_F12:
        if (press) state_.quit_requested = true;
        break;
    case KEY_F11:
        if (press) {
            auto now = std::chrono::steady_clock::now();
            float elapsed = std::chrono::duration<float>(now - last_f11_time_).count();
            last_f11_time_ = now;
            if (elapsed < 0.5f && elapsed >= 0.0f)
                ++f11_combo_state_;
            else
                f11_combo_state_ = 1;
        }
        break;
    case KEY_F10:
        if (press) {
            auto now = std::chrono::steady_clock::now();
            float elapsed = std::chrono::duration<float>(now - last_f10_time_).count();
            last_f10_time_ = now;
            if (elapsed < 0.5f && elapsed >= 0.0f)
                ++f10_combo_state_;
            else
                f10_combo_state_ = 1;
        }
        break;
    default: break;
    }
}

void InputManager::on_pointer_activity() {
    activity_ = true;
    pointer_activity_ = true;
}

void InputManager::on_pointer_motion(float nx, float ny) {
    pointer_x_ = std::clamp(nx, 0.0f, 1.0f);
    pointer_y_ = std::clamp(ny, 0.0f, 1.0f);
    on_pointer_activity();
}

void InputManager::on_pointer_button(float nx, float ny, int button, bool press) {
    pointer_x_ = std::clamp(nx, 0.0f, 1.0f);
    pointer_y_ = std::clamp(ny, 0.0f, 1.0f);
    pointer_events_.push_back({pointer_x_, pointer_y_, button, press});
    if (press) on_pointer_activity();
}

const KeyState& InputManager::state() {
    auto now = std::chrono::steady_clock::now();
    float elapsed = std::chrono::duration<float>(now - last_f11_time_).count();
    if (elapsed >= 0.5f && f11_combo_state_ > 0)
        f11_combo_state_ = 0;
    state_.f11_combo = f11_combo_state_;
    elapsed = std::chrono::duration<float>(now - last_f10_time_).count();
    if (elapsed >= 0.5f && f10_combo_state_ > 0)
        f10_combo_state_ = 0;
    state_.f10_combo = f10_combo_state_;
    return state_;
}

bool InputManager::consume_key_event(KeyEvent& out) {
    if (key_events_.empty()) return false;
    out = key_events_.front();
    key_events_.erase(key_events_.begin());
    return true;
}

bool InputManager::consume_pointer_event(PointerEvent& out) {
    if (pointer_events_.empty()) return false;
    out = pointer_events_.front();
    pointer_events_.erase(pointer_events_.begin());
    return true;
}

bool InputManager::consume_activity() {
    bool had_activity = activity_;
    activity_ = false;
    return had_activity;
}

bool InputManager::consume_pointer_activity() {
    bool had_activity = pointer_activity_;
    pointer_activity_ = false;
    return had_activity;
}

void InputManager::reset_state() {
    state_ = KeyState{};
    key_events_.clear();
    pointer_events_.clear();
    f11_combo_state_ = 0;
    f10_combo_state_ = 0;
}

void InputManager::reset_f11_combo() {
    f11_combo_state_ = 0;
    state_.f11_combo = 0;
}

void InputManager::reset_f10_combo() {
    f10_combo_state_ = 0;
    state_.f10_combo = 0;
}
