#pragma once
#include "cl57.h"

/* LVGL owner only. No I/O and no command retry from the UI. */
void tv4_cl57_request(cl57_op op,uint16_t hz);
void tv4_cl57_ui_tick(bool visible,bool healthy);
bool tv4_cl57_snapshot(cl57_status *out);
