#include <gui/canvas_i.h>
#include <gui/modules/text_input.h>
#include <gui/view_i.h>
#include <input/input.h>
#include <string.h>

static void on_result(void* context) {
    *(bool*)context = true;
}

static void send_key(View* view, InputKey key, InputType type) {
    InputEvent event = {.key = key, .type = type};
    furi_check(view_input(view, &event));
}

int main(void) {
    TextInput* input = text_input_alloc();
    View* view = text_input_get_view(input);
    char text[8] = "";
    bool saved = false;
    text_input_set_result_callback(input, on_result, &saved, text, sizeof(text), false);

    Canvas* canvas = canvas_init();
    canvas_frame_set(canvas, 0, 0, 128, 64);
    canvas_reset(canvas);
    view_draw(view, canvas);
    uint8_t before[1024];
    memcpy(before, canvas_get_buffer(canvas), sizeof(before));

    send_key(view, InputKeyOk, InputTypeShort);
    send_key(view, InputKeyRight, InputTypeShort);
    send_key(view, InputKeyOk, InputTypeShort);
    furi_check(strcmp(text, "Qw") == 0);
    send_key(view, InputKeyBack, InputTypeLong);
    furi_check(strcmp(text, "Q") == 0);
    send_key(view, InputKeyOk, InputTypeShort);

    canvas_reset(canvas);
    view_draw(view, canvas);
    furi_check(memcmp(before, canvas_get_buffer(canvas), sizeof(before)) != 0);
    send_key(view, InputKeyDown, InputTypeShort);
    send_key(view, InputKeyDown, InputTypeShort);
    for(unsigned i = 0; i < 5; ++i) send_key(view, InputKeyLeft, InputTypeShort);
    send_key(view, InputKeyOk, InputTypeShort);
    furi_check(saved && strcmp(text, "Qw") == 0);

    canvas_free(canvas);
    text_input_free(input);
    return 0;
}
