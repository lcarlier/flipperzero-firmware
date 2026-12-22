#pragma once

#include "furi_hal_rtc.h"
#include <furi_hal_version.h>
#include <furi_hal_crypto.h>

typedef struct {
    const char* StackTypeString;
} BleGlueC2Info;

uint32_t furi_hal_random_get(void);
const char* furi_hal_region_get_name(void);
void furi_hal_info_get_api_version(uint16_t* major, uint16_t* minor);
