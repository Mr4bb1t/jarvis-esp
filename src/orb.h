#pragma once

#include <lvgl.h>

enum class OrbVisualState : uint8_t {
    Idle,
    Connecting,
    Listening,
    Speaking,
    Muted,
    Error,
};

lv_obj_t *orb_create(lv_obj_t *parent, lv_coord_t size = 190);
void orb_set_visual(lv_obj_t *orb, OrbVisualState state);
void orb_set_level(lv_obj_t *orb, uint8_t level);
