#define _GNU_SOURCE
#include "furi.h"
#include "sync.h"

#include <errno.h>
#include <stdatomic.h>

typedef struct {
    uint32_t flags;
} HostThread;

struct FuriThread {
    pthread_t thread;
    FuriThreadCallback callback;
    void* context;
    const char* name;
    size_t stack_size;
    atomic_int state;
    bool started;
};

static void* run_thread(void* context) {
    FuriThread* thread = context;
    if(thread->name) {
        char name[16];
        snprintf(name, sizeof(name), "%s", thread->name);
        pthread_setname_np(pthread_self(), name);
    }
    thread->state = FuriThreadStateRunning;
    thread->callback(thread->context);
    thread->state = FuriThreadStateStopped;
    return NULL;
}

FuriThread* furi_thread_alloc_ex(
    const char* name, size_t stack_size, FuriThreadCallback callback, void* context) {
    (void)name;
    (void)stack_size;
    FuriThread* thread = malloc(sizeof(*thread));
    thread->callback = callback;
    thread->context = context;
    thread->name = name;
    thread->stack_size = stack_size;
    thread->state = FuriThreadStateStopped;
    return thread;
}

FuriThread* furi_thread_alloc(void) {
    return furi_thread_alloc_ex(NULL, 0, NULL, NULL);
}

void furi_thread_set_name(FuriThread* thread, const char* name) {
    furi_check(thread && !thread->started);
    thread->name = name;
}

void furi_thread_set_stack_size(FuriThread* thread, size_t stack_size) {
    furi_check(thread && !thread->started);
    thread->stack_size = stack_size;
}

void furi_thread_set_callback(FuriThread* thread, FuriThreadCallback callback) {
    furi_check(thread && !thread->started && callback);
    thread->callback = callback;
}

FuriThreadState furi_thread_get_state(FuriThread* thread) {
    furi_check(thread);
    return thread->state;
}

void furi_thread_enable_heap_trace(FuriThread* thread) {
    furi_check(thread);
}

void furi_thread_disable_heap_trace(FuriThread* thread) {
    furi_check(thread);
}

void furi_thread_suspend(FuriThreadId thread_id) {
    furi_check(thread_id);
    pthread_exit(NULL);
}

void furi_thread_start(FuriThread* thread) {
    furi_check(thread && !thread->started && thread->callback);
    thread->state = FuriThreadStateStarting;
    pthread_attr_t attributes;
    furi_check(pthread_attr_init(&attributes) == 0);
#ifdef PTHREAD_STACK_MIN
    if(thread->stack_size >= PTHREAD_STACK_MIN) {
        furi_check(pthread_attr_setstacksize(&attributes, thread->stack_size) == 0);
    }
#endif
    int result = pthread_create(&thread->thread, &attributes, run_thread, thread);
    furi_check(pthread_attr_destroy(&attributes) == 0);
    furi_check(result == 0);
    thread->started = true;
}

void furi_thread_join(FuriThread* thread) {
    furi_check(thread && thread->started);
    furi_check(pthread_join(thread->thread, NULL) == 0);
    thread->started = false;
    thread->state = FuriThreadStateStopped;
}

void furi_thread_free(FuriThread* thread) {
    furi_check(thread && !thread->started);
    free(thread);
}

static pthread_once_t thread_key_once = PTHREAD_ONCE_INIT;
static pthread_key_t thread_key;

static void make_thread_key(void) {
    furi_check(pthread_key_create(&thread_key, free) == 0);
}

FuriThreadId furi_thread_get_current_id(void) {
    furi_check(pthread_once(&thread_key_once, make_thread_key) == 0);
    HostThread* thread = pthread_getspecific(thread_key);
    if(!thread) {
        thread = malloc(sizeof(*thread));
        furi_check(pthread_setspecific(thread_key, thread) == 0);
    }
    return thread;
}

uint32_t furi_thread_flags_set(FuriThreadId thread_id, uint32_t flags) {
    if(!thread_id || (flags & 0x80000000u)) return FuriFlagErrorParameter;
    host_sync_lock();
    HostThread* thread = thread_id;
    thread->flags |= flags;
    uint32_t result = thread->flags;
    host_sync_notify();
    host_sync_unlock();
    return result;
}

uint32_t furi_thread_flags_clear(uint32_t flags) {
    if(flags & 0x80000000u) return FuriFlagErrorParameter;
    HostThread* thread = furi_thread_get_current_id();
    host_sync_lock();
    uint32_t result = thread->flags;
    thread->flags &= ~flags;
    host_sync_unlock();
    return result;
}

uint32_t furi_thread_flags_wait(uint32_t flags, uint32_t options, uint32_t timeout) {
    if((flags & 0x80000000u) || !flags) return FuriFlagErrorParameter;
    HostThread* thread = furi_thread_get_current_id();
    struct timespec deadline = {0};
    if(timeout && timeout != FuriWaitForever) deadline = host_deadline(timeout);
    host_sync_lock();
    while((options & FuriFlagWaitAll) ? (thread->flags & flags) != flags :
                                      !(thread->flags & flags)) {
        if(!timeout) {
            host_sync_unlock();
            return FuriFlagErrorResource;
        }
        int result = host_sync_wait(timeout == FuriWaitForever ? NULL : &deadline);
        if(result == ETIMEDOUT &&
           ((options & FuriFlagWaitAll) ? (thread->flags & flags) != flags :
                                         !(thread->flags & flags))) {
            host_sync_unlock();
            return FuriFlagErrorTimeout;
        }
        furi_check(result == 0 || result == ETIMEDOUT);
    }
    uint32_t result = thread->flags;
    if(!(options & FuriFlagNoClear)) thread->flags &= ~flags;
    host_sync_unlock();
    return result;
}

uint32_t furi_kernel_get_tick_frequency(void) {
    return 1000;
}

uint32_t furi_ms_to_ticks(uint32_t milliseconds) {
    return milliseconds;
}

uint32_t furi_get_tick(void) {
    struct timespec now;
    furi_check(clock_gettime(CLOCK_MONOTONIC, &now) == 0);
    return (uint32_t)((uint64_t)now.tv_sec * 1000 + now.tv_nsec / 1000000);
}

void furi_delay_tick(uint32_t ticks) {
    struct timespec delay = {.tv_sec = ticks / 1000, .tv_nsec = (long)(ticks % 1000) * 1000000};
    while(nanosleep(&delay, &delay) == -1) furi_check(errno == EINTR);
}
