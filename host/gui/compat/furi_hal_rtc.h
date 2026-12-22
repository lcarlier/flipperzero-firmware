#pragma once

#include <stdbool.h>

typedef enum {
    FuriHalRtcFlagHandOrient,
} FuriHalRtcFlag;

static inline bool furi_hal_rtc_is_flag_set(FuriHalRtcFlag flag) {
    (void)flag;
    return false;
}
