#include "wayland_backend.hpp"

#ifdef USE_WAYLAND

#include "game/singleton.hpp"
#include "protocol/xdg-shell-client-protocol.h"
#include "ui/input_manager.hpp"
#include "ui/key_symbol.hpp"

#include <wayland-client.h>
#include <xkbcommon/xkbcommon.h>

#include <algorithm>
#include <array>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <poll.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

// ---------------------------------------------------------------------------
// Wayland implementation state
// ---------------------------------------------------------------------------

struct WaylandBackend::Impl {
    struct Output {
        wl_output* proxy = nullptr;
        uint32_t global_name = 0;
        int width = 0;
        int height = 0;
        int transform = 0;
    };

    struct ShmBuffer {
        wl_buffer* buffer = nullptr;
        uint8_t* data = nullptr;
        size_t size = 0;
        int width = 0;
        int height = 0;
        int stride = 0;
        bool busy = false;
    };

    struct WlWindow {
        Impl* owner = nullptr;
        bool is_main = false;
        bool visible = false;
        bool configured = false;
        int pending_width = 0;
        int pending_height = 0;

        wl_surface* surface = nullptr;
        xdg_surface* xdg_surf = nullptr;
        xdg_toplevel* toplevel = nullptr;
        Output* output = nullptr;

        // Stable CPU framebuffer. Framebuffer::mapped_ points at this data.
        std::vector<uint8_t> pixels;
        int width = 0;
        int height = 0;
        int stride = 0;

        std::array<ShmBuffer, 3> buffers{};
        size_t next_buffer = 0;
    };

    wl_display* display = nullptr;
    wl_registry* registry = nullptr;
    wl_compositor* compositor = nullptr;
    wl_shm* shm = nullptr;
    xdg_wm_base* wm_base = nullptr;
    wl_seat* seat = nullptr;
    wl_keyboard* keyboard = nullptr;
    wl_pointer* pointer = nullptr;

    wl_surface* pointer_focus = nullptr;
    float pointer_nx = 0.5f;
    float pointer_ny = 0.5f;

    xkb_context* xkb_ctx = nullptr;
    xkb_keymap* keymap = nullptr;
    xkb_state* state = nullptr;

    InputManager* input = nullptr;
    bool close_requested = false;
    unsigned shm_counter = 0;

    std::vector<std::unique_ptr<Output>> outputs;
    std::unique_ptr<WlWindow> main_window;
    std::vector<std::unique_ptr<WlWindow>> blackout_windows;

    bool init(int& width, int& height, int& stride);
    void cleanup();

    std::unique_ptr<WlWindow> create_window(Output* output, bool is_main);
    bool setup_window_buffers(WlWindow& win);
    bool create_shm_buffer(ShmBuffer& sb, int width, int height, int stride);
    int create_shm_fd(size_t size);
    void present_window(WlWindow& win);
    void destroy_window(WlWindow& win);
    void reset_keyboard_state();

    static void on_registry_global(void* data, wl_registry* reg,
                                   uint32_t name, const char* iface,
                                   uint32_t version);
    static void on_registry_remove(void* data, wl_registry* reg, uint32_t name);

    static void on_wm_base_ping(void* data, xdg_wm_base* wm_base, uint32_t serial);

    static void on_output_geometry(void* data, wl_output* output,
                                   int32_t x, int32_t y,
                                   int32_t physical_width, int32_t physical_height,
                                   int32_t subpixel, const char* make,
                                   const char* model, int32_t transform);
    static void on_output_mode(void* data, wl_output* output, uint32_t flags,
                               int32_t width, int32_t height, int32_t refresh);

    static void on_seat_capabilities(void* data, wl_seat* seat, uint32_t caps);

    static void on_keyboard_keymap(void* data, wl_keyboard* kb,
                                   uint32_t format, int32_t fd, uint32_t size);
    static void on_keyboard_enter(void* data, wl_keyboard* kb, uint32_t serial,
                                  wl_surface* surface, wl_array* keys);
    static void on_keyboard_leave(void* data, wl_keyboard* kb, uint32_t serial,
                                  wl_surface* surface);
    static void on_keyboard_key(void* data, wl_keyboard* kb, uint32_t serial,
                                uint32_t time, uint32_t key, uint32_t state);
    static void on_keyboard_modifiers(void* data, wl_keyboard* kb,
                                      uint32_t serial, uint32_t mods_depressed,
                                      uint32_t mods_latched, uint32_t mods_locked,
                                      uint32_t group);

