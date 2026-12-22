#include "host_backend_i.h"

#include <furi.h>
#include <gui/gui_i.h>
#include <input/input.h>
#include <loader/loader.h>
#include <loader/loader_menu.h>
#include <pthread.h>
#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

int32_t gui_srv(void* context);
int32_t desktop_srv(void* context);
int32_t example_view_dispatcher_app(void* context);
int32_t example_number_input(void* context);
void host_event_loop_reset_shutdown(void);
void host_event_loop_request_shutdown(void);
void host_loader_init(void);
void host_loader_deinit(void);
void host_desktop_services_init(void);

typedef enum {
    HostCommandFrame,
    HostCommandKey,
    HostCommandTick,
    HostCommandRelease,
    HostCommandStop,
} HostCommandType;

typedef struct {
    HostCommandType type;
    HostKey key;
    bool pressed;
    uint64_t now;
} HostCommand;

typedef struct {
    uint8_t frame[1024];
    uint64_t frame_count;
    bool ready;
    bool desktop_active;
    bool finished;
    int32_t result;
} HostResponse;

typedef struct {
    bool pressed;
    bool long_sent;
    uint32_t sequence;
    uint64_t next_event;
} HostKeyState;

struct HostGui {
    bool local;
    pid_t child;
    int socket;
    bool failed;
    Gui* gui;
    FuriPubSub* input;
    pthread_t gui_thread;
    pthread_t app_thread;
    pthread_mutex_t mutex;
    uint8_t frame[128 * 64 / 8];
    uint64_t frame_count;
    bool app_frame_ready;
    bool desktop_active;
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
    } else if(host->application == HostApplicationDesktop) {
        result = desktop_srv(NULL);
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
    host->desktop_active =
        gui_view_port_find_enabled(host->gui->layers[GuiLayerDesktop]) &&
        !gui_view_port_find_enabled(host->gui->layers[GuiLayerFullscreen]) &&
        !gui_view_port_find_enabled(host->gui->layers[GuiLayerWindow]);
    if(gui_view_port_find_enabled(host->gui->layers[GuiLayerFullscreen]) ||
       gui_view_port_find_enabled(host->gui->layers[GuiLayerWindow]) ||
       gui_view_port_find_enabled(host->gui->layers[GuiLayerDesktop])) {
        host->app_frame_ready = true;
    }
    furi_check(pthread_mutex_unlock(&host->mutex) == 0);
}

HostGui* host_gui_start_local(HostApplication application) {
    furi_check(application == HostApplicationMenu ||
               application == HostApplicationViewDispatcher ||
               application == HostApplicationNumberInput ||
               application == HostApplicationDesktop);
    HostGui* host = malloc(sizeof(*host));
    host->local = true;
    host->application = application;
    furi_check(pthread_mutex_init(&host->mutex, NULL) == 0);
    host_event_loop_reset_shutdown();
    host->input = furi_pubsub_alloc();
    furi_record_create(RECORD_INPUT_EVENTS, host->input);
    if(application == HostApplicationMenu || application == HostApplicationDesktop) {
        host_loader_init();
    }
    if(application == HostApplicationDesktop) host_desktop_services_init();
    furi_check(pthread_create(&host->gui_thread, NULL, run_gui, host) == 0);
    host->gui = furi_record_open(RECORD_GUI);
    gui_add_framebuffer_callback(host->gui, capture_frame, host);
    furi_check(pthread_create(&host->app_thread, NULL, run_application, host) == 0);
    return host;
}

static uint64_t monotonic_ms(void) {
    struct timespec now;
    furi_check(clock_gettime(CLOCK_MONOTONIC, &now) == 0);
    return (uint64_t)now.tv_sec * 1000 + now.tv_nsec / 1000000;
}

static bool wait_socket(int socket, short events, uint32_t timeout) {
    uint64_t deadline = monotonic_ms() + timeout;
    for(;;) {
        uint64_t now = monotonic_ms();
        if(now >= deadline) {
            fprintf(stderr, "Host backend IPC timed out\n");
            return false;
        }
        struct pollfd descriptor = {.fd = socket, .events = events};
        int result = poll(&descriptor, 1, (int)(deadline - now));
        if(result < 0 && errno == EINTR) continue;
        if(result < 0) {
            perror("Host backend poll");
            return false;
        }
        if(result && (descriptor.revents & events)) return true;
        if(result && (descriptor.revents & (POLLERR | POLLHUP | POLLNVAL))) {
            fprintf(stderr, "Host backend IPC disconnected\n");
            return false;
        }
    }
}

