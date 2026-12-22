#include "furi.h"
#include "sync.h"

#include <errno.h>

struct FuriMessageQueue {
    uint32_t capacity;
    uint32_t message_size;
    uint32_t count;
    uint32_t first;
    FuriEventLoop* subscriber;
    unsigned char data[];
};

typedef struct Subscription {
    FuriMessageQueue* queue;
    FuriEventLoopEventCallback callback;
    void* context;
    struct Subscription* next;
} Subscription;

struct FuriEventLoop {
    Subscription* subscriptions;
    FuriEventLoopTickCallback tick;
    void* tick_context;
    uint32_t tick_period;
    bool stopped;
    bool running;
    struct FuriEventLoop* next;
};

static FuriEventLoop* loops;
static bool shutdown_requested;

FuriMessageQueue* furi_message_queue_alloc(uint32_t count, uint32_t size) {
    furi_check(count && size && (size_t)count <= (SIZE_MAX - sizeof(FuriMessageQueue)) / size);
    FuriMessageQueue* queue = malloc(sizeof(*queue) + (size_t)count * size);
    queue->capacity = count;
    queue->message_size = size;
    return queue;
}

void furi_message_queue_free(FuriMessageQueue* queue) {
    furi_check(queue);
    host_sync_lock();
    furi_check(!queue->subscriber);
    host_sync_unlock();
    free(queue);
}

static FuriStatus queue_transfer(
    FuriMessageQueue* queue,
    void* message,
    uint32_t timeout,
    bool put) {
    furi_check(queue);
    if(!message) return FuriStatusErrorParameter;
    struct timespec deadline = {0};
    if(timeout && timeout != FuriWaitForever) deadline = host_deadline(timeout);
    host_sync_lock();
    while(put ? queue->count == queue->capacity : queue->count == 0) {
        if(!timeout) {
            host_sync_unlock();
            return FuriStatusErrorResource;
        }
        int result = host_sync_wait(timeout == FuriWaitForever ? NULL : &deadline);
        if(result == ETIMEDOUT && (put ? queue->count == queue->capacity : queue->count == 0)) {
            host_sync_unlock();
            return FuriStatusErrorTimeout;
        }
        furi_check(result == 0 || result == ETIMEDOUT);
    }
    uint32_t index = put ? (queue->first + queue->count) % queue->capacity : queue->first;
    unsigned char* slot = queue->data + (size_t)index * queue->message_size;
    if(put) {
        memcpy(slot, message, queue->message_size);
        ++queue->count;
    } else {
        memcpy(message, slot, queue->message_size);
        queue->first = (queue->first + 1) % queue->capacity;
        --queue->count;
    }
    host_sync_notify();
    host_sync_unlock();
    return FuriStatusOk;
}

FuriStatus furi_message_queue_put(FuriMessageQueue* queue, const void* message, uint32_t timeout) {
    return queue_transfer(queue, (void*)message, timeout, true);
}

FuriStatus furi_message_queue_get(FuriMessageQueue* queue, void* message, uint32_t timeout) {
    return queue_transfer(queue, message, timeout, false);
}

uint32_t furi_message_queue_get_count(FuriMessageQueue* queue) {
    furi_check(queue);
    host_sync_lock();
    uint32_t count = queue->count;
    host_sync_unlock();
    return count;
}

FuriEventLoop* furi_event_loop_alloc(void) {
    FuriEventLoop* loop = malloc(sizeof(FuriEventLoop));
    host_sync_lock();
    loop->stopped = shutdown_requested;
    loop->next = loops;
    loops = loop;
    host_sync_unlock();
    return loop;
}

void furi_event_loop_free(FuriEventLoop* loop) {
    furi_check(loop);
    host_sync_lock();
    furi_check(!loop->running && !loop->subscriptions);
    FuriEventLoop** slot = &loops;
    while(*slot && *slot != loop) slot = &(*slot)->next;
    furi_check(*slot);
    *slot = loop->next;
    host_sync_unlock();
    free(loop);
}

void furi_event_loop_subscribe_message_queue(
    FuriEventLoop* loop,
    FuriMessageQueue* queue,
    FuriEventLoopEvent event,
    FuriEventLoopEventCallback callback,
    void* context) {
    furi_check(loop && queue && callback && event == FuriEventLoopEventIn);
    Subscription* subscription = malloc(sizeof(*subscription));
    subscription->queue = queue;
    subscription->callback = callback;
    subscription->context = context;
    host_sync_lock();
    furi_check(!queue->subscriber);
    queue->subscriber = loop;
    subscription->next = loop->subscriptions;
    loop->subscriptions = subscription;
    host_sync_notify();
    host_sync_unlock();
}

void furi_event_loop_unsubscribe(FuriEventLoop* loop, FuriEventLoopObject* object) {
    furi_check(loop && object);
    host_sync_lock();
    Subscription** slot = &loop->subscriptions;
    while(*slot && (*slot)->queue != object) slot = &(*slot)->next;
    furi_check(*slot);
    Subscription* subscription = *slot;
    *slot = subscription->next;
    subscription->queue->subscriber = NULL;
    free(subscription);
    host_sync_notify();
    host_sync_unlock();
}

void furi_event_loop_tick_set(
    FuriEventLoop* loop,
    uint32_t period,
    FuriEventLoopTickCallback callback,
    void* context) {
    furi_check(loop);
    host_sync_lock();
    furi_check(!loop->running);
    loop->tick_period = period;
    loop->tick = callback;
    loop->tick_context = context;
    host_sync_unlock();
}

void furi_event_loop_run(FuriEventLoop* loop) {
    furi_check(loop);
    host_sync_lock();
    furi_check(!loop->running);
    loop->running = true;
    bool ticking = loop->tick && loop->tick_period && loop->tick_period != FuriWaitForever;
    struct timespec next_tick = ticking ? host_deadline(loop->tick_period) : (struct timespec){0};
    while(!loop->stopped) {
        Subscription* ready = loop->subscriptions;
        while(ready && ready->queue->count == 0) ready = ready->next;
        if(ticking && host_time_compare(host_deadline(0), next_tick) >= 0) {
            FuriEventLoopTickCallback callback = loop->tick;
            void* context = loop->tick_context;
            next_tick = host_deadline(loop->tick_period);
            host_sync_unlock();
            callback(context);
            host_sync_lock();
        } else if(ready) {
            FuriEventLoopEventCallback callback = ready->callback;
            FuriMessageQueue* queue = ready->queue;
            void* context = ready->context;
            host_sync_unlock();
            callback(queue, context);
            host_sync_lock();
        } else {
            int result = host_sync_wait(ticking ? &next_tick : NULL);
            furi_check(result == 0 || result == ETIMEDOUT);
        }
    }
    loop->running = false;
    loop->stopped = false;
    host_sync_unlock();
}

void furi_event_loop_stop(FuriEventLoop* loop) {
    furi_check(loop);
    host_sync_lock();
    loop->stopped = true;
    host_sync_notify();
    host_sync_unlock();
}

void host_event_loop_reset_shutdown(void) {
    host_sync_lock();
    furi_check(!loops);
    shutdown_requested = false;
    host_sync_unlock();
}

void host_event_loop_request_shutdown(void) {
    host_sync_lock();
    shutdown_requested = true;
    for(FuriEventLoop* loop = loops; loop; loop = loop->next) loop->stopped = true;
    host_sync_notify();
    host_sync_unlock();
}
