#include "furi.h"
#include "sync.h"

#include <errno.h>

struct FuriSemaphore {
    uint32_t max_count;
    uint32_t count;
};

FuriSemaphore* furi_semaphore_alloc(uint32_t max_count, uint32_t initial_count) {
    furi_check(max_count && initial_count <= max_count);
    FuriSemaphore* semaphore = malloc(sizeof(*semaphore));
    semaphore->max_count = max_count;
    semaphore->count = initial_count;
    return semaphore;
}

void furi_semaphore_free(FuriSemaphore* semaphore) {
    furi_check(semaphore);
    free(semaphore);
}

FuriStatus furi_semaphore_acquire(FuriSemaphore* semaphore, uint32_t timeout) {
    if(!semaphore) return FuriStatusErrorParameter;
    struct timespec deadline = {0};
    if(timeout && timeout != FuriWaitForever) deadline = host_deadline(timeout);

    host_sync_lock();
    while(!semaphore->count) {
        if(!timeout) {
            host_sync_unlock();
            return FuriStatusErrorResource;
        }
        int result = host_sync_wait(timeout == FuriWaitForever ? NULL : &deadline);
        if(result == ETIMEDOUT && !semaphore->count) {
            host_sync_unlock();
            return FuriStatusErrorTimeout;
        }
        furi_check(result == 0 || result == ETIMEDOUT);
    }
    --semaphore->count;
    host_sync_unlock();
    return FuriStatusOk;
}

FuriStatus furi_semaphore_release(FuriSemaphore* semaphore) {
    if(!semaphore) return FuriStatusErrorParameter;
    host_sync_lock();
    if(semaphore->count == semaphore->max_count) {
        host_sync_unlock();
        return FuriStatusErrorResource;
    }
    ++semaphore->count;
    host_sync_notify();
    host_sync_unlock();
    return FuriStatusOk;
}

uint32_t furi_semaphore_get_count(FuriSemaphore* semaphore) {
    furi_check(semaphore);
    host_sync_lock();
    uint32_t count = semaphore->count;
    host_sync_unlock();
    return count;
}

uint32_t furi_semaphore_get_space(FuriSemaphore* semaphore) {
    furi_check(semaphore);
    host_sync_lock();
    uint32_t space = semaphore->max_count - semaphore->count;
    host_sync_unlock();
    return space;
}
