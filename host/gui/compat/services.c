#include "furi.h"
#include "sync.h"

struct FuriPubSubSubscription {
    FuriPubSubCallback callback;
    void* context;
    FuriPubSubSubscription* next;
};

struct FuriPubSub {
    FuriMutex* mutex;
    FuriPubSubSubscription* subscriptions;
};

FuriPubSub* furi_pubsub_alloc(void) {
    FuriPubSub* pubsub = malloc(sizeof(*pubsub));
    pubsub->mutex = furi_mutex_alloc(FuriMutexTypeNormal);
    return pubsub;
}

void furi_pubsub_free(FuriPubSub* pubsub) {
    furi_check(pubsub && !pubsub->subscriptions);
    furi_mutex_free(pubsub->mutex);
    free(pubsub);
}

FuriPubSubSubscription* furi_pubsub_subscribe(
    FuriPubSub* pubsub,
    FuriPubSubCallback callback,
    void* context) {
    furi_check(pubsub && callback);
    FuriPubSubSubscription* item = malloc(sizeof(*item));
    item->callback = callback;
    item->context = context;
    furi_check(furi_mutex_acquire(pubsub->mutex, FuriWaitForever) == FuriStatusOk);
    item->next = pubsub->subscriptions;
    pubsub->subscriptions = item;
    furi_check(furi_mutex_release(pubsub->mutex) == FuriStatusOk);
    return item;
}

void furi_pubsub_unsubscribe(FuriPubSub* pubsub, FuriPubSubSubscription* subscription) {
    furi_check(pubsub && subscription);
    furi_check(furi_mutex_acquire(pubsub->mutex, FuriWaitForever) == FuriStatusOk);
    FuriPubSubSubscription** item = &pubsub->subscriptions;
    while(*item && *item != subscription) item = &(*item)->next;
    furi_check(*item);
    *item = subscription->next;
    free(subscription);
    furi_check(furi_mutex_release(pubsub->mutex) == FuriStatusOk);
}

void furi_pubsub_publish(FuriPubSub* pubsub, void* message) {
    furi_check(pubsub);
    furi_check(furi_mutex_acquire(pubsub->mutex, FuriWaitForever) == FuriStatusOk);
    for(FuriPubSubSubscription* item = pubsub->subscriptions; item; item = item->next) {
        item->callback(message, item->context);
    }
    furi_check(furi_mutex_release(pubsub->mutex) == FuriStatusOk);
}

typedef struct Record {
    char* name;
    void* data;
    size_t holders;
    struct Record* next;
} Record;

static Record* records;

static Record* record_find(const char* name) {
    for(Record* record = records; record; record = record->next) {
        if(strcmp(record->name, name) == 0) return record;
    }
    return NULL;
}

static Record* record_get_or_create(const char* name) {
    Record* record = record_find(name);
    if(!record) {
        record = malloc(sizeof(*record));
        record->name = strdup(name);
        furi_check(record->name);
        record->next = records;
        records = record;
    }
    return record;
}

void furi_record_create(const char* name, void* data) {
    furi_check(name && data);
    host_sync_lock();
    Record* record = record_get_or_create(name);
    furi_check(!record->data);
    record->data = data;
    host_sync_notify();
    host_sync_unlock();
}

bool furi_record_destroy(const char* name) {
    furi_check(name);
    host_sync_lock();
    Record** slot = &records;
    while(*slot && strcmp((*slot)->name, name) != 0) slot = &(*slot)->next;
    furi_check(*slot);
    Record* record = *slot;
    bool result = record->holders == 0;
    if(result) {
        *slot = record->next;
        free(record->name);
        free(record);
    }
    host_sync_unlock();
    return result;
}

void* furi_record_open(const char* name) {
    furi_check(name);
    host_sync_lock();
    Record* record = record_get_or_create(name);
    ++record->holders;
    while(!record->data) furi_check(host_sync_wait(NULL) == 0);
    void* data = record->data;
    host_sync_unlock();
    return data;
}

void furi_record_close(const char* name) {
    furi_check(name);
    host_sync_lock();
    Record* record = record_find(name);
    furi_check(record && record->holders);
    --record->holders;
    host_sync_unlock();
}