static bool receive_response(HostGui* host, uint32_t timeout) {
    HostResponse response;
    if(!wait_socket(host->socket, POLLIN, timeout)) return false;
    ssize_t size;
    do {
        size = recv(host->socket, &response, sizeof(response), MSG_TRUNC);
    } while(size < 0 && errno == EINTR);
    if(size != sizeof(response)) {
        fprintf(stderr, "Host backend returned an invalid or incomplete response\n");
        return false;
    }
    memcpy(host->frame, response.frame, sizeof(host->frame));
    host->frame_count = response.frame_count;
    host->app_frame_ready = response.ready;
    host->desktop_active = response.desktop_active;
    host->app_finished = response.finished;
    host->app_result = response.result;
    return true;
}

static void fail_backend(HostGui* host) {
    host->failed = true;
    host->app_finished = true;
    host->app_result = 1;
}

static bool transact(HostGui* host, HostCommand command) {
    furi_check(pthread_mutex_lock(&host->mutex) == 0);
    bool result = false;
    if(host->failed) goto done;
    if(!wait_socket(host->socket, POLLOUT, 1000)) {
        fail_backend(host);
        goto done;
    }
    ssize_t size;
    do {
        size = send(host->socket, &command, sizeof(command), MSG_NOSIGNAL);
    } while(size < 0 && errno == EINTR);
    if(size != sizeof(command) || !receive_response(host, 1000)) {
        if(size != sizeof(command)) perror("Host backend send");
        fail_backend(host);
        goto done;
    }
    result = true;
done:
    furi_check(pthread_mutex_unlock(&host->mutex) == 0);
    return result;
}

static bool send_snapshot(int socket, HostGui* runtime) {
    HostResponse response = {0};
    furi_check(pthread_mutex_lock(&runtime->mutex) == 0);
    memcpy(response.frame, runtime->frame, sizeof(response.frame));
    response.frame_count = runtime->frame_count;
    response.ready = runtime->app_frame_ready;
    response.desktop_active = runtime->desktop_active;
    response.finished = runtime->app_finished;
    response.result = runtime->app_result;
    furi_check(pthread_mutex_unlock(&runtime->mutex) == 0);
    ssize_t size;
    do {
        size = send(socket, &response, sizeof(response), MSG_NOSIGNAL);
    } while(size < 0 && errno == EINTR);
    return size == sizeof(response);
}

static void run_backend_child(int socket, HostApplication application) {
    HostGui* runtime = host_gui_start_local(application);
    if(!send_snapshot(socket, runtime)) _exit(1);
    for(;;) {
        HostCommand command;
        ssize_t size;
        do {
            size = recv(socket, &command, sizeof(command), MSG_TRUNC);
        } while(size < 0 && errno == EINTR);
        if(size == 0) _exit(0);
        if(size != sizeof(command)) _exit(1);
        switch(command.type) {
        case HostCommandFrame:
            break;
        case HostCommandKey:
            if(command.key < HostKeyUp || command.key >= HostKeyCount) _exit(1);
            host_gui_key(runtime, command.key, command.pressed, command.now);
            break;
        case HostCommandTick:
            host_gui_tick(runtime, command.now);
            break;
        case HostCommandRelease:
            host_gui_release_keys(runtime);
            break;
        case HostCommandStop:
            /* Permanent firmware services have no teardown API. Exit as a unit. */
            if(application == HostApplicationDesktop) {
                host_gui_release_keys(runtime);
                if(!send_snapshot(socket, runtime)) _exit(1);
                _exit(0);
            }
            {
                int32_t result = host_gui_stop(runtime);
                HostResponse response = {.finished = true, .result = result};
                if(send(socket, &response, sizeof(response), MSG_NOSIGNAL) != sizeof(response)) {
                    _exit(1);
                }
                _exit(result ? 1 : 0);
            }
        default:
            _exit(1);
        }
        if(!send_snapshot(socket, runtime)) _exit(1);
    }
}

HostGui* host_gui_start(HostApplication application) {
    furi_check(application >= HostApplicationMenu && application <= HostApplicationDesktop);
    HostGui* host = malloc(sizeof(*host));
    host->application = application;
    furi_check(pthread_mutex_init(&host->mutex, NULL) == 0);
    int sockets[2];
    furi_check(socketpair(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC, 0, sockets) == 0);
    host->child = fork();
    furi_check(host->child >= 0);
    if(host->child == 0) {
        close(sockets[0]);
        run_backend_child(sockets[1], application);
        _exit(1);
    }
    close(sockets[1]);
    host->socket = sockets[0];
    if(!receive_response(host, 5000)) fail_backend(host);
    return host;
}

