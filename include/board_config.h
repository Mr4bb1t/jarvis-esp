#pragma once

#include <Arduino.h>
#include <lvgl.h>

#include "es3c28p_pins.h"

/* -------------------------------------------------------------------------- */
/* Tela                                                                       */
/* -------------------------------------------------------------------------- */
#define UI_SCREEN_W 240
#define UI_SCREEN_H 320
#define UI_STATUS_H 30

/* -------------------------------------------------------------------------- */
/* Cores                                                                      */
/* -------------------------------------------------------------------------- */
#define C_BG_TOP      lv_color_hex(0xFFFFFF)
#define C_BG_BOTTOM   lv_color_hex(0xFFFFFF)
#define C_CARD        lv_color_hex(0xFFFFFF)
#define C_CARD_HI     lv_color_hex(0xF2F4F7)
#define C_FIELD       lv_color_hex(0xF7F8FA)
#define C_LINE        lv_color_hex(0xE3E7EC)
#define C_CYAN        lv_color_hex(0x2563EB)  /* acento principal (azul) */
#define C_CYAN_SOFT   lv_color_hex(0x3B82F6)
#define C_BLUE_TINT   lv_color_hex(0xEFF6FF)
#define C_VIOLET      lv_color_hex(0x1E40AF)
#define C_TEXT        lv_color_hex(0x0B0F17)
#define C_MUTED       lv_color_hex(0x6B7280)
#define C_DIM         lv_color_hex(0x9CA3AF)
#define C_GREEN       lv_color_hex(0x10B981)
#define C_RED         lv_color_hex(0xEF4444)
#define C_AMBER       lv_color_hex(0xF59E0B)
#define C_WHITE       lv_color_hex(0xFFFFFF)
#define C_PRESSED     lv_color_hex(0x1D4ED8)

/* -------------------------------------------------------------------------- */
/* Touch FT6336G                                                              */
/* -------------------------------------------------------------------------- */
/*
 * Caso o toque apareca espelhado ou com eixos trocados, ajuste os defines
 * abaixo e recompile. O padrao cobre a montagem retrato de fabrica.
 */
#define TOUCH_SWAP_XY 0
#define TOUCH_MIRROR_X 0
#define TOUCH_MIRROR_Y 0
