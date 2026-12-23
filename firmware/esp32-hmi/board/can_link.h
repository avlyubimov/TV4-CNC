#pragma once

#include "diagnostics.h"

/* Startup only. Online is a nonblocking copy of the worker's state. */
bool tv4_hmi_can_start(void);
bool tv4_hmi_can_online(void);
/* Same worker snapshot as the link flag. A missing driver reports unavailable. */
diag_can_snapshot tv4_hmi_can_diagnostics(void);
