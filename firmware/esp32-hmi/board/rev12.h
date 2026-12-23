#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"
#include "esp_lcd_panel_ops.h"
typedef struct { uint16_t x,y; bool pressed,valid; uint32_t ms, errors, stack_watermark; } board_touch_t;
esp_err_t board_rev12_init(esp_lcd_panel_handle_t *panel);
/* Initialize GT911 only after the first visible boot frame. */
esp_err_t board_rev12_touch_init(void);
esp_err_t board_rev12_backlight(bool on);
#if CONFIG_TV4_PROGRAM_SD
esp_err_t board_rev12_select_sd(bool selected);
#endif
#if CONFIG_TV4_CAN_HEARTBEAT
/* Startup owner only, after RGB, touch and backlight initialization. */
esp_err_t board_rev12_select_can(bool can);
#endif
/* Bounded queue snapshot, never performs I2C from the UI task. */
bool board_rev12_touch(board_touch_t *sample);
