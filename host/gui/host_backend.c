#include "host_backend.h"

#include <furi.h>
#include <gui/gui_i.h>
#include <input/input.h>
#include <loader/loader.h>
#include <loader/loader_menu.h>
#include <pthread.h>

int32_t gui_srv(void* context);
int32_t example_view_dispatcher_app(void* context);
int32_t example_number_input(void* context);
void host_event_loop_reset_shutdown(void);
void host_event_loop_request_shutdown(void);
void host_loader_init(void);
void host_loader_deinit(void);

typedef struct {
    bool pressed;
    bool long_sent;
    uint32_t sequence;
    uint64_t next_event;
} HostKeyState;

struct HostGui {
    Gui* gui;
    FuriPubSub* input;
    pthread_t gui_thread;
    pthread_t app_thread;
    pthread_mutex_t mutex;
    uint8_t frame[128 * 64 / 8];
    uint64_t frame_count;
    bool app_frame_ready;
    bool app_finished;
    int32_t app_result;
    HostApplication application;
    uint32_t sequence;
    HostKeyState keys[HostKeyCount];
};

static void* run_gui(void* context) {
    (void)context;
    gui_srv(NULL);
    return NULL;
}

static void* run_application(void* context) {
    HostGui* host = context;
    int32_t result = 0;
    if(host->application == HostApplicationMenu) {
        LoaderMenu* menu = loader_menu_alloc(NULL, NULL);
        loader_menu_free(menu);
    } else if(host->application == HostApplicationViewDispatcher) {
        result = example_view_dispatcher_app(NULL);
    } else {
        result = example_number_input(NULL);
    }
    if(result != 0) fprintf(stderr, "Host application exited with status %ld\n", (long)result);
    furi_check(pthread_mutex_lock(&host->mutex) == 0);
    host->app_result = result;
    host->app_finished = true;
    furi_check(pthread_mutex_unlock(&host->mutex) == 0);
    return NULL;
}

static void capture_frame(
    uint8_t* data,
    size_t size,
    CanvasOrientation orientation,
    void* context) {
    (void)orientation;
    HostGui* host = context;
    furi_check(size == sizeof(host->frame));
    furi_check(pthread_mutex_lock(&host->mutex) == 0);
    memcpy(host->frame, data, size);
    ++host->frame_count;
    if(gui_view_port_find_enabled(host->gui->layers[GuiLayerFullscreen]) ||
       gui_view_port_find_enabled(host->gui->layers[GuiLayerWindow]) ||
       gui_view_port_find_enabled(host->gui->layers[GuiLayerDesktop])) {
        host->app_frame_ready = true;
    }
    furi_check(pthread_mutex_unlock(&host->mutex) == 0);
}

HostGui* host_gui_start(HostApplication application) {
    furi_check(application == HostApplicationMenu ||
               application == HostApplicationViewDispatcher ||
               application == HostApplicationNumberInput);
    HostGui* host = malloc(sizeof(*host));
    host->application = application;
    furi_check(pthread_mutex_init(&host->mutex, NULL) == 0);
    host_event_loop_reset_shutdown();
    host->input = furi_pubsub_alloc();
    furi_record_create(RECORD_INPUT_EVENTS, host->input);
    if(application == HostApplicationMenu) host_loader_init();
    furi_check(pthread_create(&host->gui_thread, NULL, run_gui, host) == 0);
    host->gui = furi_record_open(RECORD_GUI);
    gui_add_framebuffer_callback(host->gui, capture_frame, host);
    furi_check(pthread_create(&host->app_thread, NULL, run_application, host) == 0);
    return host;
}

uint64_t host_gui_copy_frame(HostGui* host, uint8_t* output, size_t size) {
    furi_check(host && output && size == sizeof(host->frame));
    furi_check(pthread_mutex_lock(&host->mutex) == 0);
    memcpy(output, host->frame, size);
    uint64_t result = host->frame_count;
    furi_check(pthread_mutex_unlock(&host->mutex) == 0);
    return result;
}

bool host_gui_application_frame_ready(HostGui* host) {
    furi_check(host);
    furi_check(pthread_mutex_lock(&host->mutex) == 0);
    bool ready = host->app_frame_ready;
    furi_check(pthread_mutex_unlock(&host->mutex) == 0);
    return ready;
}

bool host_gui_application_finished(HostGui* host) {
    furi_check(host);
    furi_check(pthread_mutex_lock(&host->mutex) == 0);
    bool finished = host->app_finished;
    furi_check(pthread_mutex_unlock(&host->mutex) == 0);
    return finished;
}

static void publish_key(HostGui* host, HostKey key, InputType type) {
    InputEvent event = {0};
    event.key = (InputKey)key;
    event.type = type;
    event.sequence_source = INPUT_SEQUENCE_SOURCE_HARDWARE;
    event.sequence_counter = host->keys[key].sequence;
    furi_pubsub_publish(host->input, &event);
}

static void update_key(HostGui* host, HostKey key, uint64_t now) {
    HostKeyState* state = &host->keys[key];
    if(state->pressed && now >= state->next_event) {
        publish_key(host, key, state->long_sent ? InputTypeRepeat : InputTypeLong);
        state->long_sent = true;
        state->next_event = now + 150;
    }
}

void host_gui_key(HostGui* host, HostKey key, bool pressed, uint64_t now) {
    furi_check(host && key < HostKeyCount);
    HostKeyState* state = &host->keys[key];
    if(pressed && !state->pressed) {
        state->pressed = true;
        state->long_sent = false;
        host->sequence = (host->sequence + 1) & 0x3fffffffu;
        if(!host->sequence) host->sequence = 1;
        state->sequence = host->sequence;
        state->next_event = now + 300;
        publish_key(host, key, InputTypePress);
    } else if(!pressed && state->pressed) {
        update_key(host, key, now);
        if(!state->long_sent) publish_key(host, key, InputTypeShort);
        publish_key(host, key, InputTypeRelease);
        state->pressed = false;
    }
}

void host_gui_tick(HostGui* host, uint64_t now) {
    furi_check(host);
    for(HostKey key = 0; key < HostKeyCount; ++key) update_key(host, key, now);
}

void host_gui_release_keys(HostGui* host) {
    furi_check(host);
    for(HostKey key = 0; key < HostKeyCount; ++key) {
        if(host->keys[key].pressed) {
            publish_key(host, key, InputTypeRelease);
            host->keys[key].pressed = false;
        }
    }
}

int32_t host_gui_stop(HostGui* host) {
    furi_check(host);
    host_gui_release_keys(host);
    host_event_loop_request_shutdown();
    furi_check(pthread_join(host->app_thread, NULL) == 0);
    if(host->application == HostApplicationMenu) host_loader_deinit();
    int32_t result = host->app_result;
    gui_remove_framebuffer_callback(host->gui, capture_frame, host);
    FuriThreadId gui_thread_id = host->gui->thread_id;
    furi_record_close(RECORD_GUI);
    furi_thread_flags_set(gui_thread_id, GUI_THREAD_FLAG_STOP);
    furi_check(pthread_join(host->gui_thread, NULL) == 0);
    furi_check(furi_record_destroy(RECORD_INPUT_EVENTS));
    furi_pubsub_free(host->input);
    furi_check(pthread_mutex_destroy(&host->mutex) == 0);
    free(host);
    return result;
}
