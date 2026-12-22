#define _GNU_SOURCE
#include "furi.h"
#include "sync.h"

#include <errno.h>
#include <pthread.h>
#include <time.h>

struct FuriMutex {
    pthread_mutex_t mutex;
};

void* host_furi_malloc(size_t size) {
    furi_check(size > 0);
    void* memory = calloc(1, size);
    furi_check(memory);
    return memory;
}

void __furi_crash_implementation(void) {
    abort();
}

FuriMutex* furi_mutex_alloc(FuriMutexType type) {
    FuriMutex* mutex = malloc(sizeof(*mutex));
    pthread_mutexattr_t attributes;
    furi_check(pthread_mutexattr_init(&attributes) == 0);
    furi_check(type == FuriMutexTypeRecursive || type == FuriMutexTypeNormal);
    int native_type =
        type == FuriMutexTypeRecursive ? PTHREAD_MUTEX_RECURSIVE : PTHREAD_MUTEX_ERRORCHECK;
    furi_check(pthread_mutexattr_settype(&attributes, native_type) == 0);
    furi_check(pthread_mutex_init(&mutex->mutex, &attributes) == 0);
    furi_check(pthread_mutexattr_destroy(&attributes) == 0);
    return mutex;
}

void furi_mutex_free(FuriMutex* mutex) {
    furi_check(mutex);
    furi_check(pthread_mutex_destroy(&mutex->mutex) == 0);
    free(mutex);
}

FuriStatus furi_mutex_acquire(FuriMutex* mutex, uint32_t timeout) {
    furi_check(mutex);
    int result;
    if(timeout == FuriWaitForever) {
        result = pthread_mutex_lock(&mutex->mutex);
    } else if(timeout == 0) {
        result = pthread_mutex_trylock(&mutex->mutex);
    } else {
        struct timespec deadline = host_deadline(timeout);
        result = pthread_mutex_clocklock(&mutex->mutex, CLOCK_MONOTONIC, &deadline);
    }
    if(result == 0) return FuriStatusOk;
    if(result == ETIMEDOUT) return FuriStatusErrorTimeout;
    if(result == EBUSY) return FuriStatusErrorResource;
    return FuriStatusError;
}

FuriStatus furi_mutex_release(FuriMutex* mutex) {
    furi_check(mutex);
    int result = pthread_mutex_unlock(&mutex->mutex);
    if(result == 0) return FuriStatusOk;
    if(result == EPERM) return FuriStatusErrorResource;
    return FuriStatusError;
}
