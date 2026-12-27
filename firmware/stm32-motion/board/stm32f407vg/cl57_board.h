#pragma once
#include <stdbool.h>
#include <stdint.h>

void cl57_pins_idle(void);
void cl57_board_init(uint32_t boots);
void cl57_inhibit(void);
void cl57_board_poll(uint32_t now_ms);
void cl57_timer_irq(void);
