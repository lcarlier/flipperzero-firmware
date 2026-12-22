#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct HostGui HostGui;
typedef enum {
    HostApplicationMenu,
    HostApplicationViewDispatcher,
    HostApplicationNumberInput,
    HostApplicationDesktop,
} HostApplication;
typedef enum {
    HostKeyUp,
    HostKeyDown,
    HostKeyRight,
    HostKeyLeft,
    HostKeyOk,
    HostKeyBack,
    HostKeyCount,
} HostKey;

HostGui* host_gui_start(HostApplication application);
int32_t host_gui_stop(HostGui* host);
uint64_t host_gui_copy_frame(HostGui* host, uint8_t* output, size_t size);
bool host_gui_application_frame_ready(HostGui* host);
bool host_gui_application_finished(HostGui* host);
void host_gui_key(HostGui* host, HostKey key, bool pressed, uint64_t now);
void host_gui_tick(HostGui* host, uint64_t now);
void host_gui_release_keys(HostGui* host);

#ifdef __cplusplus
}
#endif
