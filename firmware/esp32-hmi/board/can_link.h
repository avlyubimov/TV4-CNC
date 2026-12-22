#pragma once

#include <stdbool.h>

/* Startup only. Online is a nonblocking copy of the worker's state. */
bool tv4_hmi_can_start(void);
bool tv4_hmi_can_online(void);
