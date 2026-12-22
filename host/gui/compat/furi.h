#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <core/core_defines.h>
#include <core/string.h>

typedef enum {
    FuriMutexTypeNormal,
    FuriMutexTypeRecursive,
} FuriMutexType;

typedef enum {
    FuriStatusOk = 0,
    FuriStatusError = -1,
    FuriStatusErrorTimeout = -2,
    FuriStatusErrorResource = -3,
    FuriStatusErrorParameter = -4,
} FuriStatus;

enum { FuriWaitForever = UINT32_MAX };
typedef struct FuriMutex FuriMutex;
typedef struct FuriSemaphore FuriSemaphore;
typedef struct FuriEventFlag FuriEventFlag;
typedef struct FuriTimer FuriTimer;
typedef void (*FuriTimerCallback)(void* context);
typedef enum {
    FuriTimerTypeOnce,
    FuriTimerTypePeriodic,
} FuriTimerType;
typedef void* FuriThreadId;
typedef struct FuriThread FuriThread;
typedef int32_t (*FuriThreadCallback)(void* context);
typedef enum {
    FuriThreadStateStopped,
    FuriThreadStateStopping,
    FuriThreadStateStarting,
    FuriThreadStateRunning,
} FuriThreadState;
typedef struct FuriPubSub FuriPubSub;
typedef struct FuriPubSubSubscription FuriPubSubSubscription;
typedef void (*FuriPubSubCallback)(const void* message, void* context);
enum {
    FuriFlagWaitAny = 0,
    FuriFlagWaitAll = 1,
    FuriFlagNoClear = 2,
    FuriFlagErrorTimeout = UINT32_MAX - 1,
    FuriFlagErrorResource = UINT32_MAX - 2,
    FuriFlagErrorParameter = UINT32_MAX - 3,
};
typedef struct FuriMessageQueue FuriMessageQueue;
typedef struct FuriEventLoop FuriEventLoop;
typedef void FuriEventLoopObject;
typedef enum {
    FuriEventLoopEventIn = 1,
} FuriEventLoopEvent;
typedef void (*FuriEventLoopEventCallback)(FuriEventLoopObject* object, void* context);
typedef void (*FuriEventLoopTickCallback)(void* context);

FuriMutex* furi_mutex_alloc(FuriMutexType type);
void furi_mutex_free(FuriMutex* mutex);
FuriStatus furi_mutex_acquire(FuriMutex* mutex, uint32_t timeout);
FuriStatus furi_mutex_release(FuriMutex* mutex);
FuriSemaphore* furi_semaphore_alloc(uint32_t max_count, uint32_t initial_count);
void furi_semaphore_free(FuriSemaphore* semaphore);
FuriStatus furi_semaphore_acquire(FuriSemaphore* semaphore, uint32_t timeout);
FuriStatus furi_semaphore_release(FuriSemaphore* semaphore);
uint32_t furi_semaphore_get_count(FuriSemaphore* semaphore);
uint32_t furi_semaphore_get_space(FuriSemaphore* semaphore);
FuriMessageQueue* furi_message_queue_alloc(uint32_t count, uint32_t size);
void furi_message_queue_free(FuriMessageQueue* queue);
FuriStatus furi_message_queue_put(FuriMessageQueue* queue, const void* message, uint32_t timeout);
FuriStatus furi_message_queue_get(FuriMessageQueue* queue, void* message, uint32_t timeout);
uint32_t furi_message_queue_get_count(FuriMessageQueue* queue);
FuriEventLoop* furi_event_loop_alloc(void);
void furi_event_loop_free(FuriEventLoop* loop);
void furi_event_loop_run(FuriEventLoop* loop);
void furi_event_loop_stop(FuriEventLoop* loop);
void furi_event_loop_tick_set(
    FuriEventLoop* loop,
    uint32_t period,
    FuriEventLoopTickCallback callback,
    void* context);