pid_t host_gui_child_pid(HostGui* host) {
    furi_check(host && !host->local);
    return host->child;
}

int host_gui_child_socket(HostGui* host) {
    furi_check(host && !host->local);
    return host->socket;
}

bool host_gui_desktop_active(HostGui* host) {
    furi_check(host && !host->local);
    transact(host, (HostCommand){.type = HostCommandFrame});
    furi_check(pthread_mutex_lock(&host->mutex) == 0);
    bool active = host->desktop_active && !host->failed;
    furi_check(pthread_mutex_unlock(&host->mutex) == 0);
    return active;
}

uint64_t host_gui_copy_frame(HostGui* host, uint8_t* output, size_t size) {
    furi_check(host && output && size == sizeof(host->frame));
    if(!host->local) {
        transact(host, (HostCommand){.type = HostCommandFrame});
        furi_check(pthread_mutex_lock(&host->mutex) == 0);
        memcpy(output, host->frame, size);
        uint64_t result = host->frame_count;
        furi_check(pthread_mutex_unlock(&host->mutex) == 0);
        return result;
    }
    furi_check(pthread_mutex_lock(&host->mutex) == 0);
    memcpy(output, host->frame, size);
    uint64_t result = host->frame_count;
    furi_check(pthread_mutex_unlock(&host->mutex) == 0);
    return result;
}

bool host_gui_application_frame_ready(HostGui* host) {
    furi_check(host);
    if(!host->local) {
        transact(host, (HostCommand){.type = HostCommandFrame});
        furi_check(pthread_mutex_lock(&host->mutex) == 0);
        bool ready = host->app_frame_ready && !host->failed;
        furi_check(pthread_mutex_unlock(&host->mutex) == 0);
        return ready;
    }
    furi_check(pthread_mutex_lock(&host->mutex) == 0);
    bool ready = host->app_frame_ready;
    furi_check(pthread_mutex_unlock(&host->mutex) == 0);
    return ready;
}

bool host_gui_application_finished(HostGui* host) {
    furi_check(host);
    if(!host->local) {
        transact(host, (HostCommand){.type = HostCommandFrame});
        furi_check(pthread_mutex_lock(&host->mutex) == 0);
        bool finished = host->app_finished;
        furi_check(pthread_mutex_unlock(&host->mutex) == 0);
        return finished;
    }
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
    furi_check(host && key >= HostKeyUp && key < HostKeyCount);
    if(!host->local) {
        transact(host, (HostCommand){
            .type = HostCommandKey, .key = key, .pressed = pressed, .now = now});
        return;
    }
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
    if(!host->local) {
        transact(host, (HostCommand){.type = HostCommandTick, .now = now});
        return;
    }
    for(HostKey key = 0; key < HostKeyCount; ++key) update_key(host, key, now);
}

void host_gui_release_keys(HostGui* host) {
    furi_check(host);
    if(!host->local) {
        transact(host, (HostCommand){.type = HostCommandRelease});
        return;
    }
    for(HostKey key = 0; key < HostKeyCount; ++key) {
        if(host->keys[key].pressed) {
            publish_key(host, key, InputTypeRelease);
            host->keys[key].pressed = false;
        }
    }
}

int32_t host_gui_stop(HostGui* host) {
    furi_check(host);
    if(!host->local) {
        transact(host, (HostCommand){.type = HostCommandStop});
        close(host->socket);
        int status = 0;
        pid_t result;
        uint64_t deadline = monotonic_ms() + 1000;
        do {
            result = waitpid(host->child, &status, WNOHANG);
            if(result < 0 && errno == EINTR) continue;
            furi_check(result >= 0);
            if(result) break;
            usleep(10000);
        } while(monotonic_ms() < deadline);
        if(!result) {
            fprintf(stderr, "Host backend did not shut down; terminating owned child\n");
            fail_backend(host);
            furi_check(kill(host->child, SIGKILL) == 0 || errno == ESRCH);
            do {
                result = waitpid(host->child, &status, 0);
            } while(result < 0 && errno == EINTR);
            furi_check(result == host->child);
        }
        if(!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
            fprintf(stderr, "Host backend exited abnormally (wait status %d)\n", status);
            fail_backend(host);
        }
        int32_t app_result = host->app_result;
        furi_check(pthread_mutex_destroy(&host->mutex) == 0);
        free(host);
        return app_result;
    }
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
