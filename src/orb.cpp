#include "orb.h"

#include <Arduino.h>
#include <math.h>
#include <string.h>

#include "board_config.h"

namespace {
constexpr int PARTICLE_COUNT = 72;

struct Particle {
    float x;
    float y;
    float z;
    float size;
};

struct OrbData {
    lv_obj_t *obj = nullptr;
    lv_timer_t *timer = nullptr;
    OrbVisualState state = OrbVisualState::Idle;
    uint8_t level = 0;
    uint32_t startMs = 0;
    Particle particles[PARTICLE_COUNT];
};

lv_color_t stateColor(OrbVisualState state) {
    switch (state) {
        case OrbVisualState::Listening:
            return C_GREEN;
        case OrbVisualState::Speaking:
            return C_CYAN_SOFT;
        case OrbVisualState::Connecting:
            return C_AMBER;
        case OrbVisualState::Muted:
            return C_DIM;
        case OrbVisualState::Error:
            return C_RED;
        case OrbVisualState::Idle:
        default:
            return C_CYAN;
    }
}

void drawCircle(lv_draw_ctx_t *ctx, lv_color_t color, lv_opa_t opa, int cx,
                int cy, int radius) {
    if (radius <= 0) {
        return;
    }
    lv_draw_rect_dsc_t dsc;
    lv_draw_rect_dsc_init(&dsc);
    dsc.bg_color = color;
    dsc.bg_opa = opa;
    dsc.radius = LV_RADIUS_CIRCLE;
    dsc.border_width = 0;
    dsc.shadow_width = 0;

    lv_area_t area;
    area.x1 = cx - radius;
    area.y1 = cy - radius;
    area.x2 = cx + radius;
    area.y2 = cy + radius;
    lv_draw_rect(ctx, &dsc, &area);
}

void orb_draw_cb(lv_event_t *event) {
    OrbData *data = static_cast<OrbData *>(lv_event_get_user_data(event));
    if (data == nullptr || data->obj == nullptr) {
        return;
    }

    lv_draw_ctx_t *ctx = lv_event_get_draw_ctx(event);
    if (ctx == nullptr) {
        return;
    }

    lv_area_t coords;
    lv_obj_get_coords(data->obj, &coords);

    const int width = coords.x2 - coords.x1 + 1;
    const int height = coords.y2 - coords.y1 + 1;
    const int cx = coords.x1 + width / 2;
    const int cy = coords.y1 + height / 2;
    const float maxRadius =
        static_cast<float>(width < height ? width : height) * 0.5f - 10.0f;

    const float time = (millis() - data->startMs) / 1000.0f;
    const lv_color_t color = stateColor(data->state);

    const float base = 0.030f + static_cast<float>(data->level) * 0.0011f;
    const float amp = data->state == OrbVisualState::Speaking ? base + 0.035f
                                                              : base;
    const float speed = data->state == OrbVisualState::Speaking ? 4.4f : 2.1f;
    const float pulse = 1.0f + amp * sinf(time * speed);

    // Halo e nucleo.
    drawCircle(ctx, color, LV_OPA_10, cx, cy,
               static_cast<int>(maxRadius * 0.96f * pulse));
    drawCircle(ctx, color, LV_OPA_20, cx, cy,
               static_cast<int>(maxRadius * 0.70f * pulse));
    drawCircle(ctx, color, LV_OPA_30, cx, cy,
               static_cast<int>(maxRadius * 0.36f));

    lv_draw_arc_dsc_t arc;
    lv_draw_arc_dsc_init(&arc);
    arc.color = color;
    arc.width = 1;
    arc.opa = LV_OPA_40;
    lv_point_t center = {static_cast<lv_coord_t>(cx),
                         static_cast<lv_coord_t>(cy)};
    lv_draw_arc(ctx, &arc, &center,
                static_cast<uint16_t>(maxRadius * 0.99f), 0, 360);

    arc.opa = LV_OPA_20;
    lv_draw_arc(ctx, &arc, &center,
                static_cast<uint16_t>(maxRadius * 0.66f), 0, 360);

    const float yaw =
        time * (data->state == OrbVisualState::Speaking ? 1.35f : 0.55f);
    const float pitch = 0.38f + 0.08f * sinf(time * 0.31f);
    const float ca = cosf(yaw);
    const float sa = sinf(yaw);
    const float cb = cosf(pitch);
    const float sb = sinf(pitch);

    for (int i = 0; i < PARTICLE_COUNT; ++i) {
        const Particle &p = data->particles[i];

        const float rx = p.x * ca + p.z * sa;
        const float rz = -p.x * sa + p.z * ca;
        const float ry = p.y * cb - rz * sb;
        const float rz2 = p.y * sb + rz * cb;

        const float depth = (rz2 + 1.0f) * 0.5f;
        const float scale = 0.45f + depth * 0.95f;

        const int px = cx + static_cast<int>(rx * maxRadius * pulse);
        const int py = cy + static_cast<int>(ry * maxRadius * pulse);
        int radius = static_cast<int>(p.size * scale);
        if (radius < 1) {
            radius = 1;
        }

        const lv_opa_t opa =
            static_cast<lv_opa_t>(45 + static_cast<int>(depth * 175.0f));
        drawCircle(ctx, color, opa, px, py, radius);
    }

    // Pequenas linhas de conexao entre vizinhos dão a sensacao de malha.
    lv_draw_line_dsc_t line;
    lv_draw_line_dsc_init(&line);
    line.color = color;
    line.width = 1;
    line.opa = LV_OPA_10;
    for (int i = 0; i < PARTICLE_COUNT; i += 5) {
        const Particle &a = data->particles[i];
        const Particle &b = data->particles[(i + 3) % PARTICLE_COUNT];

        const float ax = a.x * ca + a.z * sa;
        const float az = -a.x * sa + a.z * ca;
        const float ay = a.y * cb - az * sb;

        const float bx = b.x * ca + b.z * sa;
        const float bz = -b.x * sa + b.z * ca;
        const float by = b.y * cb - bz * sb;

        lv_point_t p1 = {static_cast<lv_coord_t>(
                             cx + static_cast<int>(ax * maxRadius * pulse)),
                         static_cast<lv_coord_t>(
                             cy + static_cast<int>(ay * maxRadius * pulse))};
        lv_point_t p2 = {static_cast<lv_coord_t>(
                             cx + static_cast<int>(bx * maxRadius * pulse)),
                         static_cast<lv_coord_t>(
                             cy + static_cast<int>(by * maxRadius * pulse))};
        lv_draw_line(ctx, &line, &p1, &p2);
    }

    drawCircle(ctx, lv_color_white(), LV_OPA_60, cx, cy, 4);
}

void orb_timer_cb(lv_timer_t *timer) {
    OrbData *data = static_cast<OrbData *>(timer->user_data);
    if (data == nullptr || data->obj == nullptr) {
        return;
    }
    if (lv_obj_get_screen(data->obj) != lv_scr_act()) {
        return;
    }
    lv_obj_invalidate(data->obj);
}

void orb_delete_cb(lv_event_t *event) {
    OrbData *data = static_cast<OrbData *>(lv_event_get_user_data(event));
    if (data == nullptr) {
        return;
    }
    if (data->timer != nullptr) {
        lv_timer_del(data->timer);
        data->timer = nullptr;
    }
    lv_mem_free(data);
}
}  // namespace

