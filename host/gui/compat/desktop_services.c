#include <furi.h>
#include <furi_hal.h>

#include <cli/cli_vcp.h>
#include <dolphin/dolphin.h>
#include <locale/locale.h>
#include <notification/notification.h>
#include <power/power_service/power.h>
#include <storage/storage.h>

struct Storage {
    FuriPubSub* events;
};

struct Dolphin {
    FuriPubSub* events;
    DolphinStats stats;
    DolphinSettings settings;
};

struct Power {
    bool battery_healthy;
    bool otg_enabled;
    FuriPubSub* events;
};

struct CliVcp {
    bool enabled;
};

static struct Storage host_storage;
static struct Dolphin host_dolphin;
static struct Power host_power = {.battery_healthy = true};
static struct CliVcp host_cli_vcp;
static uint8_t host_notification_storage;
static bool services_initialized;

void host_desktop_services_init(void) {
    furi_check(!services_initialized);
    services_initialized = true;
    host_storage.events = furi_pubsub_alloc();
    host_dolphin.events = furi_pubsub_alloc();
    host_power.events = furi_pubsub_alloc();
    host_dolphin.stats.level = 1;
    host_dolphin.stats.timestamp = furi_hal_rtc_get_timestamp();
    furi_record_create(RECORD_STORAGE, &host_storage);
    furi_record_create(RECORD_DOLPHIN, &host_dolphin);
    furi_record_create(RECORD_POWER, &host_power);
    furi_record_create(RECORD_NOTIFICATION, &host_notification_storage);
    furi_record_create(RECORD_CLI_VCP, &host_cli_vcp);
}

FuriPubSub* storage_get_pubsub(Storage* storage) {
    furi_check(storage);
    return storage->events;
}

FS_Error storage_sd_status(Storage* storage) {
    furi_check(storage);
    return FSE_NOT_READY;
}

bool storage_file_exists(Storage* storage, const char* path) {
    furi_check(storage && path);
    return false;
}

FS_Error storage_common_stat(Storage* storage, const char* path, FileInfo* fileinfo) {
    furi_check(storage && path);
    if(fileinfo) *fileinfo = (FileInfo){0};
    return FSE_NOT_EXIST;
}

FS_Error storage_common_remove(Storage* storage, const char* path) {
    furi_check(storage && path);
    return FSE_NOT_EXIST;
}

struct File {
    FS_Error error;
};

File* storage_file_alloc(Storage* storage) {
    furi_check(storage);
    File* file = malloc(sizeof(File));
    file->error = FSE_NOT_READY;
    return file;
}

void storage_file_free(File* file) {
    furi_check(file);
    free(file);
}

bool storage_file_open(File* file, const char* path, FS_AccessMode access, FS_OpenMode mode) {
    furi_check(file && path);
    (void)access;
    (void)mode;
    file->error = FSE_NOT_READY;
    return false;
}

bool storage_file_close(File* file) {
    furi_check(file);
    return false;
}

size_t storage_file_read(File* file, void* buffer, size_t size) {
    furi_check(file);
    (void)buffer;
    (void)size;
    return 0;
}

bool storage_file_eof(File* file) {
    furi_check(file);
    return true;
}

bool storage_file_seek(File* file, uint32_t offset, bool from_start) {
    furi_check(file);
    (void)offset;
    (void)from_start;
    return false;
}

uint64_t storage_file_tell(File* file) {
    furi_check(file);
    return 0;
}

bool storage_file_truncate(File* file) {
    furi_check(file);
    return false;
}

uint64_t storage_file_size(File* file) {
    furi_check(file);
    return 0;
}

size_t storage_file_write(File* file, const void* buffer, size_t size) {
    furi_check(file);
    (void)buffer;
    (void)size;
    return 0;
}

FS_Error storage_file_get_error(File* file) {
    furi_check(file);
    return file->error;
}

const char* storage_file_get_error_desc(File* file) {
    furi_check(file);
    return "host storage is not available";
}

void storage_get_next_filename(
    Storage* storage,
    const char* dirname,
    const char* filename,
    const char* fileextension,
    FuriString* nextfilename,
    uint8_t max_len) {
    furi_check(storage && dirname && filename && fileextension && nextfilename);
    (void)max_len;
    furi_string_set(nextfilename, filename);
}

FS_Error storage_common_rename(Storage* storage, const char* old_path, const char* new_path) {
    furi_check(storage && old_path && new_path);
    return FSE_NOT_READY;
}

LocaleTimeFormat locale_get_time_format(void) {
    return LocaleTimeFormat24h;
}

DolphinStats dolphin_stats(Dolphin* dolphin) {
    furi_check(dolphin);
    return dolphin->stats;
}

FuriPubSub* dolphin_get_pubsub(Dolphin* dolphin) {
    furi_check(dolphin);
    return dolphin->events;
}

void dolphin_flush(Dolphin* dolphin) {
    furi_check(dolphin);
}

void dolphin_upgrade_level(Dolphin* dolphin) {
    furi_check(dolphin);
    if(dolphin->stats.level < UINT8_MAX) ++dolphin->stats.level;
    dolphin->stats.level_up_is_pending = false;
    DolphinPubsubEvent event = DolphinPubsubEventUpdate;
    furi_pubsub_publish(dolphin->events, &event);
}

void dolphin_get_settings(Dolphin* dolphin, DolphinSettings* settings) {
    furi_check(dolphin && settings);
    *settings = dolphin->settings;
}

void dolphin_set_settings(Dolphin* dolphin, DolphinSettings* settings) {
    furi_check(dolphin && settings);
    dolphin->settings = *settings;
}

void dolphin_deed(DolphinDeed deed) {
    (void)deed;
}

void power_get_info(Power* power, PowerInfo* info) {
    furi_check(power && info);
    *info = (PowerInfo){
        .gauge_is_ok = true,
        .capacity_remaining = 1000,
        .capacity_full = 1000,
        .charge = 100,
        .health = 100,
    };
}

bool power_is_battery_healthy(Power* power) {
    furi_check(power);
    return power->battery_healthy;
}

FuriPubSub* power_get_pubsub(Power* power) {
    furi_check(power);
    return power->events;
}

void power_off(Power* power) {
    furi_check(power);
}

void power_reboot(Power* power, PowerBootMode mode) {
    furi_check(power);
    (void)mode;
}

void power_enable_low_battery_level_notification(Power* power, bool enable) {
    furi_check(power);
    (void)enable;
}

void power_enable_otg(Power* power, bool enable) {
    furi_check(power);
    power->otg_enabled = enable;
}

bool power_is_otg_enabled(Power* power) {
    furi_check(power);
    return power->otg_enabled;
}

void cli_vcp_enable(CliVcp* cli_vcp) {
    furi_check(cli_vcp);
    cli_vcp->enabled = true;
}

void cli_vcp_disable(CliVcp* cli_vcp) {
    furi_check(cli_vcp);
    cli_vcp->enabled = false;
}

void notification_message(NotificationApp* app, const NotificationSequence* sequence) {
    furi_check(app && sequence);
}

void notification_message_block(NotificationApp* app, const NotificationSequence* sequence) {
    notification_message(app, sequence);
}

void notification_internal_message(NotificationApp* app, const NotificationSequence* sequence) {
    notification_message(app, sequence);
}

void notification_internal_message_block(
    NotificationApp* app,
    const NotificationSequence* sequence) {
    notification_message(app, sequence);
}