    static void on_pointer_enter(void* data, wl_pointer* pointer, uint32_t serial,
                                 wl_surface* surface, wl_fixed_t sx, wl_fixed_t sy);
    static void on_pointer_leave(void* data, wl_pointer* pointer, uint32_t serial,
                                 wl_surface* surface);
    static void on_pointer_motion(void* data, wl_pointer* pointer, uint32_t time,
                                  wl_fixed_t sx, wl_fixed_t sy);
    static void on_pointer_button(void* data, wl_pointer* pointer, uint32_t serial,
                                  uint32_t time, uint32_t button, uint32_t state);
    static void on_pointer_axis(void* data, wl_pointer* pointer, uint32_t time,
                                uint32_t axis, wl_fixed_t value);

    static void on_xdg_surface_configure(void* data, xdg_surface* surface,
                                         uint32_t serial);
    static void on_xdg_toplevel_configure(void* data, xdg_toplevel* toplevel,
                                          int32_t width, int32_t height,
                                          wl_array* states);
    static void on_xdg_toplevel_close(void* data, xdg_toplevel* toplevel);

    static void on_buffer_release(void* data, wl_buffer* buffer);
};

// ---------------------------------------------------------------------------
// Listener tables
// ---------------------------------------------------------------------------

static const wl_registry_listener k_registry_listener = [] {
    wl_registry_listener l{};
    l.global        = &WaylandBackend::Impl::on_registry_global;
    l.global_remove = &WaylandBackend::Impl::on_registry_remove;
    return l;
}();

static const xdg_wm_base_listener k_xdg_wm_base_listener = [] {
    xdg_wm_base_listener l{};
    l.ping = &WaylandBackend::Impl::on_wm_base_ping;
    return l;
}();

static const wl_output_listener k_output_listener = [] {
    wl_output_listener l{};
    l.geometry = &WaylandBackend::Impl::on_output_geometry;
    l.mode     = &WaylandBackend::Impl::on_output_mode;
    return l;
}();

static const wl_seat_listener k_seat_listener = [] {
    wl_seat_listener l{};
    l.capabilities = &WaylandBackend::Impl::on_seat_capabilities;
    return l;
}();

static const wl_keyboard_listener k_keyboard_listener = [] {
    wl_keyboard_listener l{};
    l.keymap    = &WaylandBackend::Impl::on_keyboard_keymap;
    l.enter     = &WaylandBackend::Impl::on_keyboard_enter;
    l.leave     = &WaylandBackend::Impl::on_keyboard_leave;
    l.key       = &WaylandBackend::Impl::on_keyboard_key;
    l.modifiers = &WaylandBackend::Impl::on_keyboard_modifiers;
    return l;
}();

static const wl_pointer_listener k_pointer_listener = [] {
    wl_pointer_listener l{};
    l.enter  = &WaylandBackend::Impl::on_pointer_enter;
    l.leave  = &WaylandBackend::Impl::on_pointer_leave;
    l.motion = &WaylandBackend::Impl::on_pointer_motion;
    l.button = &WaylandBackend::Impl::on_pointer_button;
    l.axis   = &WaylandBackend::Impl::on_pointer_axis;
    return l;
}();

static const xdg_surface_listener k_xdg_surface_listener = [] {
    xdg_surface_listener l{};
    l.configure = &WaylandBackend::Impl::on_xdg_surface_configure;
    return l;
}();

static const xdg_toplevel_listener k_xdg_toplevel_listener = [] {
    xdg_toplevel_listener l{};
    l.configure = &WaylandBackend::Impl::on_xdg_toplevel_configure;
    l.close     = &WaylandBackend::Impl::on_xdg_toplevel_close;
    return l;
}();

static const wl_buffer_listener k_buffer_listener = [] {
    wl_buffer_listener l{};
    l.release = &WaylandBackend::Impl::on_buffer_release;
    return l;
}();

// ---------------------------------------------------------------------------
// Registry / compositor callbacks
// ---------------------------------------------------------------------------

