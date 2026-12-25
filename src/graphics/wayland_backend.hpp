#pragma once

#ifdef USE_WAYLAND

#include <cstddef>
#include <cstdint>
#include <memory>

class InputManager;

class WaylandBackend {
public:
    struct Impl;

    WaylandBackend();
    ~WaylandBackend();

    WaylandBackend(const WaylandBackend&) = delete;
    WaylandBackend& operator=(const WaylandBackend&) = delete;
    WaylandBackend(WaylandBackend&&) = delete;
    WaylandBackend& operator=(WaylandBackend&&) = delete;

    bool init(int& width, int& height, int& stride);
    uint8_t* pixels();
    void present();
    bool handle_events(InputManager& input);

    size_t num_blackouts() const;
    int blackout_width(int idx) const;
    int blackout_height(int idx) const;
    uint32_t* blackout_pixels(int idx);
    void blackout_other_windows(bool enable);
    void present_blackout(int idx);

    void cleanup();

private:
    std::unique_ptr<Impl> impl_;
};

#endif // USE_WAYLAND
