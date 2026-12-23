#pragma once
#include <stdint.h>

/* Called only by the UI owner after station IPv4 is available. */
void panel_clock_request(void);
/* Zero before synchronization or after holdover expires. */
uint64_t panel_clock_read(void);