void WaylandBackend::Impl::on_registry_global(void* data, wl_registry* reg,
                                               uint32_t name, const char* iface,
                                               uint32_t version) {
    auto* self = static_cast<Impl*>(data);
    (void)version;

    if (std::strcmp(iface, wl_compositor_interface.name) == 0) {
        self->compositor = static_cast<wl_compositor*>(
            wl_registry_bind(reg, name, &wl_compositor_interface, 1));
    } else if (std::strcmp(iface, wl_shm_interface.name) == 0) {
        self->shm = static_cast<wl_shm*>(
            wl_registry_bind(reg, name, &wl_shm_interface, 1));
    } else if (std::strcmp(iface, xdg_wm_base_interface.name) == 0) {
        self->wm_base = static_cast<xdg_wm_base*>(
            wl_registry_bind(reg, name, &xdg_wm_base_interface, 1));
        xdg_wm_base_add_listener(self->wm_base, &k_xdg_wm_base_listener, self);
    } else if (std::strcmp(iface, wl_seat_interface.name) == 0) {
        if (!self->seat) {
            self->seat = static_cast<wl_seat*>(
                wl_registry_bind(reg, name, &wl_seat_interface, 1));
            wl_seat_add_listener(self->seat, &k_seat_listener, self);
        }
    } else if (std::strcmp(iface, wl_output_interface.name) == 0) {
        auto out = std::make_unique<Output>();
        out->global_name = name;
        out->proxy = static_cast<wl_output*>(
            wl_registry_bind(reg, name, &wl_output_interface, 1));
        wl_output_add_listener(out->proxy, &k_output_listener, out.get());
        self->outputs.push_back(std::move(out));
    }
}

void WaylandBackend::Impl::on_registry_remove(void* /*data*/, wl_registry* /*reg*/,
                                               uint32_t /*name*/) {
    // Output hotplug is best-effort; existing windows remain valid until cleanup.
}

void WaylandBackend::Impl::on_wm_base_ping(void* /*data*/, xdg_wm_base* wm_base,
                                            uint32_t serial) {
    xdg_wm_base_pong(wm_base, serial);
}

// ---------------------------------------------------------------------------
// wl_output
// ---------------------------------------------------------------------------

void WaylandBackend::Impl::on_output_geometry(void* data, wl_output* /*output*/,
                                               int32_t /*x*/, int32_t /*y*/,
                                               int32_t /*physical_width*/,
                                               int32_t /*physical_height*/,
                                               int32_t /*subpixel*/,
                                               const char* /*make*/,
                                               const char* /*model*/,
                                               int32_t transform) {
    static_cast<Output*>(data)->transform = transform;
}

void WaylandBackend::Impl::on_output_mode(void* data, wl_output* /*output*/,
                                          uint32_t flags, int32_t width,
                                          int32_t height, int32_t /*refresh*/) {
    auto* out = static_cast<Output*>(data);
    if (width <= 0 || height <= 0) return;
    if ((flags & WL_OUTPUT_MODE_CURRENT) || out->width == 0) {
        out->width = width;
        out->height = height;
    }
}

// ---------------------------------------------------------------------------
// wl_seat / input
// ---------------------------------------------------------------------------

void WaylandBackend::Impl::on_seat_capabilities(void* data, wl_seat* seat,
                                                 uint32_t caps) {
    auto* self = static_cast<Impl*>(data);

    if ((caps & WL_SEAT_CAPABILITY_KEYBOARD) && !self->keyboard) {
        self->keyboard = wl_seat_get_keyboard(seat);
        wl_keyboard_add_listener(self->keyboard, &k_keyboard_listener, self);
    } else if (!(caps & WL_SEAT_CAPABILITY_KEYBOARD) && self->keyboard) {
        wl_keyboard_destroy(self->keyboard);
        self->keyboard = nullptr;
        self->reset_keyboard_state();
    }

    if ((caps & WL_SEAT_CAPABILITY_POINTER) && !self->pointer) {
        self->pointer = wl_seat_get_pointer(seat);
        wl_pointer_add_listener(self->pointer, &k_pointer_listener, self);
    } else if (!(caps & WL_SEAT_CAPABILITY_POINTER) && self->pointer) {
        wl_pointer_destroy(self->pointer);
        self->pointer = nullptr;
    }
}

void WaylandBackend::Impl::reset_keyboard_state() {
    if (state) {
        xkb_state_unref(state);
        state = nullptr;
    }
    if (keymap) {
        xkb_keymap_unref(keymap);
        keymap = nullptr;
    }
}