void furi_event_loop_subscribe_message_queue(
    FuriEventLoop* loop,
    FuriMessageQueue* queue,
    FuriEventLoopEvent event,
    FuriEventLoopEventCallback callback,
    void* context);
void furi_event_loop_unsubscribe(FuriEventLoop* loop, FuriEventLoopObject* object);
FuriThreadId furi_thread_get_current_id(void);
FuriThread* furi_thread_alloc_ex(
    const char* name, size_t stack_size, FuriThreadCallback callback, void* context);
FuriThread* furi_thread_alloc(void);
void furi_thread_set_name(FuriThread* thread, const char* name);
void furi_thread_set_stack_size(FuriThread* thread, size_t stack_size);
void furi_thread_set_callback(FuriThread* thread, FuriThreadCallback callback);
FuriThreadState furi_thread_get_state(FuriThread* thread);
void furi_thread_enable_heap_trace(FuriThread* thread);
void furi_thread_disable_heap_trace(FuriThread* thread);
void furi_thread_suspend(FuriThreadId thread_id);
void furi_thread_start(FuriThread* thread);
void furi_thread_join(FuriThread* thread);
void furi_thread_free(FuriThread* thread);
uint32_t furi_thread_flags_set(FuriThreadId thread_id, uint32_t flags);
uint32_t furi_thread_flags_clear(uint32_t flags);
uint32_t furi_thread_flags_wait(uint32_t flags, uint32_t options, uint32_t timeout);
uint32_t furi_kernel_get_tick_frequency(void);
uint32_t furi_ms_to_ticks(uint32_t milliseconds);
uint32_t furi_get_tick(void);
void furi_delay_tick(uint32_t ticks);
FuriTimer* furi_timer_alloc(FuriTimerCallback callback, FuriTimerType type, void* context);
void furi_timer_free(FuriTimer* timer);
FuriStatus furi_timer_start(FuriTimer* timer, uint32_t ticks);
FuriStatus furi_timer_stop(FuriTimer* timer);
uint32_t furi_timer_is_running(FuriTimer* timer);
uint32_t furi_timer_get_expire_time(FuriTimer* timer);
FuriPubSub* furi_pubsub_alloc(void);
void furi_pubsub_free(FuriPubSub* pubsub);
FuriPubSubSubscription* furi_pubsub_subscribe(
    FuriPubSub* pubsub,
    FuriPubSubCallback callback,
    void* context);
void furi_pubsub_unsubscribe(FuriPubSub* pubsub, FuriPubSubSubscription* subscription);
void furi_pubsub_publish(FuriPubSub* pubsub, void* message);
void furi_record_create(const char* name, void* data);
bool furi_record_destroy(const char* name);
void* furi_record_open(const char* name);
void furi_record_close(const char* name);
void* host_furi_malloc(size_t size);

#define furi_check(condition, ...)                                        \
    do {                                                                  \
        if(!(condition)) {                                                \
            fprintf(stderr, "Check failed: %s (%s:%d)\n", #condition,     \
                    __FILE__, __LINE__);                                  \
            abort();                                                      \
        }                                                                 \
    } while(0)
#define furi_assert(condition, ...) furi_check(condition)
#define furi_crash(...)                                                       \
    do {                                                                      \
        fprintf(stderr, "Firmware crash (%s:%d)\n", __FILE__, __LINE__);       \
        abort();                                                              \
    } while(0)

#define FURI_LOG_D(tag, format, ...) \
    fprintf(stderr, "[%s] " format "\n", tag, ##__VA_ARGS__)
#define FURI_LOG_W(tag, format, ...) FURI_LOG_D(tag, format, ##__VA_ARGS__)
#define FURI_LOG_I(tag, format, ...) FURI_LOG_D(tag, format, ##__VA_ARGS__)
#define FURI_LOG_E(tag, format, ...) FURI_LOG_D(tag, format, ##__VA_ARGS__)

#define malloc(size) host_furi_malloc(size)
