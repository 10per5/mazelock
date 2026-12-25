#pragma once

#include <algorithm>
#include <cstdint>
#include <cstring>

// Lightweight non-owning view of a CPU pixel buffer (0xAARRGGBB packed).
class Surface {
public:
    uint32_t* pixels = nullptr;
    int width = 0;
    int height = 0;
    int stride = 0; // pixels per row

    bool valid() const {
        return pixels != nullptr && width > 0 && height > 0 && stride >= width;
    }

    void put_pixel(int x, int y, uint32_t color) {
        if (!pixels || x < 0 || x >= width || y < 0 || y >= height) return;
        auto* p = reinterpret_cast<uint8_t*>(
            pixels + static_cast<size_t>(y) * static_cast<size_t>(stride) +
            static_cast<size_t>(x));
        p[0] = color & 0xFF;
        p[1] = (color >> 8) & 0xFF;
        p[2] = (color >> 16) & 0xFF;
        p[3] = (color >> 24) & 0xFF;
    }

    uint32_t get_pixel(int x, int y) const {
        if (!pixels || x < 0 || x >= width || y < 0 || y >= height) return 0;
        auto* p = reinterpret_cast<const uint8_t*>(
            pixels + static_cast<size_t>(y) * static_cast<size_t>(stride) +
            static_cast<size_t>(x));
        return static_cast<uint32_t>(p[0]) |
               (static_cast<uint32_t>(p[1]) << 8) |
               (static_cast<uint32_t>(p[2]) << 16) |
               (static_cast<uint32_t>(p[3]) << 24);
    }

    void write_row(int y, const uint32_t* src, int count) {
        if (!pixels || y < 0 || y >= height || count <= 0) return;
        if (count > width) count = width;
        std::memcpy(pixels + static_cast<size_t>(y) * static_cast<size_t>(stride),
                    src, static_cast<size_t>(count) * sizeof(uint32_t));
    }

    void clear(uint32_t color) {
        if (!pixels) return;
        for (int y = 0; y < height; ++y) {
            uint32_t* row = pixels + static_cast<size_t>(y) * static_cast<size_t>(stride);
            std::fill(row, row + width, color);
        }
    }
};