void WaylandBackend::Impl::on_keyboard_keymap(void* data, wl_keyboard* /*kb*/,
                                              uint32_t format, int32_t fd,
                                              uint32_t size) {
    auto* self = static_cast<Impl*>(data);

    if (format != WL_KEYBOARD_KEYMAP_FORMAT_XKB_V1 || size == 0) {
        ::close(fd);
        return;
    }

    void* map = ::mmap(nullptr, size, PROT_READ, MAP_PRIVATE, fd, 0);
    ::close(fd);
    if (map == MAP_FAILED) {
        if (g_logger) g_logger->log("[WL] failed to mmap keymap: %s", std::strerror(errno));
        return;
    }

    xkb_keymap* keymap = xkb_keymap_new_from_string(
        self->xkb_ctx, static_cast<const char*>(map),
        XKB_KEYMAP_FORMAT_TEXT_V1, XKB_KEYMAP_COMPILE_NO_FLAGS);
    ::munmap(map, size);
    if (!keymap) {
        if (g_logger) g_logger->log("[WL] failed to compile keymap");
        return;
    }

    xkb_state* state = xkb_state_new(keymap);
    if (!state) {
        xkb_keymap_unref(keymap);
        if (g_logger) g_logger->log("[WL] failed to create xkb state");
        return;
    }

    self->reset_keyboard_state();
    self->keymap = keymap;
    self->state = state;
}

void WaylandBackend::Impl::on_keyboard_enter(void* /*data*/, wl_keyboard* /*kb*/,
                                             uint32_t /*serial*/,
                                             wl_surface* /*surface*/,
                                             wl_array* /*keys*/) {
}

void WaylandBackend::Impl::on_keyboard_leave(void* data, wl_keyboard* /*kb*/,
                                             uint32_t /*serial*/,
                                             wl_surface* /*surface*/) {
    auto* self = static_cast<Impl*>(data);
    if (self->input)
        self->input->reset_state();
}

void WaylandBackend::Impl::on_keyboard_key(void* data, wl_keyboard* /*kb*/,
                                           uint32_t /*serial*/, uint32_t /*time*/,
                                           uint32_t key, uint32_t state) {
    auto* self = static_cast<Impl*>(data);
    if (!self->state || !self->input) return;

    // Wayland key codes are evdev codes; XKB expects an 8-code offset.
    xkb_keysym_t sym = xkb_state_key_get_one_sym(self->state, key + 8);
    if (sym == XKB_KEY_NoSymbol) return;

    bool press = (state == WL_KEYBOARD_KEY_STATE_PRESSED);
    self->input->on_event(static_cast<KeySymbol>(sym), press);
}

void WaylandBackend::Impl::on_keyboard_modifiers(
    void* data, wl_keyboard* /*kb*/, uint32_t /*serial*/, uint32_t mods_depressed,
    uint32_t mods_latched, uint32_t mods_locked, uint32_t group) {
    auto* self = static_cast<Impl*>(data);
    if (!self->state) return;
    xkb_state_update_mask(self->state, mods_depressed, mods_latched,
                          mods_locked, 0, 0, group);
}

void WaylandBackend::Impl::on_pointer_enter(void* data, wl_pointer* /*pointer*/,
                                            uint32_t /*serial*/,
                                            wl_surface* surface,
                                            wl_fixed_t sx,
                                            wl_fixed_t sy) {
    auto* self = static_cast<Impl*>(data);
    self->pointer_focus = surface;
    if (self->main_window && surface == self->main_window->surface &&
        self->main_window->width > 0 && self->main_window->height > 0) {
        self->pointer_nx = std::clamp(
            static_cast<float>(wl_fixed_to_double(sx)) /
                static_cast<float>(self->main_window->width),
            0.0f, 1.0f);
        self->pointer_ny = std::clamp(
            static_cast<float>(wl_fixed_to_double(sy)) /
                static_cast<float>(self->main_window->height),
            0.0f, 1.0f);
    }
}

void WaylandBackend::Impl::on_pointer_leave(void* data, wl_pointer* /*pointer*/,
                                            uint32_t /*serial*/,
                                            wl_surface* /*surface*/) {
    auto* self = static_cast<Impl*>(data);
    self->pointer_focus = nullptr;
}

void WaylandBackend::Impl::on_pointer_motion(void* data, wl_pointer* /*pointer*/,
                                             uint32_t /*time*/, wl_fixed_t sx,
                                             wl_fixed_t sy) {
    auto* self = static_cast<Impl*>(data);
    if (!self->input) return;
    if (self->main_window &&
        self->pointer_focus == self->main_window->surface &&
        self->main_window->width > 0 && self->main_window->height > 0) {
        self->pointer_nx = std::clamp(
            static_cast<float>(wl_fixed_to_double(sx)) /
                static_cast<float>(self->main_window->width),
            0.0f, 1.0f);
        self->pointer_ny = std::clamp(
            static_cast<float>(wl_fixed_to_double(sy)) /
                static_cast<float>(self->main_window->height),
            0.0f, 1.0f);
        self->input->on_pointer_motion(self->pointer_nx, self->pointer_ny);
    } else {
        self->input->on_pointer_activity();
    }
}

