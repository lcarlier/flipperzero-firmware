#pragma once

#include <pthread.h>
#include <stdint.h>
#include <time.h>

void host_sync_lock(void);
void host_sync_unlock(void);
void host_sync_notify(void);
int host_sync_wait(const struct timespec* deadline);
struct timespec host_deadline(uint32_t milliseconds);
int host_time_compare(struct timespec a, struct timespec b);
