#include "sync.h"
#include "furi.h"

static pthread_once_t sync_once = PTHREAD_ONCE_INIT;
static pthread_mutex_t sync_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t sync_condition;

static void host_sync_init(void) {
    pthread_condattr_t attr;
    furi_check(pthread_condattr_init(&attr) == 0);
    furi_check(pthread_condattr_setclock(&attr, CLOCK_MONOTONIC) == 0);
    furi_check(pthread_cond_init(&sync_condition, &attr) == 0);
    furi_check(pthread_condattr_destroy(&attr) == 0);
}

void host_sync_lock(void) {
    furi_check(pthread_once(&sync_once, host_sync_init) == 0);
    furi_check(pthread_mutex_lock(&sync_mutex) == 0);
}

void host_sync_unlock(void) {
    furi_check(pthread_mutex_unlock(&sync_mutex) == 0);
}

void host_sync_notify(void) {
    furi_check(pthread_cond_broadcast(&sync_condition) == 0);
}

int host_sync_wait(const struct timespec* deadline) {
    return deadline ? pthread_cond_timedwait(&sync_condition, &sync_mutex, deadline) :
                      pthread_cond_wait(&sync_condition, &sync_mutex);
}

struct timespec host_deadline(uint32_t milliseconds) {
    struct timespec result;
    furi_check(clock_gettime(CLOCK_MONOTONIC, &result) == 0);
    result.tv_sec += milliseconds / 1000;
    result.tv_nsec += (long)(milliseconds % 1000) * 1000000;
    if(result.tv_nsec >= 1000000000) {
        ++result.tv_sec;
        result.tv_nsec -= 1000000000;
    }
    return result;
}

int host_time_compare(struct timespec a, struct timespec b) {
    if(a.tv_sec != b.tv_sec) return a.tv_sec < b.tv_sec ? -1 : 1;
    return (a.tv_nsec > b.tv_nsec) - (a.tv_nsec < b.tv_nsec);
}