void WaylandBackend::Impl::on_pointer_button(void* data, wl_pointer* /*pointer*/,
                                             uint32_t /*serial*/, uint32_t /*time*/,
                                             uint32_t button, uint32_t state) {
    auto* self = static_cast<Impl*>(data);
    if (!self->input) return;
    bool press = state == WL_POINTER_BUTTON_STATE_PRESSED;
    int btn = -1;
    if (button == 0x110u) btn = 0;      // BTN_LEFT
    else if (button == 0x111u) btn = 1; // BTN_RIGHT
    else if (button == 0x112u) btn = 2; // BTN_MIDDLE
    if (self->main_window &&
        self->pointer_focus == self->main_window->surface) {
        self->input->on_pointer_button(self->pointer_nx, self->pointer_ny,
                                       btn, press);
    } else if (press) {
        self->input->on_pointer_activity();
    }
}

void WaylandBackend::Impl::on_pointer_axis(void* data, wl_pointer* /*pointer*/,
                                           uint32_t /*time*/, uint32_t /*axis*/,
                                           wl_fixed_t /*value*/) {
    auto* self = static_cast<Impl*>(data);
    if (self->input)
        self->input->on_pointer_activity();
}

// ---------------------------------------------------------------------------
// xdg_shell
// ---------------------------------------------------------------------------

void WaylandBackend::Impl::on_xdg_surface_configure(void* data,
                                                     xdg_surface* surface,
                                                     uint32_t serial) {
    auto* win = static_cast<WlWindow*>(data);
    xdg_surface_ack_configure(surface, serial);
    win->configured = true;
}

void WaylandBackend::Impl::on_xdg_toplevel_configure(
    void* data, xdg_toplevel* /*toplevel*/, int32_t width, int32_t height,
    wl_array* /*states*/) {
    auto* win = static_cast<WlWindow*>(data);
    if (width > 0 && height > 0) {
        win->pending_width = width;
        win->pending_height = height;
    }
}

void WaylandBackend::Impl::on_xdg_toplevel_close(void* data,
                                                  xdg_toplevel* /*toplevel*/) {
    auto* win = static_cast<WlWindow*>(data);
    if (win->owner)
        win->owner->close_requested = true;
}

void WaylandBackend::Impl::on_buffer_release(void* data, wl_buffer* /*buffer*/) {
    static_cast<ShmBuffer*>(data)->busy = false;
}

// ---------------------------------------------------------------------------
// Window creation and shm buffers
// ---------------------------------------------------------------------------

std::unique_ptr<WaylandBackend::Impl::WlWindow>
WaylandBackend::Impl::create_window(Output* output, bool is_main) {
    auto win = std::make_unique<WlWindow>();
    win->owner = this;
    win->is_main = is_main;
    win->visible = is_main;
    win->output = output;

    win->surface = wl_compositor_create_surface(compositor);
    if (!win->surface) return nullptr;

    win->xdg_surf = xdg_wm_base_get_xdg_surface(wm_base, win->surface);
    if (!win->xdg_surf) {
        wl_surface_destroy(win->surface);
        win->surface = nullptr;
        return nullptr;
    }
    xdg_surface_add_listener(win->xdg_surf, &k_xdg_surface_listener, win.get());

    win->toplevel = xdg_surface_get_toplevel(win->xdg_surf);
    if (!win->toplevel) {
        xdg_surface_destroy(win->xdg_surf);
        wl_surface_destroy(win->surface);
        win->xdg_surf = nullptr;
        win->surface = nullptr;
        return nullptr;
    }
    xdg_toplevel_add_listener(win->toplevel, &k_xdg_toplevel_listener, win.get());
    xdg_toplevel_set_title(win->toplevel, "mazelock");
    xdg_toplevel_set_app_id(win->toplevel, "mazelock");
    if (output && output->proxy)
        xdg_toplevel_set_fullscreen(win->toplevel, output->proxy);

    // Triggers the initial configure handshake.
    wl_surface_commit(win->surface);
    return win;
}

int WaylandBackend::Impl::create_shm_fd(size_t size) {
    char name[64];
    std::snprintf(name, sizeof(name), "/mazelock-%d-%u",
                  static_cast<int>(::getpid()), ++shm_counter);
    int fd = ::shm_open(name, O_RDWR | O_CREAT | O_EXCL, 0600);
    if (fd < 0) return -1;
    ::shm_unlink(name);
    if (::ftruncate(fd, static_cast<off_t>(size)) < 0) {
        ::close(fd);
        return -1;
    }
    return fd;
}

