#pragma once

#include <stdint.h>
#include <stdio.h>
#include <core/string.h>

/* These firmware translation units pass int32_t to %ld on the 32-bit device. */
#define HOST_FORMAT_INT32(value) \
    ((void)sizeof(char[_Generic((value), int32_t: 1, default: -1)]), (long)(value))

#ifdef HOST_ADAPT_SNPRINTF_INT32
#define HOST_FORMAT_ONE(a) HOST_FORMAT_INT32(a)
#define HOST_FORMAT_TWO(a, b) HOST_FORMAT_INT32(a), HOST_FORMAT_INT32(b)
#define HOST_FORMAT_PICK(_1, _2, selected, ...) selected
#define HOST_FORMAT_ARGS(...) \
    HOST_FORMAT_PICK(__VA_ARGS__, HOST_FORMAT_TWO, HOST_FORMAT_ONE)(__VA_ARGS__)
#define snprintf(buffer, size, format, ...) \
    snprintf(buffer, size, format, HOST_FORMAT_ARGS(__VA_ARGS__))
#endif

#ifdef HOST_ADAPT_FURI_STRING_PRINTF_INT32
#define furi_string_printf(string, format, value) \
    furi_string_printf(string, format, HOST_FORMAT_INT32(value))
#endif
