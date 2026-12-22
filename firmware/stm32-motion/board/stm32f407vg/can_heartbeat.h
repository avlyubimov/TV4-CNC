#pragma once

#include <stdbool.h>
#include <stdint.h>

bool tv4_f407_can_start(void);
void tv4_f407_can_poll(uint32_t now_ms);
