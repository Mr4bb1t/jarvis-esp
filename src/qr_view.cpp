#include "qr_view.h"

#include <Arduino.h>
#include <string.h>

#include "qrcodegen.h"

namespace {
constexpr int QR_MAX_BYTES = qrcodegen_BUFFER_LEN_FOR_VERSION(10);

struct QrData {
    lv_obj_t *obj = nullptr;
    uint8_t code[QR_MAX_BYTES] = {};
    int modules = 0;
    bool valid = false;
};

QrData *dataOf(lv_obj_t *obj) {
    return static_cast<QrData *>(lv_obj_get_user_data(obj));
}

void draw_qr(lv_event_t *event) {
    lv_obj_t *obj = static_cast<lv_obj_t *>(lv_event_get_target(event));
    QrData *data = dataOf(obj);
    if (data == nullptr || !data->valid || data->modules <= 0) {
        return;
    }

    lv_draw_ctx_t *ctx = lv_event_get_draw_ctx(event);
    if (ctx == nullptr) {
        return;
    }

    lv_area_t coords;
    lv_obj_get_coords(obj, &coords);
    const int width = coords.x2 - coords.x1 + 1;
    const int height = coords.y2 - coords.y1 + 1;

    // Fundo branco do QR (o quiet zone tambem usa a tela branca ao redor).
    lv_draw_rect_dsc_t bg;
    lv_draw_rect_dsc_init(&bg);
    bg.bg_color = lv_color_white();
    bg.bg_opa = LV_OPA_COVER;
    bg.radius = 0;
    bg.border_width = 0;
    lv_draw_rect(ctx, &bg, &coords);

    // A tela em volta do QR tambem e branca, entao uma margem interna menor
    // mantem o quiet zone e permite modulos maiores em 240x320.
    int modulePx = (width < height ? width : height) / (data->modules + 2);
    if (modulePx < 1) {
        modulePx = 1;
    }
    int total = modulePx * data->modules;
    int offset = ((width < height ? width : height) - total) / 2;
    if (modulePx > 1 && offset < 16) {
        --modulePx;
        total = modulePx * data->modules;
        offset = ((width < height ? width : height) - total) / 2;
    }

    lv_draw_rect_dsc_t fg;
    lv_draw_rect_dsc_init(&fg);
    fg.bg_color = lv_color_black();
    fg.bg_opa = LV_OPA_COVER;
    fg.radius = 0;
    fg.border_width = 0;

    const int originX = coords.x1 + offset;
    const int originY = coords.y1 + offset;

    for (int y = 0; y < data->modules; ++y) {
        for (int x = 0; x < data->modules; ++x) {
            if (!qrcodegen_getModule(data->code, x, y)) {
                continue;
            }
            lv_area_t area;
            area.x1 = originX + x * modulePx;
            area.y1 = originY + y * modulePx;
            area.x2 = area.x1 + modulePx - 1;
            area.y2 = area.y1 + modulePx - 1;
            lv_draw_rect(ctx, &fg, &area);
        }
    }
}

void delete_qr(lv_event_t *event) {
    QrData *data = static_cast<QrData *>(lv_event_get_user_data(event));
    if (data != nullptr) {
        lv_mem_free(data);
    }
}
}  // namespace

lv_obj_t *qr_view_create(lv_obj_t *parent, uint16_t size) {
    lv_obj_t *obj = lv_obj_create(parent);
    lv_obj_set_size(obj, size, size);
    lv_obj_clear_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(obj, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_opa(obj, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(obj, 0, 0);
    lv_obj_set_style_pad_all(obj, 0, 0);
    lv_obj_set_style_radius(obj, 0, 0);
    lv_obj_set_style_shadow_width(obj, 0, 0);

    QrData *data = static_cast<QrData *>(lv_mem_alloc(sizeof(QrData)));
    if (data == nullptr) {
        Serial.println("[qr] sem memoria para o QR");
        return obj;
    }
    memset(data, 0, sizeof(QrData));
    data->obj = obj;
    lv_obj_set_user_data(obj, data);

    lv_obj_add_event_cb(obj, draw_qr, LV_EVENT_DRAW_MAIN, data);
    lv_obj_add_event_cb(obj, delete_qr, LV_EVENT_DELETE, data);
    return obj;
}

bool qr_view_set_text(lv_obj_t *canvas, const char *text) {
    if (canvas == nullptr || text == nullptr) {
        return false;
    }

    QrData *data = dataOf(canvas);
    if (data == nullptr) {
        return false;
    }

    uint8_t temp[QR_MAX_BYTES];
    Serial.printf("[qr] payload: %s\n", text);
    if (!qrcodegen_encodeText(text, temp, data->code, qrcodegen_Ecc_LOW, 1,
                              10, qrcodegen_Mask_AUTO, false)) {
        Serial.printf("[qr] falha ao gerar QR (%u chars)\n",
                      static_cast<unsigned>(strlen(text)));
        data->valid = false;
        return false;
    }

    data->modules = qrcodegen_getSize(data->code);
    data->valid = true;
    Serial.printf("[qr] gerado: %d modulos (%u chars)\n", data->modules,
                  static_cast<unsigned>(strlen(text)));
    lv_obj_invalidate(canvas);
    return true;
}
