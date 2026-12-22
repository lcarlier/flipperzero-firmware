#include "host_backend_i.h"

#include <furi.h>
#include <gui/gui.h>
#include <gui/view_port_i.h>
#include <input/input.h>

typedef struct {
    InputEvent events[16];
    size_t count;
} Capture;

static void capture_event(const void* value, void* context) {
    Capture* capture = context;
    furi_check(capture->count < sizeof(capture->events) / sizeof(capture->events[0]));
    capture->events[capture->count++] = *(const InputEvent*)value;
}

static void check_event(
    const Capture* capture,
    size_t index,
    InputKey key,
    InputType type,
    uint32_t sequence) {
    furi_check(index < capture->count);
    InputEvent event = capture->events[index];
    furi_check(event.key == key && event.type == type);
    furi_check(event.sequence_source == INPUT_SEQUENCE_SOURCE_HARDWARE);
    furi_check(event.sequence_counter == sequence);
}

static void capture_viewport(InputEvent* event, void* context) {
    *(InputEvent*)context = *event;
}

static void check_orientations(void) {
    const InputKey expected[] = {InputKeyUp, InputKeyDown, InputKeyRight, InputKeyLeft};
    ViewPort* viewport = view_port_alloc();
    Gui* gui = furi_record_open(RECORD_GUI);
    view_port_enabled_set(viewport, false);
    gui_add_view_port(gui, viewport, GuiLayerFullscreen);
    InputEvent captured = {0};
    view_port_input_callback_set(viewport, capture_viewport, &captured);
    for(unsigned orientation = 0; orientation < ViewPortOrientationMAX; ++orientation) {
        view_port_set_orientation(viewport, orientation);
        InputEvent event = {
            .sequence_source = INPUT_SEQUENCE_SOURCE_HARDWARE,
            .key = InputKeyUp,
            .type = InputTypePress,
        };
        view_port_input(viewport, &event);
        furi_check(captured.key == expected[orientation]);
        event.key = InputKeyUp;
        event.sequence_source = INPUT_SEQUENCE_SOURCE_SOFTWARE;
        view_port_input(viewport, &event);
        furi_check(captured.key == InputKeyUp);
    }
    gui_remove_view_port(gui, viewport);
    view_port_free(viewport);
    furi_record_close(RECORD_GUI);
}

int main(void) {
    HostGui* host = host_gui_start_local(HostApplicationViewDispatcher);
    FuriPubSub* input = furi_record_open(RECORD_INPUT_EVENTS);
    Capture capture = {0};
    FuriPubSubSubscription* subscription = furi_pubsub_subscribe(input, capture_event, &capture);

    host_gui_key(host, HostKeyUp, true, 100);
    host_gui_key(host, HostKeyUp, true, 110);
    host_gui_key(host, HostKeyUp, false, 200);
    host_gui_key(host, HostKeyDown, true, 1000);
    host_gui_tick(host, 1299);
    host_gui_tick(host, 1300);
    host_gui_tick(host, 1450);
    host_gui_key(host, HostKeyDown, false, 1500);
    host_gui_key(host, HostKeyLeft, true, 2000);
    host_gui_key(host, HostKeyRight, true, 2000);
    host_gui_release_keys(host);

    furi_check(capture.count == 11);
    check_event(&capture, 0, InputKeyUp, InputTypePress, 1);
    check_event(&capture, 1, InputKeyUp, InputTypeShort, 1);
    check_event(&capture, 2, InputKeyUp, InputTypeRelease, 1);
    check_event(&capture, 3, InputKeyDown, InputTypePress, 2);
    check_event(&capture, 4, InputKeyDown, InputTypeLong, 2);
    check_event(&capture, 5, InputKeyDown, InputTypeRepeat, 2);
    check_event(&capture, 6, InputKeyDown, InputTypeRelease, 2);
    check_event(&capture, 7, InputKeyLeft, InputTypePress, 3);
    check_event(&capture, 8, InputKeyRight, InputTypePress, 4);
    check_event(&capture, 9, InputKeyRight, InputTypeRelease, 4);
    check_event(&capture, 10, InputKeyLeft, InputTypeRelease, 3);

    furi_pubsub_unsubscribe(input, subscription);
    furi_record_close(RECORD_INPUT_EVENTS);
    check_orientations();
    host_gui_stop(host);
    return 0;
}
