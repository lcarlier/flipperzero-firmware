#include "furi.h"
#include "sync.h"

#include <errno.h>

struct FuriTimer {
    pthread_t thread;
    FuriTimerCallback callback;
    void* context;
    FuriTimerType type;
    uint32_t period;
    unsigned generation;
    struct timespec deadline;
    bool running;
    bool closing;
};

static void* timer_worker(void* context) {
    FuriTimer* timer = context;
    host_sync_lock();
    while(!timer->closing) {
        while(!timer->running && !timer->closing) furi_check(host_sync_wait(NULL) == 0);
        if(timer->closing) break;
        unsigned generation = timer->generation;
        int result = host_sync_wait(&timer->deadline);
        furi_check(result == 0 || result == ETIMEDOUT);
        if(timer->closing || !timer->running || timer->generation != generation) continue;
        if(host_time_compare(host_deadline(0), timer->deadline) < 0) continue;
        if(timer->type == FuriTimerTypeOnce) {
            timer->running = false;
        } else {
            timer->deadline = host_deadline(timer->period);
        }
        FuriTimerCallback callback = timer->callback;
        void* callback_context = timer->context;
        host_sync_unlock();
        callback(callback_context);
        host_sync_lock();
    }
    host_sync_unlock();
    return NULL;
}

FuriTimer* furi_timer_alloc(FuriTimerCallback callback, FuriTimerType type, void* context) {
    furi_check(callback && (type == FuriTimerTypeOnce || type == FuriTimerTypePeriodic));
    FuriTimer* timer = malloc(sizeof(*timer));
    timer->callback = callback;
    timer->type = type;
    timer->context = context;
    furi_check(pthread_create(&timer->thread, NULL, timer_worker, timer) == 0);
    return timer;
}

void furi_timer_free(FuriTimer* timer) {
    furi_check(timer && !pthread_equal(timer->thread, pthread_self()));
    host_sync_lock();
    timer->closing = true;
    timer->running = false;
    host_sync_notify();
    host_sync_unlock();
    furi_check(pthread_join(timer->thread, NULL) == 0);
    free(timer);
}

FuriStatus furi_timer_start(FuriTimer* timer, uint32_t ticks) {
    furi_check(timer && ticks && ticks != FuriWaitForever);
    host_sync_lock();
    furi_check(!timer->closing);
    timer->period = ticks;
    timer->deadline = host_deadline(ticks);
    timer->running = true;
    ++timer->generation;
    host_sync_notify();
    host_sync_unlock();
    return FuriStatusOk;
}

FuriStatus furi_timer_stop(FuriTimer* timer) {
    furi_check(timer);
    host_sync_lock();
    timer->running = false;
    ++timer->generation;
    host_sync_notify();
    host_sync_unlock();
    return FuriStatusOk;
}

uint32_t furi_timer_is_running(FuriTimer* timer) {
    furi_check(timer);
    host_sync_lock();
    bool running = timer->running;
    host_sync_unlock();
    return running;
}

uint32_t furi_timer_get_expire_time(FuriTimer* timer) {
    furi_check(timer);
    host_sync_lock();
    uint32_t deadline = (uint32_t)(
        (uint64_t)timer->deadline.tv_sec * 1000 + timer->deadline.tv_nsec / 1000000);
    host_sync_unlock();
    return deadline;
}
