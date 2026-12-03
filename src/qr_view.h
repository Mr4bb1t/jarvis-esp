#pragma once

#include <lvgl.h>

lv_obj_t *qr_view_create(lv_obj_t *parent, uint16_t size = 184);
bool qr_view_set_text(lv_obj_t *canvas, const char *text);
