#pragma once

#include "lvgl.h"
#include "profile_outline.h"

/* The outline belongs to the LVGL owner. Invalidate canvas when it changes. */
void profile_preview_attach(lv_obj_t *canvas, const profile_outline *outline);