lv_obj_t *orb_create(lv_obj_t *parent, lv_coord_t size) {
    lv_obj_t *obj = lv_obj_create(parent);
    lv_obj_set_size(obj, size, size);
    lv_obj_clear_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(obj, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_opa(obj, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(obj, 0, 0);
    lv_obj_set_style_outline_width(obj, 0, 0);
    lv_obj_set_style_shadow_width(obj, 0, 0);
    lv_obj_set_style_pad_all(obj, 0, 0);
    lv_obj_set_style_radius(obj, LV_RADIUS_CIRCLE, 0);

    OrbData *data = static_cast<OrbData *>(lv_mem_alloc(sizeof(OrbData)));
    if (data == nullptr) {
        return obj;
    }

    memset(data, 0, sizeof(OrbData));
    data->obj = obj;
    data->startMs = millis();
    lv_obj_set_user_data(obj, data);

    // Distribuicao de Fibonacci sobre a esfera: rapida e sem aleatoriedade.
    const float golden = 2.39996323f;
    for (int i = 0; i < PARTICLE_COUNT; ++i) {
        const float t = (static_cast<float>(i) + 0.5f) /
                        static_cast<float>(PARTICLE_COUNT);
        const float y = 1.0f - 2.0f * t;
        const float r = sqrtf(fmaxf(0.0f, 1.0f - y * y));
        const float a = golden * static_cast<float>(i);

        data->particles[i].x = r * cosf(a);
        data->particles[i].y = y;
        data->particles[i].z = r * sinf(a);
        data->particles[i].size =
            0.8f + 1.1f * (0.5f + 0.5f * sinf(static_cast<float>(i) * 2.17f));
    }

    lv_obj_add_event_cb(obj, orb_draw_cb, LV_EVENT_DRAW_MAIN, data);
    lv_obj_add_event_cb(obj, orb_delete_cb, LV_EVENT_DELETE, data);
    data->timer = lv_timer_create(orb_timer_cb, 40, data);

    return obj;
}

void orb_set_visual(lv_obj_t *orb, OrbVisualState state) {
    if (orb == nullptr) {
        return;
    }
    OrbData *data = static_cast<OrbData *>(lv_obj_get_user_data(orb));
    if (data == nullptr) {
        // O user_data do LVGL nao e usado; recuperamos pelo evento.
        return;
    }
    if (data->state != state) {
        data->state = state;
        lv_obj_invalidate(orb);
    }
}

void orb_set_level(lv_obj_t *orb, uint8_t level) {
    if (orb == nullptr) {
        return;
    }
    OrbData *data = static_cast<OrbData *>(lv_obj_get_user_data(orb));
    if (data == nullptr) {
        return;
    }
    data->level = level;
}
