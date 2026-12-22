#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>

#include "compat/furi.h"
#include "compat/furi_hal.h"

#include <power/power_service/power.h>
#include <storage/storage.h>

void host_desktop_services_init(void);

typedef struct {
    FuriMutex* mutex;
    pthread_barrier_t locked;
    pthread_barrier_t release;
} LockTest;

static void* hold_mutex(void* context) {
    LockTest* test = context;
    furi_check(furi_mutex_acquire(test->mutex, FuriWaitForever) == FuriStatusOk);
    pthread_barrier_wait(&test->locked);
    pthread_barrier_wait(&test->release);
    furi_check(furi_mutex_release(test->mutex) == FuriStatusOk);
    return NULL;
}

typedef struct {
    FuriEventLoop* loop;
    FuriMessageQueue* queue;
    unsigned received;
    unsigned ticks;
} EventTest;

static void on_queue(FuriEventLoopObject* object, void* context) {
    EventTest* test = context;
    unsigned value = 0;
    furi_check(object == test->queue);
    furi_check(furi_message_queue_get(test->queue, &value, 0) == FuriStatusOk);
    furi_check(value == ++test->received);
    if(test->received == 2) furi_event_loop_stop(test->loop);
}

static void on_tick(void* context) {
    EventTest* test = context;
    if(++test->ticks == 2) furi_event_loop_stop(test->loop);
}

static void* send_events(void* context) {
    EventTest* test = context;
    for(unsigned value = 1; value <= 2; ++value) {
        furi_check(furi_message_queue_put(test->queue, &value, FuriWaitForever) == FuriStatusOk);
    }
    return NULL;
}

static void* wait_flags(void* context) {
    FuriMessageQueue* queue = context;
    FuriThreadId id = furi_thread_get_current_id();
    furi_check(furi_message_queue_put(queue, &id, FuriWaitForever) == FuriStatusOk);
    uint32_t flags = furi_thread_flags_wait(3, FuriFlagWaitAll | FuriFlagNoClear, 1000);
    furi_check((flags & 3) == 3);
    furi_check((furi_thread_flags_clear(1) & 3) == 3);
    furi_check((furi_thread_flags_wait(2, FuriFlagWaitAny, 0) & 2) == 2);
    furi_check(furi_thread_flags_wait(2, FuriFlagWaitAny, 0) == FuriFlagErrorResource);
    return NULL;
}

static void on_message(const void* message, void* context) {
    *(unsigned*)context += *(const unsigned*)message;
}

static void on_timer(void* context) {
    unsigned value = 42;
    furi_check(furi_message_queue_put(context, &value, 0) == FuriStatusOk);
}

typedef struct {
    FuriTimer* timer;
    FuriMessageQueue* events;
    pthread_barrier_t entered;
    pthread_barrier_t release;
} TimerTest;

static void on_timer_stop(void* context) {
    TimerTest* test = context;
    furi_check(furi_timer_stop(test->timer) == FuriStatusOk);
    unsigned event = 1;
    furi_check(furi_message_queue_put(test->events, &event, 0) == FuriStatusOk);
}

static void on_timer_block(void* context) {
    TimerTest* test = context;
    pthread_barrier_wait(&test->entered);
    pthread_barrier_wait(&test->release);
}

static void* free_timer(void* context) {
    TimerTest* test = context;
    unsigned event = 1;
    furi_check(furi_message_queue_put(test->events, &event, 0) == FuriStatusOk);
    furi_timer_free(test->timer);
    event = 2;
    furi_check(furi_message_queue_put(test->events, &event, FuriWaitForever) == FuriStatusOk);
    return NULL;
}

static int32_t unused_thread_callback(void* context) {
    (void)context;
    return 0;
}

