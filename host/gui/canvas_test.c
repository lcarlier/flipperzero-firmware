#include <assets_icons.h>
#include <gui/canvas_i.h>
#include <gui/icon_animation_i.h>

static bool pixel(Canvas* canvas, size_t x, size_t y) {
    return canvas_get_buffer(canvas)[y / 8 * 128 + x] & (1u << (y % 8));
}

static void on_animation(IconAnimation* animation, void* context) {
    const uint8_t* frame = icon_animation_get_data(animation);
    furi_check(furi_message_queue_put(context, &frame, 0) == FuriStatusOk);
}

int main(void) {
    Canvas* canvas = canvas_init();
    canvas_frame_set(canvas, 0, 0, 128, 64);
    canvas_reset(canvas);
    furi_check(canvas_get_buffer_size(canvas) == 1024);
    furi_check(canvas_string_width(canvas, "Flipper") > 0);

    canvas_draw_dot(canvas, 3, 5);
    furi_check(pixel(canvas, 3, 5));
    canvas_set_color(canvas, ColorXOR);
    canvas_draw_dot(canvas, 3, 5);
    furi_check(!pixel(canvas, 3, 5));
    canvas_set_color(canvas, ColorBlack);

    const uint8_t icon[] = {0, 1, 0, 0, 0};
    canvas_draw_bitmap(canvas, 5, 6, 1, 1, icon);
    furi_check(pixel(canvas, 5, 6));

    static const char* reference[] = {
        ".######################.",
        "#......................#",
        "#......................#",
        "#...##..###.#..#..##...#",
        "#..#...#..#.#..#.#..#..#",
        "#...#..#..#.#..#.####..#",
        "#....#.#..#.#..#.#.....#",
        "#..##...###..##...##...#",
        "#......................#",
        "#......................#",
        ".######################.",
    };
    canvas_clear(canvas);
    canvas_draw_icon(canvas, 0, 0, &I_KeySave_24x11);
    for(size_t y = 0; y < 11; ++y) {
        for(size_t x = 0; x < 24; ++x) {
            furi_check(pixel(canvas, x, y) == (reference[y][x] == '#'));
        }
    }

    canvas_clear(canvas);
    canvas_set_orientation(canvas, CanvasOrientationVertical);
    furi_check(canvas_width(canvas) == 64 && canvas_height(canvas) == 128);
    canvas_draw_dot(canvas, 0, 0);
    furi_check(pixel(canvas, 0, 63));
    canvas_free(canvas);

    FuriMessageQueue* frames = furi_message_queue_alloc(4, sizeof(const uint8_t*));
    IconAnimation* animation = icon_animation_alloc(&A_Loading_24);
    const uint8_t* initial = icon_animation_get_data(animation);
    const uint8_t* first = NULL;
    const uint8_t* second = NULL;
    icon_animation_set_update_callback(animation, on_animation, frames);
    icon_animation_start(animation);
    furi_check(furi_message_queue_get(frames, &first, 2000) == FuriStatusOk);
    furi_check(furi_message_queue_get(frames, &second, 2000) == FuriStatusOk);
    furi_check(first != initial && second != first);
    icon_animation_free(animation);
    furi_message_queue_free(frames);
    return 0;
}
