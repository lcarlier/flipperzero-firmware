#include "canvas_demo.h"

#include <gui/canvas_i.h>
#include <string.h>

void host_canvas_demo(uint8_t* destination, size_t size, unsigned frame) {
    Canvas* canvas = canvas_init();
    furi_check(size == canvas_get_buffer_size(canvas));
    canvas_frame_set(canvas, 0, 0, 128, 64);
    canvas_reset(canvas);
    canvas_draw_frame(canvas, 0, 0, 128, 64);
    canvas_set_font(canvas, FontPrimary);
    canvas_draw_str(canvas, 8, 16, "Flipper Canvas");
    canvas_set_font(canvas, FontSecondary);
    canvas_draw_str(canvas, 8, 29, "Host rendering");
    canvas_draw_line(canvas, 8, 36, 119, 36);
    canvas_draw_disc(canvas, 10 + frame % 108, 48, 3);
    canvas_draw_dot(canvas, 127, 63);
    memcpy(destination, canvas_get_buffer(canvas), size);
    canvas_free(canvas);
}
