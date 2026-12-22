#include <furi.h>
#include <gui/gui_i.h>
#include <input/input.h>
#include <pthread.h>
#include <stdatomic.h>
#include <string.h>
#include <unistd.h>

int32_t gui_srv(void* context);

typedef struct {
    pthread_mutex_t mutex;
    uint8_t frame[1024];
    unsigned updates;
    atomic_bool dot;
} GuiTest;

static void* run_gui(void* context) {
    (void)context;
    gui_srv(NULL);
    return NULL;
}

static void capture(uint8_t* data, size_t size, CanvasOrientation orientation, void* context) {
    (void)orientation;
    GuiTest* test = context;
    furi_check(size == sizeof(test->frame));
    furi_check(pthread_mutex_lock(&test->mutex) == 0);
    memcpy(test->frame, data, size);
    ++test->updates;
    furi_check(pthread_mutex_unlock(&test->mutex) == 0);
}

static void draw_window(Canvas* canvas, void* context) {
    GuiTest* test = context;
    if(atomic_load(&test->dot)) canvas_draw_dot(canvas, 43, 7);
}

static void draw_fullscreen(Canvas* canvas, void* context) {
    (void)context;
    canvas_draw_dot(canvas, 12, 5);
}

static bool pixel(const uint8_t* frame, unsigned x, unsigned y) {
    return frame[y / 8 * 128 + x] & (1u << (y % 8));
}

static bool wait_for(GuiTest* test, unsigned minimum, int x, int y, bool value, uint8_t* frame) {
    for(unsigned i = 0; i < 500; ++i) {
        furi_check(pthread_mutex_lock(&test->mutex) == 0);
        bool ready = test->updates >= minimum &&
                     (x < 0 || pixel(test->frame, x, y) == value);
        if(ready) memcpy(frame, test->frame, sizeof(test->frame));
        furi_check(pthread_mutex_unlock(&test->mutex) == 0);
        if(ready) return true;
        usleep(10000);
    }
    return false;
}

static void run_test(void) {
    GuiTest test = {0};
    atomic_init(&test.dot, true);
    furi_check(pthread_mutex_init(&test.mutex, NULL) == 0);
    FuriPubSub* input = furi_pubsub_alloc();
    furi_record_create(RECORD_INPUT_EVENTS, input);
    pthread_t thread;
    furi_check(pthread_create(&thread, NULL, run_gui, NULL) == 0);
    Gui* gui = furi_record_open(RECORD_GUI);
    gui_add_framebuffer_callback(gui, capture, &test);
    uint8_t baseline[1024];
    uint8_t frame[1024];
    gui_update(gui);
    furi_check(wait_for(&test, 1, -1, 0, false, baseline));

    ViewPort* window = view_port_alloc();
    view_port_draw_callback_set(window, draw_window, &test);
    gui_add_view_port(gui, window, GuiLayerWindow);
    furi_check(wait_for(&test, 2, 43, 20, true, frame));
    for(unsigned y = 0; y < GUI_STATUS_BAR_HEIGHT; ++y) {
        for(unsigned x = 0; x < GUI_DISPLAY_WIDTH; ++x) {
            furi_check(pixel(frame, x, y) == pixel(baseline, x, y));
        }
    }

    ViewPort* fullscreen = view_port_alloc();
    view_port_draw_callback_set(fullscreen, draw_fullscreen, NULL);
    gui_add_view_port(gui, fullscreen, GuiLayerFullscreen);
    furi_check(wait_for(&test, 3, 12, 5, true, frame));
    furi_check(!pixel(frame, 43, 20));
    gui_remove_view_port(gui, fullscreen);
    view_port_free(fullscreen);
    furi_check(wait_for(&test, 4, 43, 20, true, frame));

    atomic_store(&test.dot, false);
    view_port_update(window);
    furi_check(wait_for(&test, 5, 43, 20, false, frame));
    gui_remove_view_port(gui, window);
    view_port_free(window);
    gui_remove_framebuffer_callback(gui, capture, &test);
    FuriThreadId thread_id = gui->thread_id;
    furi_record_close(RECORD_GUI);
    furi_thread_flags_set(thread_id, GUI_THREAD_FLAG_STOP);
    furi_check(pthread_join(thread, NULL) == 0);
    furi_check(furi_record_destroy(RECORD_INPUT_EVENTS));
    furi_pubsub_free(input);
    furi_check(pthread_mutex_destroy(&test.mutex) == 0);
}

int main(void) {
    run_test();
    run_test();
    return 0;
}