int main(void) {
    FuriSemaphore* semaphore = furi_semaphore_alloc(1, 0);
    furi_check(furi_semaphore_get_count(semaphore) == 0);
    furi_check(furi_semaphore_get_space(semaphore) == 1);
    furi_check(furi_semaphore_acquire(semaphore, 0) == FuriStatusErrorResource);
    furi_check(furi_semaphore_release(semaphore) == FuriStatusOk);
    furi_check(furi_semaphore_release(semaphore) == FuriStatusErrorResource);
    furi_check(furi_semaphore_acquire(semaphore, 0) == FuriStatusOk);
    furi_semaphore_free(semaphore);

    FuriThread* configured_thread = furi_thread_alloc();
    furi_check(furi_thread_get_state(configured_thread) == FuriThreadStateStopped);
    furi_thread_set_name(configured_thread, "adapter-test");
    furi_thread_set_stack_size(configured_thread, 4096);
    furi_thread_set_callback(configured_thread, unused_thread_callback);
    furi_thread_start(configured_thread);
    furi_thread_join(configured_thread);
    furi_check(furi_thread_get_state(configured_thread) == FuriThreadStateStopped);
    furi_thread_free(configured_thread);

    uint8_t total_keys = UINT8_MAX;
    uint8_t valid_keys = UINT8_MAX;
    furi_check(furi_hal_crypto_enclave_verify(&total_keys, &valid_keys));
    furi_check(total_keys == 0 && valid_keys == 0);
    furi_check(furi_hal_rtc_get_boot_mode() == FuriHalRtcBootModeNormal);
    furi_check(!furi_hal_rtc_is_flag_set(FuriHalRtcFlagLock));

    host_desktop_services_init();
    Storage* storage = furi_record_open(RECORD_STORAGE);
    furi_check(storage_sd_status(storage) == FSE_NOT_READY);
    furi_check(!storage_file_exists(storage, "/int/host-test"));
    File* absent_file = storage_file_alloc(storage);
    furi_check(storage_file_get_error(absent_file) == FSE_NOT_READY);
    furi_check(!storage_file_open(absent_file, "/int/host-test", FSAM_READ, FSOM_OPEN_EXISTING));
    furi_check(storage_file_get_error(absent_file) == FSE_NOT_READY);
    furi_check(storage_file_write(absent_file, "x", 1) == 0);
    furi_check(storage_file_get_error(absent_file) == FSE_NOT_READY);
    storage_file_free(absent_file);
    furi_record_close(RECORD_STORAGE);
    Power* power = furi_record_open(RECORD_POWER);
    furi_check(power_is_battery_healthy(power));
    furi_check(power_get_pubsub(power));
    power_enable_otg(power, true);
    furi_check(power_is_otg_enabled(power));
    power_enable_otg(power, false);
    furi_record_close(RECORD_POWER);

    unsigned char* memory = malloc(16);
    for(size_t i = 0; i < 16; ++i) furi_check(memory[i] == 0);
    free(memory);

    FuriMutex* recursive = furi_mutex_alloc(FuriMutexTypeRecursive);
    furi_check(furi_mutex_acquire(recursive, 0) == FuriStatusOk);
    furi_check(furi_mutex_acquire(recursive, 0) == FuriStatusOk);
    furi_check(furi_mutex_release(recursive) == FuriStatusOk);
    furi_check(furi_mutex_release(recursive) == FuriStatusOk);
    furi_check(furi_mutex_release(recursive) == FuriStatusErrorResource);
    furi_mutex_free(recursive);

    LockTest test = {.mutex = furi_mutex_alloc(FuriMutexTypeNormal)};
    furi_check(pthread_barrier_init(&test.locked, NULL, 2) == 0);
    furi_check(pthread_barrier_init(&test.release, NULL, 2) == 0);
    pthread_t thread;
    furi_check(pthread_create(&thread, NULL, hold_mutex, &test) == 0);
    pthread_barrier_wait(&test.locked);
    furi_check(furi_mutex_acquire(test.mutex, 0) == FuriStatusErrorResource);
    furi_check(furi_mutex_acquire(test.mutex, 5) == FuriStatusErrorTimeout);
    furi_check(furi_mutex_release(test.mutex) == FuriStatusErrorResource);
    pthread_barrier_wait(&test.release);
    furi_check(pthread_join(thread, NULL) == 0);
    furi_check(pthread_barrier_destroy(&test.locked) == 0);
    furi_check(pthread_barrier_destroy(&test.release) == 0);
    furi_mutex_free(test.mutex);

    EventTest events = {
        .queue = furi_message_queue_alloc(1, sizeof(unsigned)),
        .loop = furi_event_loop_alloc(),
    };
    unsigned value = 7;
    furi_check(furi_message_queue_get(events.queue, &value, 0) == FuriStatusErrorResource);
    furi_check(furi_message_queue_get(events.queue, &value, 5) == FuriStatusErrorTimeout);
    furi_check(furi_message_queue_put(events.queue, NULL, 0) == FuriStatusErrorParameter);
    furi_check(furi_message_queue_put(events.queue, &value, 0) == FuriStatusOk);
    furi_check(furi_message_queue_put(events.queue, &value, 0) == FuriStatusErrorResource);
    furi_check(furi_message_queue_put(events.queue, &value, 5) == FuriStatusErrorTimeout);
    furi_check(furi_message_queue_get(events.queue, &value, 0) == FuriStatusOk && value == 7);
    furi_event_loop_subscribe_message_queue(
        events.loop, events.queue, FuriEventLoopEventIn, on_queue, &events);
    furi_check(pthread_create(&thread, NULL, send_events, &events) == 0);
    furi_event_loop_run(events.loop);
    furi_check(pthread_join(thread, NULL) == 0);
    furi_check(events.received == 2);
    furi_event_loop_unsubscribe(events.loop, events.queue);
    furi_event_loop_tick_set(events.loop, 2, on_tick, &events);
    furi_event_loop_run(events.loop);
    furi_check(events.ticks == 2);
    furi_event_loop_free(events.loop);
    furi_message_queue_free(events.queue);

    FuriMessageQueue* ids = furi_message_queue_alloc(1, sizeof(FuriThreadId));
    furi_check(pthread_create(&thread, NULL, wait_flags, ids) == 0);
    FuriThreadId id = NULL;
    furi_check(furi_message_queue_get(ids, &id, 1000) == FuriStatusOk);
    furi_check((furi_thread_flags_set(id, 1) & 1) == 1);
    furi_check((furi_thread_flags_set(id, 2) & 3) == 3);
    furi_check(pthread_join(thread, NULL) == 0);
    furi_message_queue_free(ids);

    unsigned sum = 0;
    FuriPubSub* pubsub = furi_pubsub_alloc();
    FuriPubSubSubscription* subscription = furi_pubsub_subscribe(pubsub, on_message, &sum);
    value = 3;
    furi_pubsub_publish(pubsub, &value);
    furi_check(sum == 3);
    furi_pubsub_unsubscribe(pubsub, subscription);
    furi_pubsub_free(pubsub);

    furi_record_create("host-test", &sum);
    furi_check(furi_record_open("host-test") == &sum);
    furi_check(!furi_record_destroy("host-test"));
    furi_record_close("host-test");
    furi_check(furi_record_destroy("host-test"));

    FuriMessageQueue* timer_queue = furi_message_queue_alloc(1, sizeof(unsigned));
    FuriTimer* timer = furi_timer_alloc(on_timer, FuriTimerTypeOnce, timer_queue);
    furi_check(furi_kernel_get_tick_frequency() == 1000 && furi_ms_to_ticks(12) == 12);
    furi_check(furi_timer_start(timer, 10) == FuriStatusOk);
    furi_check(furi_message_queue_get(timer_queue, &value, 1000) == FuriStatusOk && value == 42);
    furi_check(!furi_timer_is_running(timer));
    furi_timer_free(timer);
    timer = furi_timer_alloc(on_timer, FuriTimerTypePeriodic, timer_queue);
    furi_check(furi_timer_start(timer, 20) == FuriStatusOk);
    furi_check(furi_message_queue_get(timer_queue, &value, 1000) == FuriStatusOk);
    furi_check(furi_timer_stop(timer) == FuriStatusOk);
    furi_timer_free(timer);
    furi_check(furi_message_queue_get(timer_queue, &value, 40) == FuriStatusErrorTimeout);

    TimerTest timer_test = {.events = timer_queue};
    timer_test.timer = furi_timer_alloc(on_timer_stop, FuriTimerTypePeriodic, &timer_test);
    furi_check(furi_timer_start(timer_test.timer, 10) == FuriStatusOk);
    furi_check(furi_message_queue_get(timer_queue, &value, 1000) == FuriStatusOk);
    furi_check(!furi_timer_is_running(timer_test.timer));
    furi_check(furi_message_queue_get(timer_queue, &value, 40) == FuriStatusErrorTimeout);
    furi_timer_free(timer_test.timer);

    furi_check(pthread_barrier_init(&timer_test.entered, NULL, 2) == 0);
    furi_check(pthread_barrier_init(&timer_test.release, NULL, 2) == 0);
    timer_test.timer = furi_timer_alloc(on_timer_block, FuriTimerTypeOnce, &timer_test);
    furi_check(furi_timer_start(timer_test.timer, 10) == FuriStatusOk);
    pthread_barrier_wait(&timer_test.entered);
    furi_check(pthread_create(&thread, NULL, free_timer, &timer_test) == 0);
    furi_check(furi_message_queue_get(timer_queue, &value, 1000) == FuriStatusOk && value == 1);
    furi_check(furi_message_queue_get(timer_queue, &value, 20) == FuriStatusErrorTimeout);
    pthread_barrier_wait(&timer_test.release);
    furi_check(furi_message_queue_get(timer_queue, &value, 1000) == FuriStatusOk && value == 2);
    furi_check(pthread_join(thread, NULL) == 0);
    furi_check(pthread_barrier_destroy(&timer_test.entered) == 0);
    furi_check(pthread_barrier_destroy(&timer_test.release) == 0);
    furi_message_queue_free(timer_queue);
    return 0;
}
