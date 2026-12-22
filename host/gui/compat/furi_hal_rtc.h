#pragma once

#include <stdbool.h>
#include <stdint.h>

#include <datetime/datetime.h>

typedef enum {
    FuriHalRtcFlagDebug = 1 << 0,
    FuriHalRtcFlagStorageFormatInternal = 1 << 1,
    FuriHalRtcFlagLock = 1 << 2,
    FuriHalRtcFlagC2Update = 1 << 3,
    FuriHalRtcFlagHandOrient = 1 << 4,
    FuriHalRtcFlagLegacySleep = 1 << 5,
    FuriHalRtcFlagStealthMode = 1 << 6,
    FuriHalRtcFlagDetailedFilename = 1 << 7,
} FuriHalRtcFlag;

typedef enum {
    FuriHalRtcBootModeNormal,
    FuriHalRtcBootModeDfu,
    FuriHalRtcBootModePreUpdate,
    FuriHalRtcBootModeUpdate,
    FuriHalRtcBootModePostUpdate,
} FuriHalRtcBootMode;

typedef enum {
    FuriHalRtcHeapTrackModeNone,
    FuriHalRtcHeapTrackModeMain,
    FuriHalRtcHeapTrackModeTree,
    FuriHalRtcHeapTrackModeAll,
} FuriHalRtcHeapTrackMode;

void furi_hal_rtc_set_flag(FuriHalRtcFlag flag);
void furi_hal_rtc_reset_flag(FuriHalRtcFlag flag);
bool furi_hal_rtc_is_flag_set(FuriHalRtcFlag flag);
FuriHalRtcBootMode furi_hal_rtc_get_boot_mode(void);
FuriHalRtcHeapTrackMode furi_hal_rtc_get_heap_track_mode(void);
void furi_hal_rtc_get_datetime(DateTime* datetime);
void furi_hal_rtc_set_datetime(DateTime* datetime);
void furi_hal_rtc_set_fault_data(uint32_t value);
uint32_t furi_hal_rtc_get_fault_data(void);
void furi_hal_rtc_set_pin_fails(uint32_t value);
uint32_t furi_hal_rtc_get_pin_fails(void);
void furi_hal_rtc_set_pin_value(uint32_t value);
uint32_t furi_hal_rtc_get_pin_value(void);
uint32_t furi_hal_rtc_get_timestamp(void);
