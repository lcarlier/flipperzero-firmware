#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace host_gui {

constexpr std::size_t width = 128;
constexpr std::size_t height = 64;
constexpr std::size_t buffer_size = width * height / 8;
using Framebuffer = std::array<std::uint8_t, buffer_size>;
using Pixels = std::array<std::uint32_t, width * height>;

inline Pixels convert_framebuffer(const Framebuffer& buffer) {
    Pixels pixels{};
    for(std::size_t y = 0; y < height; ++y) {
        for(std::size_t x = 0; x < width; ++x) {
            const bool black = (buffer[(y / 8) * width + x] & (1u << (y % 8))) != 0;
            pixels[y * width + x] = black ? 0xff000000u : 0xffffffffu;
        }
    }
    return pixels;
}

} // namespace host_gui