bool WaylandBackend::Impl::create_shm_buffer(ShmBuffer& sb, int width,
                                             int height, int stride) {
    size_t size = static_cast<size_t>(stride) * static_cast<size_t>(height);
    if (size == 0) return false;

    int fd = create_shm_fd(size);
    if (fd < 0) {
        if (g_logger) g_logger->log("[WL] shm_open/ftruncate failed: %s", std::strerror(errno));
        return false;
    }

    void* data = ::mmap(nullptr, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (data == MAP_FAILED) {
        if (g_logger) g_logger->log("[WL] shm mmap failed: %s", std::strerror(errno));
        ::close(fd);
        return false;
    }

    wl_shm_pool* pool = wl_shm_create_pool(shm, fd, static_cast<int32_t>(size));
    if (!pool) {
        ::munmap(data, size);
        ::close(fd);
        return false;
    }

    sb.buffer = wl_shm_pool_create_buffer(
        pool, 0, width, height, stride, WL_SHM_FORMAT_ARGB8888);
    wl_shm_pool_destroy(pool);
    ::close(fd);

    if (!sb.buffer) {
        ::munmap(data, size);
        return false;
    }

    sb.data = static_cast<uint8_t*>(data);
    sb.size = size;
    sb.width = width;
    sb.height = height;
    sb.stride = stride;
    sb.busy = false;
    wl_buffer_add_listener(sb.buffer, &k_buffer_listener, &sb);
    return true;
}

bool WaylandBackend::Impl::setup_window_buffers(WlWindow& win) {
    int w = win.pending_width;
    int h = win.pending_height;

    if (w <= 0 || h <= 0) {
        if (!win.output) return false;
        w = win.output->width;
        h = win.output->height;
        int t = win.output->transform;
        if (t == WL_OUTPUT_TRANSFORM_90 || t == WL_OUTPUT_TRANSFORM_270 ||
            t == WL_OUTPUT_TRANSFORM_FLIPPED_90 ||
            t == WL_OUTPUT_TRANSFORM_FLIPPED_270) {
            std::swap(w, h);
        }
    }
    if (w <= 0 || h <= 0) return false;

    int stride = w * 4;
    size_t size = static_cast<size_t>(stride) * static_cast<size_t>(h);
    win.pixels.resize(size);
    auto* pixels = reinterpret_cast<uint32_t*>(win.pixels.data());
    std::fill(pixels, pixels + size / 4, 0xFF000000u);
    win.width = w;
    win.height = h;
    win.stride = stride;

    for (auto& sb : win.buffers) {
        if (!create_shm_buffer(sb, w, h, stride)) return false;
    }
    return true;
}

void WaylandBackend::Impl::present_window(WlWindow& win) {
    if (!win.surface || win.width <= 0 || win.height <= 0) return;

    ShmBuffer* sb = nullptr;
    for (size_t i = 0; i < win.buffers.size(); ++i) {
        size_t idx = (win.next_buffer + i) % win.buffers.size();
        auto& candidate = win.buffers[idx];
        if (candidate.buffer && !candidate.busy) {
            sb = &candidate;
            win.next_buffer = (idx + 1) % win.buffers.size();
            break;
        }
    }
    if (!sb) return; // compositor still owns every buffer; try again next frame

    if (win.stride == sb->stride && win.pixels.size() >= sb->size) {
        std::memcpy(sb->data, win.pixels.data(), sb->size);
    } else {
        int copy_stride = std::min(win.stride, sb->stride);
        int copy_h = std::min(win.height, sb->height);
        for (int y = 0; y < copy_h; ++y) {
            std::memcpy(sb->data + static_cast<size_t>(y) * sb->stride,
                        win.pixels.data() + static_cast<size_t>(y) * win.stride,
                        static_cast<size_t>(copy_stride));
        }
    }

    sb->busy = true;
    wl_surface_attach(win.surface, sb->buffer, 0, 0);
    wl_surface_damage(win.surface, 0, 0, win.width, win.height);
    wl_surface_commit(win.surface);
}

void WaylandBackend::Impl::destroy_window(WlWindow& win) {
    if (win.toplevel) {
        xdg_toplevel_destroy(win.toplevel);
        win.toplevel = nullptr;
    }
    if (win.xdg_surf) {
        xdg_surface_destroy(win.xdg_surf);
        win.xdg_surf = nullptr;
    }
    if (win.surface) {
        wl_surface_destroy(win.surface);
        win.surface = nullptr;
    }
    for (auto& sb : win.buffers) {
        if (sb.buffer) {
            wl_buffer_destroy(sb.buffer);
            sb.buffer = nullptr;
        }
        if (sb.data) {
            ::munmap(sb.data, sb.size);
            sb.data = nullptr;
        }
        sb.busy = false;
    }
    win.pixels.clear();
}

// ---------------------------------------------------------------------------
// Init / cleanup
// ---------------------------------------------------------------------------

bool WaylandBackend::Impl::init(int& out_width, int& out_height,
                                int& out_stride) {
    display = wl_display_connect(nullptr);
    if (!display) return false;

    xkb_ctx = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
    if (!xkb_ctx) {
        cleanup();
        return false;
    }

    registry = wl_display_get_registry(display);
    if (!registry) {
        cleanup();
        return false;
    }
    wl_registry_add_listener(registry, &k_registry_listener, this);

    // Roundtrip 1: announce globals. Roundtrip 2: output modes + seat caps.
    // Roundtrip 3: keyboard keymap.
    if (wl_display_roundtrip(display) < 0 ||
        wl_display_roundtrip(display) < 0 ||
        wl_display_roundtrip(display) < 0) {
        cleanup();
        return false;
    }

    if (!compositor || !shm || !wm_base) {
        if (g_logger) g_logger->log("[WL] missing required globals (compositor/shm/xdg_wm_base)");
        cleanup();
        return false;
    }

    Output* primary = nullptr;
    for (auto& out : outputs) {
        if (out->width > 0 && out->height > 0) {
            primary = out.get();
            break;
        }
    }
    if (!primary) {
        if (g_logger) g_logger->log("[WL] no output with a valid mode");
        cleanup();
        return false;
    }

    main_window = create_window(primary, true);
    if (!main_window) {
        cleanup();
        return false;
    }

    for (auto& out : outputs) {
        if (out.get() == primary) continue;
        if (out->width <= 0 || out->height <= 0) continue;
        auto win = create_window(out.get(), false);
        if (win) blackout_windows.push_back(std::move(win));
    }

    // Wait for initial xdg_surface configure events for every window.
    if (wl_display_roundtrip(display) < 0) {
        cleanup();
        return false;
    }
    for (int attempt = 0; attempt < 5; ++attempt) {
        bool all_configured = main_window && main_window->configured;
        for (auto& win : blackout_windows) {
            if (!win->configured) all_configured = false;
        }
        if (all_configured) break;
        if (wl_display_roundtrip(display) < 0) {
            cleanup();
            return false;
        }
    }
    if (!main_window || !main_window->configured) {
        cleanup();
        return false;
    }
    for (auto& win : blackout_windows) {
        if (!win->configured) {
            cleanup();
            return false;
        }
    }

    if (!setup_window_buffers(*main_window)) {
        cleanup();
        return false;
    }
    for (auto& win : blackout_windows) {
        if (!setup_window_buffers(*win)) {
            cleanup();
            return false;
        }
    }

    // Map the main window; blackout windows stay hidden until enabled.
    present_window(*main_window);
    wl_display_flush(display);

    out_width = main_window->width;
    out_height = main_window->height;
    out_stride = main_window->stride;
    return true;
}

void WaylandBackend::Impl::cleanup() {
    if (keyboard) {
        wl_keyboard_destroy(keyboard);
        keyboard = nullptr;
    }
    if (pointer) {
        wl_pointer_destroy(pointer);
        pointer = nullptr;
    }
    reset_keyboard_state();
    if (xkb_ctx) {
        xkb_context_unref(xkb_ctx);
        xkb_ctx = nullptr;
    }

    if (main_window) {
        destroy_window(*main_window);
        main_window.reset();
    }
    for (auto& win : blackout_windows) {
        if (win) destroy_window(*win);
    }
    blackout_windows.clear();

    if (seat) {
        wl_seat_destroy(seat);
        seat = nullptr;
    }
    if (wm_base) {
        xdg_wm_base_destroy(wm_base);
        wm_base = nullptr;
    }
    if (shm) {
        wl_shm_destroy(shm);
        shm = nullptr;
    }
    if (compositor) {
        wl_compositor_destroy(compositor);
        compositor = nullptr;
    }
    for (auto& out : outputs) {
        if (out->proxy) {
            wl_output_destroy(out->proxy);
            out->proxy = nullptr;
        }
    }
    outputs.clear();

    if (registry) {
        wl_registry_destroy(registry);
        registry = nullptr;
    }
    if (display) {
        wl_display_flush(display);
        wl_display_disconnect(display);
        display = nullptr;
    }

    input = nullptr;
    pointer_focus = nullptr;
    close_requested = false;
}

// ---------------------------------------------------------------------------
// WaylandBackend public interface
// ---------------------------------------------------------------------------

WaylandBackend::WaylandBackend() = default;

WaylandBackend::~WaylandBackend() {
    cleanup();
}

bool WaylandBackend::init(int& width, int& height, int& stride) {
    impl_ = std::make_unique<Impl>();
    if (!impl_->init(width, height, stride)) {
        impl_.reset();
        return false;
    }
    return true;
}

void WaylandBackend::cleanup() {
    if (impl_) {
        impl_->cleanup();
        impl_.reset();
    }
}

uint8_t* WaylandBackend::pixels() {
    if (!impl_ || !impl_->main_window) return nullptr;
    return impl_->main_window->pixels.data();
}

void WaylandBackend::present() {
    if (!impl_ || !impl_->display) return;
    if (impl_->main_window)
        impl_->present_window(*impl_->main_window);
    wl_display_flush(impl_->display);
}

bool WaylandBackend::handle_events(InputManager& input) {
    if (!impl_ || !impl_->display) return false;
    impl_->input = &input;

    wl_display* display = impl_->display;

    while (wl_display_prepare_read(display) != 0) {
        if (wl_display_dispatch_pending(display) < 0)
            return false;
    }

    if (wl_display_flush(display) < 0 && errno != EAGAIN) {
        wl_display_cancel_read(display);
        return false;
    }

    struct pollfd pfd{};
    pfd.fd = wl_display_get_fd(display);
    pfd.events = POLLIN;

    int ret = ::poll(&pfd, 1, 0);
    if (ret > 0) {
        if (pfd.revents & (POLLIN | POLLERR | POLLHUP)) {
            if (wl_display_read_events(display) < 0)
                return false;
        } else {
            wl_display_cancel_read(display);
        }
    } else {
        wl_display_cancel_read(display);
        if (ret < 0 && errno != EINTR)
            return false;
    }

    if (wl_display_dispatch_pending(display) < 0)
        return false;
    if (wl_display_get_error(display) != 0)
        return false;
    if (impl_->close_requested)
        return false;
    return true;
}

size_t WaylandBackend::num_blackouts() const {
    return impl_ ? impl_->blackout_windows.size() : 0;
}

int WaylandBackend::blackout_width(int idx) const {
    if (!impl_ || idx < 0 || static_cast<size_t>(idx) >= impl_->blackout_windows.size())
        return 0;
    return impl_->blackout_windows[static_cast<size_t>(idx)]->width;
}

int WaylandBackend::blackout_height(int idx) const {
    if (!impl_ || idx < 0 || static_cast<size_t>(idx) >= impl_->blackout_windows.size())
        return 0;
    return impl_->blackout_windows[static_cast<size_t>(idx)]->height;
}

uint32_t* WaylandBackend::blackout_pixels(int idx) {
    if (!impl_ || idx < 0 || static_cast<size_t>(idx) >= impl_->blackout_windows.size())
        return nullptr;
    auto& pixels = impl_->blackout_windows[static_cast<size_t>(idx)]->pixels;
    return reinterpret_cast<uint32_t*>(pixels.data());
}

void WaylandBackend::blackout_other_windows(bool enable) {
    if (!impl_ || !impl_->display) return;

    for (auto& win : impl_->blackout_windows) {
        if (enable) {
            if (!win->visible) {
                win->visible = true;
                impl_->present_window(*win);
            }
        } else if (win->visible) {
            win->visible = false;
            if (win->surface) {
                wl_surface_attach(win->surface, nullptr, 0, 0);
                wl_surface_damage(win->surface, 0, 0, win->width, win->height);
                wl_surface_commit(win->surface);
            }
        }
    }
    wl_display_flush(impl_->display);
}

void WaylandBackend::present_blackout(int idx) {
    if (!impl_ || !impl_->display) return;
    if (idx < 0 || static_cast<size_t>(idx) >= impl_->blackout_windows.size())
        return;
    auto& win = impl_->blackout_windows[static_cast<size_t>(idx)];
    if (!win->visible) return;
    impl_->present_window(*win);
    wl_display_flush(impl_->display);
}

#endif // USE_WAYLAND
