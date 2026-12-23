#pragma once
#include <stdbool.h>
#include <stdint.h>

/* Periodic nonblocking tick by the UI owner, including while offline. */
void panel_clock_tick(bool online);
/* Zero before synchronization or after holdover expires. */
uint64_t panel_clock_read(void);
