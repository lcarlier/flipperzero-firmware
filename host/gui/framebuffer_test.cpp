#include "framebuffer.h"
#include "canvas_demo.h"

#include <cstdio>

int main() {
    host_gui::Framebuffer buffer{};
    buffer[0] = 0x81;
    buffer[host_gui::width] = 0x01;
    buffer[host_gui::buffer_size - 1] = 0x80;
    const auto pixels = host_gui::convert_framebuffer(buffer);
    const auto pixel = [&](std::size_t x, std::size_t y) {
        return pixels[y * host_gui::width + x];
    };
    if(pixel(0, 0) != 0xff000000u || pixel(0, 7) != 0xff000000u ||
       pixel(0, 8) != 0xff000000u || pixel(127, 63) != 0xff000000u ||
       pixel(127, 0) != 0xffffffffu || pixel(0, 63) != 0xffffffffu ||
       pixel(0, 6) != 0xffffffffu || pixel(1, 8) != 0xffffffffu) {
        std::fputs("framebuffer conversion failed\n", stderr);
        return 1;
    }
    host_gui::Framebuffer actual{};
    host_canvas_demo(actual.data(), actual.size(), 0);
    if((actual[0] & 1u) == 0 || (actual[127 + 7 * 128] & 0x80u) == 0 ||
       (actual[64 + 36 / 8 * 128] & (1u << (36 % 8))) == 0) {
        std::fputs("firmware Canvas output failed\n", stderr);
        return 1;
    }
    return 0;
}
