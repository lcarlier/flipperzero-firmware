#define _POSIX_C_SOURCE 200809L
#include "furi.h"
#include "furi_hal.h"

#include <time.h>
#include <stdlib.h>
#include <toolbox/version.h>

static uint32_t rtc_flags;
static uint32_t rtc_fault_data;
static uint32_t rtc_pin_fails;
static uint32_t rtc_pin_value;
static DateTime rtc_datetime;

void furi_hal_rtc_set_flag(FuriHalRtcFlag flag) {
    rtc_flags |= (uint32_t)flag;
}

void furi_hal_rtc_reset_flag(FuriHalRtcFlag flag) {
    rtc_flags &= ~(uint32_t)flag;
}

bool furi_hal_rtc_is_flag_set(FuriHalRtcFlag flag) {
    return (rtc_flags & (uint32_t)flag) != 0;
}

FuriHalRtcBootMode furi_hal_rtc_get_boot_mode(void) {
    return FuriHalRtcBootModeNormal;
}

FuriHalRtcHeapTrackMode furi_hal_rtc_get_heap_track_mode(void) {
    return FuriHalRtcHeapTrackModeNone;
}

void furi_hal_rtc_get_datetime(DateTime* datetime) {
    furi_check(datetime);
    if(rtc_datetime.year) {
        *datetime = rtc_datetime;
        return;
    }
    time_t now = time(NULL);
    struct tm broken_down;
    furi_check(gmtime_r(&now, &broken_down));
    datetime->hour = (uint8_t)broken_down.tm_hour;
    datetime->minute = (uint8_t)broken_down.tm_min;
    datetime->second = (uint8_t)broken_down.tm_sec;
    datetime->day = (uint8_t)broken_down.tm_mday;
    datetime->month = (uint8_t)(broken_down.tm_mon + 1);
    datetime->year = (uint16_t)(broken_down.tm_year + 1900);
    datetime->weekday = (uint8_t)(broken_down.tm_wday ? broken_down.tm_wday : 7);
}

void furi_hal_rtc_set_datetime(DateTime* datetime) {
    furi_check(datetime);
    rtc_datetime = *datetime;
}

void furi_hal_rtc_set_fault_data(uint32_t value) {
    rtc_fault_data = value;
}

uint32_t furi_hal_rtc_get_fault_data(void) {
    return rtc_fault_data;
}

void furi_hal_rtc_set_pin_fails(uint32_t value) {
    rtc_pin_fails = value;
}

uint32_t furi_hal_rtc_get_pin_fails(void) {
    return rtc_pin_fails;
}

void furi_hal_rtc_set_pin_value(uint32_t value) {
    rtc_pin_value = value;
}

uint32_t furi_hal_rtc_get_pin_value(void) {
    return rtc_pin_value;
}

uint32_t furi_hal_rtc_get_timestamp(void) {
    return (uint32_t)time(NULL);
}

uint32_t furi_hal_random_get(void) {
    return (uint32_t)rand();
}

bool furi_hal_version_do_i_belong_here(void) {
    return true;
}

uint8_t furi_hal_version_get_hw_version(void) {
    return 1;
}

uint8_t furi_hal_version_get_hw_target(void) {
    return 7;
}

uint8_t furi_hal_version_get_hw_body(void) {
    return 1;
}

uint8_t furi_hal_version_get_hw_connect(void) {
    return 1;
}

const char* furi_hal_version_get_hw_region_name(void) {
    return "World";
}

const char* furi_hal_version_get_name_ptr(void) {
    return "Host";
}

const struct Version* furi_hal_version_get_firmware_version(void) {
    return NULL;
}

const Version* version_get(void) {
    return NULL;
}

const char* version_get_version(const Version* version) {
    (void)version;
    return "host simulation";
}

const char* version_get_builddate(const Version* version) {
    (void)version;
    return "desktop";
}

const char* version_get_githash(const Version* version) {
    (void)version;
    return "unknown";
}

const char* version_get_gitbranch(const Version* version) {
    (void)version;
    return "host";
}

uint8_t version_get_target(const Version* version) {
    (void)version;
    return 0;
}

bool version_get_dirty_flag(const Version* version) {
    (void)version;
    return false;
}

const char* furi_hal_region_get_name(void) {
    return "World";
}

void furi_hal_info_get_api_version(uint16_t* major, uint16_t* minor) {
    if(major) *major = 0;
    if(minor) *minor = 0;
}
