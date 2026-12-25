#pragma once

#include <cstdint>

#include "ui/key_symbol.hpp"

class Effect {
public:
    virtual ~Effect() = default;

    virtual void update(float dt) = 0;
    virtual void render(uint32_t* buffer, int width, int height) = 0;
    virtual const char* name() const = 0;

    // Input hooks. Effects that accept a key or pointer input advertise it so
    // the host loop knows which events belong to the interactive game and
    // which ones should still dismiss/lock the screensaver.
    virtual bool handles_key(KeySymbol /*ks*/) const { return false; }
    virtual void on_key(KeySymbol /*ks*/, bool /*press*/) {}
    virtual bool wants_pointer() const { return false; }
    virtual void on_pointer(float /*nx*/, float /*ny*/, int /*button*/,
                            bool /*press*/) {}
};
