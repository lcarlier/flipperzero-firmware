#pragma once

#include "host_backend.h"
#include <sys/types.h>

/* In-process runtime for unit tests that inspect firmware records directly. */
HostGui* host_gui_start_local(HostApplication application);
pid_t host_gui_child_pid(HostGui* host);
int host_gui_child_socket(HostGui* host);
bool host_gui_desktop_active(HostGui* host);
