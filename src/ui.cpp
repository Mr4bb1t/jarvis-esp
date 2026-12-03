#include "ui.h"

#include <Arduino.h>
#include <string.h>

#include "assistant.h"
#include "board_config.h"
#include "config_store.h"
#include "orb.h"
#include "qr_view.h"
#include "setup_portal.h"
#include "splash_image.h"
#include "wifi_manager.h"

namespace {

/* -------------------------------------------------------------------------- */
/* Estado                                                                     */
/* -------------------------------------------------------------------------- */
enum Screen : uint8_t {
    SCR_NONE,
    SCR_SPLASH,
    SCR_BOOT,
    SCR_WELCOME,
    SCR_WIFI,
    SCR_PASSWORD,
    SCR_SUCCESS,
    SCR_QR,
    SCR_CONFIG_DONE,
    SCR_ORB,
    SCR_SETTINGS,
    SCR_RESET_CONFIRM,
};

WifiManager *g_wifi = nullptr;
DeviceConfig *g_config = nullptr;
SetupPortal *g_portal = nullptr;
Assistant *g_assistant = nullptr;
Screen g_screen = SCR_NONE;

lv_obj_t *scr_splash = nullptr;
lv_obj_t *scr_boot = nullptr;
lv_obj_t *scr_welcome = nullptr;
lv_obj_t *scr_wifi = nullptr;
lv_obj_t *scr_password = nullptr;
lv_obj_t *scr_success = nullptr;
lv_obj_t *scr_qr = nullptr;
lv_obj_t *scr_done = nullptr;
lv_obj_t *scr_orb = nullptr;
lv_obj_t *scr_settings = nullptr;
lv_obj_t *scr_reset = nullptr;

lv_obj_t *splash_art = nullptr;
lv_obj_t *splash_bar = nullptr;

lv_obj_t *boot_spinner = nullptr;
lv_obj_t *boot_label = nullptr;

lv_obj_t *welcome_title = nullptr;
lv_obj_t *welcome_button = nullptr;

lv_obj_t *wifi_list = nullptr;
lv_obj_t *wifi_scan_row = nullptr;
lv_obj_t *wifi_scan_label = nullptr;
lv_obj_t *wifi_empty = nullptr;
lv_obj_t *wifi_refresh_btn = nullptr;

lv_obj_t *password_title = nullptr;
lv_obj_t *password_box = nullptr;
lv_obj_t *password_field = nullptr;
lv_obj_t *password_eye = nullptr;
lv_obj_t *password_eye_label = nullptr;
lv_obj_t *password_hint = nullptr;
lv_obj_t *password_kb = nullptr;

lv_obj_t *success_arc = nullptr;
lv_obj_t *success_check = nullptr;
lv_obj_t *success_title = nullptr;
lv_obj_t *success_ssid = nullptr;
lv_obj_t *success_ip = nullptr;
lv_obj_t *success_buttons = nullptr;

lv_obj_t *qr_canvas = nullptr;
lv_obj_t *qr_ssid = nullptr;
lv_obj_t *qr_pass = nullptr;
lv_obj_t *qr_url = nullptr;
lv_obj_t *qr_hint = nullptr;

lv_obj_t *done_icon = nullptr;
lv_obj_t *done_title = nullptr;
lv_obj_t *done_sub = nullptr;

lv_obj_t *orb_obj = nullptr;
lv_obj_t *orb_status = nullptr;
lv_obj_t *orb_user = nullptr;
lv_obj_t *orb_ai = nullptr;
lv_obj_t *orb_hint = nullptr;
lv_obj_t *orb_gear = nullptr;

lv_obj_t *settings_net = nullptr;
lv_obj_t *settings_provider = nullptr;
lv_obj_t *settings_model = nullptr;
lv_obj_t *settings_volume = nullptr;

lv_obj_t *g_conn_overlay = nullptr;
lv_timer_t *g_done_timer = nullptr;

String g_selected_ssid;
String g_pending_ssid;
String g_pending_pass;
String g_last_status;
String g_last_user;
String g_last_ai;
AssistantState g_last_assistant_state = AssistantState::Idle;
bool g_last_muted = false;
bool g_last_waiting = false;

bool g_selected_open = false;
bool g_connecting = false;
bool g_password_hidden = true;
bool g_auto_connect_attempt = false;
bool g_wifi_from_settings = false;
bool g_success_transition_pending = false;
bool g_reset_pending = false;
uint32_t g_success_at = 0;
uint32_t g_orb_ui_at = 0;

/*
 * Teclado customizado: 7 colunas x 5 linhas.
 * O teclado padrao do LVGL usa 11-13 colunas em 240 px, o que deixa as teclas
 * com ~20 px. Aqui cada tecla fica com ~32 px de largura e ~33 px de altura.
 */
static const char *kb_map_lower[] = {
    "q", "w", "e", "r", "t", "y", "u", "\n",
    "i", "o", "p", "a", "s", "d", "f", "\n",
    "g", "h", "j", "k", "l", "z", "x", "\n",
    "c", "v", "b", "n", "m", ".", "_", "\n",
    "1#", "ABC", " ", LV_SYMBOL_BACKSPACE, LV_SYMBOL_OK, ""
};

static const lv_btnmatrix_ctrl_t kb_ctrl_lower[] = {
    1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1,
    LV_KEYBOARD_CTRL_BTN_FLAGS | 1,
    LV_KEYBOARD_CTRL_BTN_FLAGS | 1,
    3,
    LV_KEYBOARD_CTRL_BTN_FLAGS | 1,
    LV_KEYBOARD_CTRL_BTN_FLAGS | 1
};

static const char *kb_map_upper[] = {
    "Q", "W", "E", "R", "T", "Y", "U", "\n",
    "I", "O", "P", "A", "S", "D", "F", "\n",
    "G", "H", "J", "K", "L", "Z", "X", "\n",
    "C", "V", "B", "N", "M", ".", "_", "\n",
    "1#", "abc", " ", LV_SYMBOL_BACKSPACE, LV_SYMBOL_OK, ""
};

static const lv_btnmatrix_ctrl_t kb_ctrl_upper[] = {
    1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1,
    LV_KEYBOARD_CTRL_BTN_FLAGS | 1,
    LV_KEYBOARD_CTRL_BTN_FLAGS | 1,
    3,
    LV_KEYBOARD_CTRL_BTN_FLAGS | 1,
    LV_KEYBOARD_CTRL_BTN_FLAGS | 1
};

static const char *kb_map_special[] = {
    "1", "2", "3", "4", "5", "6", "7", "\n",
    "8", "9", "0", "!", "?", "@", "#", "\n",
    "$", "%", "&", "*", "+", "-", "=", "\n",
    "_", ".", ",", ":", ";", "/", "\\", "\n",
    "abc", "ABC", " ", LV_SYMBOL_BACKSPACE, LV_SYMBOL_OK, ""
};

static const lv_btnmatrix_ctrl_t kb_ctrl_special[] = {
    1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1,
    LV_KEYBOARD_CTRL_BTN_FLAGS | 1,
    LV_KEYBOARD_CTRL_BTN_FLAGS | 1,
    3,
    LV_KEYBOARD_CTRL_BTN_FLAGS | 1,
    LV_KEYBOARD_CTRL_BTN_FLAGS | 1
};

/* -------------------------------------------------------------------------- */
/* Forward declarations                                                       */
/* -------------------------------------------------------------------------- */
void build_splash();
void splash_start();
void build_boot();
void build_welcome();
void build_wifi();
void build_password();
void build_success();
void build_qr();
void build_config_done();
void build_orb();
void build_settings();
void build_reset_confirm();

void show_boot();
void show_welcome();
void show_wifi(bool rescan, bool back = false);
void show_password(const String &ssid);
void show_success();
void show_qr();
void show_config_done();
void show_orb();
void show_settings();
void show_reset_confirm();
void continue_after_connect();
void start_scan_ui();
void populate_wifi();
void begin_connect(const String &ssid, const String &password);
void hide_connecting_overlay();
void show_toast(const char *message, lv_color_t color = C_TEXT,
                lv_obj_t *parent = nullptr);
void set_password_hint(const char *text, lv_color_t color);
void set_password_error(const char *text);
OrbVisualState orb_state_from_assistant(AssistantState state);
void refresh_orb_ui();

/* -------------------------------------------------------------------------- */
/* Animacoes                                                                  */
/* -------------------------------------------------------------------------- */
void anim_opa_cb(void *var, int32_t value) {
    lv_obj_set_style_opa(static_cast<lv_obj_t *>(var),
                         static_cast<lv_opa_t>(value), 0);
}

void anim_translate_y_cb(void *var, int32_t value) {
    lv_obj_set_style_translate_y(static_cast<lv_obj_t *>(var),
                                 static_cast<lv_coord_t>(value), 0);
}

void anim_translate_x_cb(void *var, int32_t value) {
    lv_obj_set_style_translate_x(static_cast<lv_obj_t *>(var),
                                 static_cast<lv_coord_t>(value), 0);
}

void anim_arc_end_cb(void *var, int32_t value) {
    lv_arc_set_angles(static_cast<lv_obj_t *>(var), 0, value);
}

void anim_bar_cb(void *var, int32_t value) {
    lv_bar_set_value(static_cast<lv_obj_t *>(var), value, LV_ANIM_OFF);
}

void intro(lv_obj_t *obj, uint32_t delay, int32_t offsetY,
           uint32_t time = 200) {
    if (obj == nullptr) {
        return;
    }

    lv_anim_del(obj, anim_opa_cb);
    lv_anim_del(obj, anim_translate_y_cb);

    lv_obj_set_style_opa(obj, LV_OPA_TRANSP, 0);
    lv_obj_set_style_translate_y(obj, offsetY, 0);

    lv_anim_t fade;
    lv_anim_init(&fade);
    lv_anim_set_var(&fade, obj);
    lv_anim_set_values(&fade, 0, 255);
    lv_anim_set_time(&fade, time);
    lv_anim_set_delay(&fade, delay);
    lv_anim_set_path_cb(&fade, lv_anim_path_ease_out);
    lv_anim_set_exec_cb(&fade, anim_opa_cb);
    lv_anim_start(&fade);

    lv_anim_t slide;
    lv_anim_init(&slide);
    lv_anim_set_var(&slide, obj);
    lv_anim_set_values(&slide, offsetY, 0);
    lv_anim_set_time(&slide, time);
    lv_anim_set_delay(&slide, delay);
    lv_anim_set_path_cb(&slide, lv_anim_path_ease_out);
    lv_anim_set_exec_cb(&slide, anim_translate_y_cb);
    lv_anim_start(&slide);
}

void shake(lv_obj_t *obj) {
    if (obj == nullptr) {
        return;
    }

    lv_anim_del(obj, anim_translate_x_cb);
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, obj);
    lv_anim_set_values(&a, 0, 6);
    lv_anim_set_time(&a, 55);
    lv_anim_set_playback_time(&a, 55);
    lv_anim_set_repeat_count(&a, 2);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_in_out);
    lv_anim_set_exec_cb(&a, anim_translate_x_cb);
    lv_anim_start(&a);
}

/* -------------------------------------------------------------------------- */
/* Helpers visuais                                                            */
/* -------------------------------------------------------------------------- */
lv_obj_t *new_screen() {
    lv_obj_t *scr = lv_obj_create(nullptr);
    lv_obj_set_size(scr, UI_SCREEN_W, UI_SCREEN_H);
    lv_obj_set_style_bg_color(scr, C_BG_TOP, 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_grad_dir(scr, LV_GRAD_DIR_NONE, 0);
    lv_obj_set_style_border_width(scr, 0, 0);
    lv_obj_set_style_pad_all(scr, 0, 0);
    lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
    return scr;
}

lv_obj_t *make_label(lv_obj_t *parent, const char *text,
                     const lv_font_t *font, lv_color_t color) {
    lv_obj_t *label = lv_label_create(parent);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, color, 0);
    lv_obj_set_style_text_letter_space(label, 0, 0);
    return label;
}

lv_obj_t *make_icon_btn(lv_obj_t *parent, const char *symbol,
                        lv_event_cb_t cb, void *userData = nullptr) {
    lv_obj_t *btn = lv_btn_create(parent);
    lv_obj_set_size(btn, 34, 34);
    lv_obj_set_style_radius(btn, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(btn, C_CARD, 0);
    lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(btn, 1, 0);
    lv_obj_set_style_border_color(btn, C_LINE, 0);
    lv_obj_set_style_border_opa(btn, 255, 0);
    lv_obj_set_style_shadow_width(btn, 0, 0);
    lv_obj_set_style_pad_all(btn, 0, 0);
    lv_obj_set_style_bg_color(btn, C_CARD_HI, LV_STATE_PRESSED);
    lv_obj_set_style_border_color(btn, C_CYAN, LV_STATE_PRESSED);

    lv_obj_t *label = make_label(btn, symbol, &lv_font_montserrat_16, C_TEXT);
    lv_obj_center(label);

    if (cb != nullptr) {
        lv_obj_add_event_cb(btn, cb, LV_EVENT_CLICKED, userData);
    }
    return btn;
}

lv_obj_t *make_primary_btn(lv_obj_t *parent, const char *text,
                           lv_event_cb_t cb, void *userData = nullptr,
                           const lv_font_t *font = &lv_font_montserrat_20,
                           bool arrow = true) {
    lv_obj_t *btn = lv_btn_create(parent);
    lv_obj_set_size(btn, 196, 50);
    lv_obj_set_style_radius(btn, 25, 0);
    lv_obj_set_style_bg_color(btn, C_CYAN, 0);
    lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(btn, 0, 0);
    lv_obj_set_style_shadow_color(btn, C_CYAN, 0);
    lv_obj_set_style_shadow_width(btn, 10, 0);
    lv_obj_set_style_shadow_spread(btn, 0, 0);
    lv_obj_set_style_shadow_opa(btn, 22, 0);
    lv_obj_set_style_pad_all(btn, 0, 0);
    lv_obj_set_style_pad_column(btn, 7, 0);
    lv_obj_set_flex_flow(btn, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(btn, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);

    lv_obj_set_style_bg_color(btn, C_PRESSED, LV_STATE_PRESSED);
    lv_obj_set_style_shadow_width(btn, 4, LV_STATE_PRESSED);
    lv_obj_set_style_translate_y(btn, 1, LV_STATE_PRESSED);

    lv_obj_t *label = make_label(btn, text, font, C_WHITE);
    if (arrow) {
        make_label(btn, LV_SYMBOL_RIGHT, &lv_font_montserrat_16, C_WHITE);
    }

    if (cb != nullptr) {
        lv_obj_add_event_cb(btn, cb, LV_EVENT_CLICKED, userData);
    }
    return btn;
}

lv_obj_t *make_ghost_btn(lv_obj_t *parent, const char *text,
                         lv_event_cb_t cb, void *userData = nullptr,
                         const lv_font_t *font = &lv_font_montserrat_14) {
    lv_obj_t *btn = lv_btn_create(parent);
    lv_obj_set_size(btn, 196, 44);
    lv_obj_set_style_radius(btn, 22, 0);
    lv_obj_set_style_bg_opa(btn, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(btn, 1, 0);
    lv_obj_set_style_border_color(btn, C_DIM, 0);
    lv_obj_set_style_border_opa(btn, 255, 0);
    lv_obj_set_style_shadow_width(btn, 0, 0);
    lv_obj_set_style_pad_all(btn, 0, 0);
    lv_obj_set_style_bg_color(btn, C_BLUE_TINT, LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, LV_STATE_PRESSED);
    lv_obj_set_style_border_color(btn, C_CYAN, LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(btn, 255, LV_STATE_PRESSED);

    lv_obj_t *label = make_label(btn, text, font, C_TEXT);
    lv_obj_center(label);

    if (cb != nullptr) {
        lv_obj_add_event_cb(btn, cb, LV_EVENT_CLICKED, userData);
    }
    return btn;
}

lv_obj_t *make_danger_btn(lv_obj_t *parent, const char *text,
                          lv_event_cb_t cb, void *userData = nullptr) {
    lv_obj_t *btn = lv_btn_create(parent);
    lv_obj_set_size(btn, 208, 34);
    lv_obj_set_style_radius(btn, 17, 0);
    lv_obj_set_style_bg_opa(btn, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(btn, 1, 0);
    lv_obj_set_style_border_color(btn, C_RED, 0);
    lv_obj_set_style_border_opa(btn, 190, 0);
    lv_obj_set_style_shadow_width(btn, 0, 0);
    lv_obj_set_style_pad_all(btn, 0, 0);
    lv_obj_set_style_bg_color(btn, C_RED, LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(btn, 20, LV_STATE_PRESSED);

    lv_obj_t *label = make_label(btn, text, &lv_font_montserrat_12, C_RED);
    lv_obj_center(label);

    if (cb != nullptr) {
        lv_obj_add_event_cb(btn, cb, LV_EVENT_CLICKED, userData);
    }
    return btn;
}

/* -------------------------------------------------------------------------- */
/* Splash                                                                     */
/* -------------------------------------------------------------------------- */
void splash_timer_cb(lv_timer_t *timer) {
    lv_timer_del(timer);

    if (g_config != nullptr && g_config->hasWifi()) {
        g_pending_ssid = g_config->wifiSsid();
        g_pending_pass = g_config->wifiPassword();
        g_auto_connect_attempt = true;
        show_boot();
        if (g_wifi != nullptr) {
            g_wifi->setAutoReconnect(true);
            g_wifi->connect(g_pending_ssid, g_pending_pass);
        }
        return;
    }

    show_welcome();
}

void build_splash() {
    scr_splash = new_screen();

    splash_art = lv_img_create(scr_splash);
    lv_img_set_src(splash_art, &splash_img);
    lv_obj_center(splash_art);
    lv_obj_set_style_opa(splash_art, LV_OPA_TRANSP, 0);
    lv_obj_clear_flag(splash_art, LV_OBJ_FLAG_CLICKABLE);

    splash_bar = lv_bar_create(scr_splash);
    lv_obj_set_size(splash_bar, 92, 2);
    lv_obj_align(splash_bar, LV_ALIGN_BOTTOM_MID, 0, -12);
    lv_bar_set_range(splash_bar, 0, 100);
    lv_bar_set_value(splash_bar, 0, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(splash_bar, C_LINE, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(splash_bar, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(splash_bar, 1, LV_PART_MAIN);
    lv_obj_set_style_bg_color(splash_bar, C_TEXT, LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(splash_bar, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_radius(splash_bar, 1, LV_PART_INDICATOR);
    lv_obj_set_style_border_width(splash_bar, 0, 0);
    lv_obj_clear_flag(splash_bar, LV_OBJ_FLAG_CLICKABLE);
}

void splash_start() {
    lv_anim_t fade;
    lv_anim_init(&fade);
    lv_anim_set_var(&fade, splash_art);
    lv_anim_set_values(&fade, 0, 255);
    lv_anim_set_time(&fade, 400);
    lv_anim_set_delay(&fade, 60);
    lv_anim_set_path_cb(&fade, lv_anim_path_ease_out);
    lv_anim_set_exec_cb(&fade, anim_opa_cb);
    lv_anim_start(&fade);

    lv_anim_t progress;
    lv_anim_init(&progress);
    lv_anim_set_var(&progress, splash_bar);
    lv_anim_set_values(&progress, 0, 100);
    lv_anim_set_time(&progress, 1000);
    lv_anim_set_delay(&progress, 150);
    lv_anim_set_path_cb(&progress, lv_anim_path_ease_in_out);
    lv_anim_set_exec_cb(&progress, anim_bar_cb);
    lv_anim_start(&progress);

    lv_timer_create(splash_timer_cb, 1600, nullptr);
}

/* -------------------------------------------------------------------------- */
/* Boot / reconexao                                                           */
/* -------------------------------------------------------------------------- */
void build_boot() {
    scr_boot = new_screen();

    lv_obj_t *title = make_label(scr_boot, "JARVIS",
                                 &lv_font_montserrat_28, C_TEXT);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 54);

    boot_spinner = lv_spinner_create(scr_boot, 900, 60);
    lv_obj_set_size(boot_spinner, 38, 38);
    lv_obj_align(boot_spinner, LV_ALIGN_CENTER, 0, -10);
    lv_obj_set_style_arc_width(boot_spinner, 3, LV_PART_MAIN);
    lv_obj_set_style_arc_color(boot_spinner, C_CYAN, LV_PART_MAIN);
    lv_obj_set_style_arc_width(boot_spinner, 3, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(boot_spinner, C_CYAN, LV_PART_INDICATOR);

    boot_label = make_label(scr_boot, "Conectando...",
                            &lv_font_montserrat_14, C_MUTED);
    lv_obj_set_width(boot_label, 220);
    lv_obj_set_style_text_align(boot_label, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_long_mode(boot_label, LV_LABEL_LONG_DOT);
    lv_obj_align(boot_label, LV_ALIGN_CENTER, 0, 42);
}

/* -------------------------------------------------------------------------- */
/* Boas-vindas                                                                */
/* -------------------------------------------------------------------------- */
void welcome_start_cb(lv_event_t *event) {
    (void)event;
    show_wifi(true);
}

void welcome_animate() {
    intro(welcome_title, 0, 6, 200);
    intro(welcome_button, 40, 8, 200);
}

void build_welcome() {
    scr_welcome = new_screen();

    welcome_title = make_label(scr_welcome, "Bem-vindo",
                               &lv_font_montserrat_28, C_TEXT);
    lv_obj_align(welcome_title, LV_ALIGN_CENTER, 0, -50);

    welcome_button = make_primary_btn(scr_welcome, "COMECAR",
                                      welcome_start_cb);
    lv_obj_set_height(welcome_button, 52);
    lv_obj_align(welcome_button, LV_ALIGN_CENTER, 0, 40);
}

/* -------------------------------------------------------------------------- */
/* Wi-Fi                                                                      */
/* -------------------------------------------------------------------------- */
void wifi_back_cb(lv_event_t *event) {
    (void)event;
    if (g_connecting) {
        if (g_wifi != nullptr) {
            g_wifi->cancelConnect();
        }
        hide_connecting_overlay();
    }
    if (g_wifi_from_settings) {
        g_wifi_from_settings = false;
        show_settings();
    } else {
        show_welcome();
    }
}

void wifi_refresh_cb(lv_event_t *event) {
    (void)event;
    start_scan_ui();
}

void create_wifi_row(uint8_t index, const WifiNetwork &net,
                     uint8_t visualIndex) {
    lv_obj_t *row = lv_obj_create(wifi_list);
    lv_obj_set_size(row, 224, 56);
    lv_obj_set_style_bg_color(row, C_CARD, 0);
    lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(row, 14, 0);
    lv_obj_set_style_border_width(row, 1, 0);
    lv_obj_set_style_border_color(row, C_LINE, 0);
    lv_obj_set_style_border_opa(row, 255, 0);
    lv_obj_set_style_pad_all(row, 0, 0);
    lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(row, C_BLUE_TINT, LV_STATE_PRESSED);
    lv_obj_set_style_border_color(row, C_CYAN, LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(row, 255, LV_STATE_PRESSED);
    lv_obj_add_event_cb(row, [](lv_event_t *event) {
        const uintptr_t value =
            reinterpret_cast<uintptr_t>(lv_event_get_user_data(event));
        if (value == 0 || g_wifi == nullptr) {
            return;
        }
        const uint8_t idx = static_cast<uint8_t>(value - 1);
        if (idx >= g_wifi->networkCount()) {
            return;
        }

        const WifiNetwork &selected = g_wifi->network(idx);
        g_selected_ssid = selected.ssid;
        g_selected_open = selected.isOpen();

        if (g_selected_open) {
            begin_connect(selected.ssid, "");
        } else {
            show_password(selected.ssid);
        }
    }, LV_EVENT_CLICKED,
        reinterpret_cast<void *>(static_cast<uintptr_t>(index + 1)));

    const int32_t rssi = net.rssi;
    uint8_t level = 1;
    if (rssi > -55) {
        level = 4;
    } else if (rssi > -67) {
        level = 3;
    } else if (rssi > -78) {
        level = 2;
    }

    lv_obj_t *bars = lv_obj_create(row);
    lv_obj_remove_style_all(bars);
    lv_obj_set_size(bars, 20, 18);
    lv_obj_set_pos(bars, 12, 19);
    lv_obj_clear_flag(bars, LV_OBJ_FLAG_CLICKABLE);

    for (uint8_t b = 0; b < 4; ++b) {
        const int16_t h = 4 + b * 4;
        lv_obj_t *bar = lv_obj_create(bars);
        lv_obj_remove_style_all(bar);
        lv_obj_set_size(bar, 3, h);
        lv_obj_set_pos(bar, b * 5, 18 - h);
        lv_obj_set_style_radius(bar, 1, 0);
        lv_obj_set_style_bg_color(bar, b < level ? C_CYAN : C_LINE, 0);
        lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
        lv_obj_clear_flag(bar, LV_OBJ_FLAG_CLICKABLE);
    }

    lv_obj_t *ssid = make_label(row, net.ssid.c_str(),
                                &lv_font_montserrat_16, C_TEXT);
    lv_obj_set_width(ssid, 146);
    lv_obj_set_pos(ssid, 44, 8);
    lv_label_set_long_mode(ssid, LV_LABEL_LONG_DOT);

    lv_obj_t *security =
        make_label(row, net.isOpen() ? "ABERTA" : "PROTEGIDA",
                   &lv_font_montserrat_12,
                   net.isOpen() ? C_GREEN : C_MUTED);
    lv_obj_set_pos(security, 44, 31);

    lv_obj_t *chevron =
        make_label(row, LV_SYMBOL_RIGHT, &lv_font_montserrat_16, C_DIM);
    lv_obj_align(chevron, LV_ALIGN_RIGHT_MID, -12, 0);

    intro(row, visualIndex * 18, 8, 180);
}

void start_scan_ui() {
    if (g_wifi == nullptr) {
        return;
    }

    lv_obj_clean(wifi_list);
    lv_obj_add_flag(wifi_empty, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(wifi_scan_row, LV_OBJ_FLAG_HIDDEN);
    lv_label_set_text(wifi_scan_label, "Procurando redes...");
    lv_obj_add_state(wifi_refresh_btn, LV_STATE_DISABLED);

    if (!g_wifi->scanAsync() && !g_wifi->scanning()) {
        lv_obj_add_flag(wifi_scan_row, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_state(wifi_refresh_btn, LV_STATE_DISABLED);
        lv_label_set_text(wifi_empty, "Nao foi possivel iniciar o scan");
        lv_obj_clear_flag(wifi_empty, LV_OBJ_FLAG_HIDDEN);
    }
}

void populate_wifi() {
    if (g_wifi == nullptr) {
        return;
    }

    lv_obj_clean(wifi_list);
    lv_obj_add_flag(wifi_scan_row, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_state(wifi_refresh_btn, LV_STATE_DISABLED);

    const uint8_t count = g_wifi->networkCount();
    if (count == 0) {
        lv_label_set_text(wifi_empty, "Nenhuma rede encontrada\nToque em atualizar");
        lv_obj_clear_flag(wifi_empty, LV_OBJ_FLAG_HIDDEN);
        return;
    }

    lv_obj_add_flag(wifi_empty, LV_OBJ_FLAG_HIDDEN);

    for (uint8_t i = 0; i < count; ++i) {
        create_wifi_row(i, g_wifi->network(i), i);
    }
}

void build_wifi() {
    scr_wifi = new_screen();

    lv_obj_t *back = make_icon_btn(scr_wifi, LV_SYMBOL_LEFT, wifi_back_cb);
    lv_obj_align(back, LV_ALIGN_TOP_LEFT, 10, 10);

    lv_obj_t *title = make_label(scr_wifi, "Redes Wi-Fi",
                                 &lv_font_montserrat_20, C_TEXT);
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, 54, 16);

    wifi_refresh_btn =
        make_icon_btn(scr_wifi, LV_SYMBOL_REFRESH, wifi_refresh_cb);
    lv_obj_align(wifi_refresh_btn, LV_ALIGN_TOP_RIGHT, -10, 10);

    lv_obj_t *sub = make_label(scr_wifi, "Selecione uma rede",
                               &lv_font_montserrat_12, C_MUTED);
    lv_obj_align(sub, LV_ALIGN_TOP_LEFT, 16, 49);

    wifi_scan_row = lv_obj_create(scr_wifi);
    lv_obj_remove_style_all(wifi_scan_row);
    lv_obj_set_size(wifi_scan_row, 204, 20);
    lv_obj_align(wifi_scan_row, LV_ALIGN_TOP_MID, 0, 76);
    lv_obj_set_flex_flow(wifi_scan_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(wifi_scan_row, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(wifi_scan_row, 8, 0);
    lv_obj_add_flag(wifi_scan_row, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(wifi_scan_row, LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *spinner = lv_spinner_create(wifi_scan_row, 900, 60);
    lv_obj_set_size(spinner, 16, 16);
    lv_obj_set_style_arc_width(spinner, 2, LV_PART_MAIN);
    lv_obj_set_style_arc_color(spinner, C_CYAN, LV_PART_MAIN);
    lv_obj_set_style_arc_width(spinner, 2, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(spinner, C_CYAN, LV_PART_INDICATOR);

    wifi_scan_label = make_label(wifi_scan_row, "Procurando redes...",
                                 &lv_font_montserrat_12, C_MUTED);

    wifi_empty = make_label(scr_wifi, "Nenhuma rede encontrada",
                            &lv_font_montserrat_14, C_MUTED);
    lv_obj_set_width(wifi_empty, 220);
    lv_obj_set_style_text_align(wifi_empty, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_line_space(wifi_empty, 4, 0);
    lv_obj_align(wifi_empty, LV_ALIGN_TOP_MID, 0, 150);
    lv_obj_add_flag(wifi_empty, LV_OBJ_FLAG_HIDDEN);

    wifi_list = lv_obj_create(scr_wifi);
    lv_obj_remove_style_all(wifi_list);
    lv_obj_set_size(wifi_list, 224, 208);
    lv_obj_align(wifi_list, LV_ALIGN_TOP_MID, 0, 100);
    lv_obj_set_flex_flow(wifi_list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(wifi_list, LV_FLEX_ALIGN_START,
                          LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(wifi_list, 8, 0);
    lv_obj_set_style_pad_bottom(wifi_list, 8, 0);
    lv_obj_set_scroll_dir(wifi_list, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(wifi_list, LV_SCROLLBAR_MODE_OFF);
    lv_obj_add_flag(wifi_list, LV_OBJ_FLAG_SCROLL_MOMENTUM);
}

/* -------------------------------------------------------------------------- */
/* Senha                                                                      */
/* -------------------------------------------------------------------------- */
void password_back_cb(lv_event_t *event) {
    (void)event;
    if (g_connecting) {
        if (g_wifi != nullptr) {
            g_wifi->cancelConnect();
        }
        hide_connecting_overlay();
    }
    show_wifi(false, true);
}

void password_eye_cb(lv_event_t *event) {
    (void)event;
    g_password_hidden = !g_password_hidden;
    lv_textarea_set_password_mode(password_field, g_password_hidden);
    lv_label_set_text(password_eye_label,
                      g_password_hidden ? LV_SYMBOL_EYE_OPEN
                                        : LV_SYMBOL_EYE_CLOSE);
}

void password_text_changed_cb(lv_event_t *event) {
    (void)event;
    lv_obj_set_style_border_color(password_box, C_CYAN, 0);
    lv_obj_set_style_border_opa(password_box, 220, 0);
    set_password_hint("Toque em OK para conectar", C_MUTED);
}

void set_password_hint(const char *text, lv_color_t color) {
    if (password_hint == nullptr) {
        return;
    }
    lv_label_set_text(password_hint, text);
    lv_obj_set_style_text_color(password_hint, color, 0);
}

void set_password_error(const char *text) {
    lv_obj_set_style_border_color(password_box, C_RED, 0);
    lv_obj_set_style_border_opa(password_box, 255, 0);
    set_password_hint(text, C_RED);
    shake(password_box);
}

void connect_selected() {
    if (g_wifi == nullptr || g_selected_ssid.isEmpty()) {
        return;
    }

    const char *password = lv_textarea_get_text(password_field);
    if (!g_selected_open && (password == nullptr || strlen(password) == 0)) {
        set_password_error("Digite a senha");
        return;
    }

    begin_connect(g_selected_ssid, password != nullptr ? String(password) : "");
}

void password_kb_cb(lv_event_t *event) {
    const lv_event_code_t code = lv_event_get_code(event);

    if (code == LV_EVENT_READY) {
        connect_selected();
    } else if (code == LV_EVENT_CANCEL) {
        password_back_cb(event);
    }
}

void build_password() {
    scr_password = new_screen();

    lv_obj_t *back =
        make_icon_btn(scr_password, LV_SYMBOL_LEFT, password_back_cb);
    lv_obj_align(back, LV_ALIGN_TOP_LEFT, 10, 10);

    lv_obj_t *header = make_label(scr_password, "Conectar",
                                  &lv_font_montserrat_20, C_TEXT);
    lv_obj_align(header, LV_ALIGN_TOP_LEFT, 54, 16);

    password_title = make_label(scr_password, "Rede",
                                &lv_font_montserrat_16, C_TEXT);
    lv_obj_set_width(password_title, 208);
    lv_obj_set_pos(password_title, 16, 47);
    lv_label_set_long_mode(password_title, LV_LABEL_LONG_DOT);

    password_box = lv_obj_create(scr_password);
    lv_obj_remove_style_all(password_box);
    lv_obj_set_size(password_box, 208, 42);
    lv_obj_set_pos(password_box, 16, 78);
    lv_obj_set_style_bg_color(password_box, C_FIELD, 0);
    lv_obj_set_style_bg_opa(password_box, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(password_box, 12, 0);
    lv_obj_set_style_border_width(password_box, 1, 0);
    lv_obj_set_style_border_color(password_box, C_LINE, 0);
    lv_obj_set_style_border_opa(password_box, 255, 0);
    lv_obj_clear_flag(password_box, LV_OBJ_FLAG_SCROLLABLE);

    password_field = lv_textarea_create(password_box);
    lv_obj_set_size(password_field, 168, 42);
    lv_obj_set_pos(password_field, 0, 0);
    lv_obj_set_style_bg_opa(password_field, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(password_field, 0, 0);
    lv_obj_set_style_text_color(password_field, C_TEXT, 0);
    lv_obj_set_style_text_color(password_field, C_DIM,
                                LV_PART_TEXTAREA_PLACEHOLDER);
    lv_obj_set_style_border_color(password_field, C_CYAN, LV_PART_CURSOR);
    lv_obj_set_style_border_width(password_field, 2, LV_PART_CURSOR);
    lv_obj_set_style_text_font(password_field, &lv_font_montserrat_16, 0);
    lv_obj_set_style_pad_left(password_field, 12, 0);
    lv_obj_set_style_pad_right(password_field, 4, 0);
    lv_obj_set_style_pad_top(password_field, 9, 0);
    lv_textarea_set_one_line(password_field, true);
    lv_textarea_set_password_mode(password_field, true);
    lv_textarea_set_password_bullet(password_field, "*");
    lv_textarea_set_max_length(password_field, 64);
    lv_textarea_set_placeholder_text(password_field, "Senha do Wi-Fi");
    lv_obj_add_event_cb(password_field, password_text_changed_cb,
                        LV_EVENT_VALUE_CHANGED, nullptr);

    password_eye = lv_btn_create(password_box);
    lv_obj_set_size(password_eye, 34, 34);
    lv_obj_align(password_eye, LV_ALIGN_RIGHT_MID, -4, 0);
    lv_obj_set_style_radius(password_eye, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(password_eye, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(password_eye, 0, 0);
    lv_obj_set_style_shadow_width(password_eye, 0, 0);
    lv_obj_set_style_pad_all(password_eye, 0, 0);
    lv_obj_set_style_bg_color(password_eye, C_BLUE_TINT, LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(password_eye, LV_OPA_COVER, LV_STATE_PRESSED);
    lv_obj_add_event_cb(password_eye, password_eye_cb, LV_EVENT_CLICKED,
                        nullptr);

    password_eye_label = make_label(password_eye, LV_SYMBOL_EYE_OPEN,
                                    &lv_font_montserrat_16, C_CYAN);
    lv_obj_center(password_eye_label);

    password_hint = make_label(scr_password, "Toque em OK para conectar",
                               &lv_font_montserrat_12, C_MUTED);
    lv_obj_set_width(password_hint, 208);
    lv_obj_set_pos(password_hint, 16, 124);

    password_kb = lv_keyboard_create(scr_password);
    lv_obj_set_size(password_kb, 240, 180);
    lv_obj_align(password_kb, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_style_bg_color(password_kb, C_BG_TOP, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(password_kb, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_border_width(password_kb, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_all(password_kb, 2, LV_PART_MAIN);
    lv_obj_set_style_pad_row(password_kb, 2, LV_PART_MAIN);
    lv_obj_set_style_pad_column(password_kb, 2, LV_PART_MAIN);

    lv_obj_set_style_bg_color(password_kb, C_CARD_HI, LV_PART_ITEMS);
    lv_obj_set_style_bg_opa(password_kb, LV_OPA_COVER, LV_PART_ITEMS);
    lv_obj_set_style_text_color(password_kb, C_TEXT, LV_PART_ITEMS);
    lv_obj_set_style_text_font(password_kb, &lv_font_montserrat_14,
                               LV_PART_ITEMS);
    lv_obj_set_style_radius(password_kb, 7, LV_PART_ITEMS);
    lv_obj_set_style_border_width(password_kb, 0, LV_PART_ITEMS);
    lv_obj_set_style_shadow_width(password_kb, 0, LV_PART_ITEMS);
    lv_obj_set_style_bg_color(password_kb, C_TEXT, LV_PART_ITEMS |
                                                   LV_STATE_PRESSED);
    lv_obj_set_style_text_color(password_kb, C_WHITE, LV_PART_ITEMS |
                                                        LV_STATE_PRESSED);
    lv_obj_set_style_bg_color(password_kb, C_BLUE_TINT, LV_PART_ITEMS |
                                                         LV_STATE_CHECKED);
    lv_obj_set_style_text_color(password_kb, C_CYAN, LV_PART_ITEMS |
                                                       LV_STATE_CHECKED);

    lv_keyboard_set_map(password_kb, LV_KEYBOARD_MODE_TEXT_LOWER,
                        kb_map_lower, kb_ctrl_lower);
    lv_keyboard_set_map(password_kb, LV_KEYBOARD_MODE_TEXT_UPPER,
                        kb_map_upper, kb_ctrl_upper);
    lv_keyboard_set_map(password_kb, LV_KEYBOARD_MODE_SPECIAL,
                        kb_map_special, kb_ctrl_special);
    lv_keyboard_set_mode(password_kb, LV_KEYBOARD_MODE_TEXT_LOWER);
    lv_keyboard_set_textarea(password_kb, password_field);
    lv_obj_add_event_cb(password_kb, password_kb_cb, LV_EVENT_READY,
                        nullptr);
    lv_obj_add_event_cb(password_kb, password_kb_cb, LV_EVENT_CANCEL,
                        nullptr);
}

/* -------------------------------------------------------------------------- */
/* Sucesso                                                                    */
/* -------------------------------------------------------------------------- */
void success_wifi_cb(lv_event_t *event) {
    (void)event;
    g_success_transition_pending = false;
    show_wifi(true);
}

void success_home_cb(lv_event_t *event) {
    (void)event;
    g_success_transition_pending = false;
    if (g_wifi != nullptr && g_wifi->connected()) {
        continue_after_connect();
    } else {
        show_welcome();
    }
}

void success_animate() {
    if (success_arc == nullptr) {
        return;
    }

    lv_anim_del(success_arc, anim_arc_end_cb);
    lv_arc_set_angles(success_arc, 0, 0);

    lv_anim_t arcAnim;
    lv_anim_init(&arcAnim);
    lv_anim_set_var(&arcAnim, success_arc);
    lv_anim_set_values(&arcAnim, 0, 360);
    lv_anim_set_time(&arcAnim, 450);
    lv_anim_set_delay(&arcAnim, 80);
    lv_anim_set_path_cb(&arcAnim, lv_anim_path_ease_out);
    lv_anim_set_exec_cb(&arcAnim, anim_arc_end_cb);
    lv_anim_start(&arcAnim);

    lv_anim_del(success_check, anim_opa_cb);
    lv_obj_set_style_opa(success_check, LV_OPA_TRANSP, 0);
    lv_anim_t checkAnim;
    lv_anim_init(&checkAnim);
    lv_anim_set_var(&checkAnim, success_check);
    lv_anim_set_values(&checkAnim, 0, 255);
    lv_anim_set_time(&checkAnim, 220);
    lv_anim_set_delay(&checkAnim, 220);
    lv_anim_set_path_cb(&checkAnim, lv_anim_path_ease_out);
    lv_anim_set_exec_cb(&checkAnim, anim_opa_cb);
    lv_anim_start(&checkAnim);

    intro(success_title, 260, 6, 220);
    intro(success_ssid, 300, 6, 220);
    intro(success_ip, 330, 4, 220);
    intro(success_buttons, 370, 8, 220);
}

void build_success() {
    scr_success = new_screen();

    success_arc = lv_arc_create(scr_success);
    lv_obj_set_size(success_arc, 132, 132);
    lv_obj_align(success_arc, LV_ALIGN_TOP_MID, 0, 42);
    lv_obj_clear_flag(success_arc, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_opa(success_arc, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_border_width(success_arc, 0, LV_PART_MAIN);
    lv_obj_set_style_arc_width(success_arc, 2, LV_PART_MAIN);
    lv_obj_set_style_arc_color(success_arc, C_LINE, LV_PART_MAIN);
    lv_obj_set_style_arc_opa(success_arc, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_arc_width(success_arc, 2, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(success_arc, C_CYAN, LV_PART_INDICATOR);
    lv_obj_set_style_arc_opa(success_arc, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(success_arc, true, LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(success_arc, LV_OPA_TRANSP, LV_PART_KNOB);
    lv_obj_set_style_border_width(success_arc, 0, LV_PART_KNOB);
    lv_obj_set_style_shadow_width(success_arc, 0, LV_PART_KNOB);
    lv_arc_set_bg_angles(success_arc, 0, 360);
    lv_arc_set_angles(success_arc, 0, 0);

    success_check = lv_obj_create(scr_success);
    lv_obj_remove_style_all(success_check);
    lv_obj_set_size(success_check, 76, 76);
    lv_obj_align(success_check, LV_ALIGN_TOP_MID, 0, 70);
    lv_obj_set_style_radius(success_check, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(success_check, C_CARD, 0);
    lv_obj_set_style_bg_opa(success_check, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(success_check, 2, 0);
    lv_obj_set_style_border_color(success_check, C_CYAN, 0);
    lv_obj_set_style_border_opa(success_check, 255, 0);
    lv_obj_set_style_shadow_width(success_check, 0, 0);
    lv_obj_clear_flag(success_check, LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *check = make_label(success_check, LV_SYMBOL_OK,
                                 &lv_font_montserrat_48, C_CYAN);
    lv_obj_center(check);

    success_title = make_label(scr_success, "CONECTADO",
                               &lv_font_montserrat_28, C_TEXT);
    lv_obj_align(success_title, LV_ALIGN_TOP_MID, 0, 184);

    success_ssid = make_label(scr_success, "Rede",
                              &lv_font_montserrat_20, C_MUTED);
    lv_obj_set_width(success_ssid, 220);
    lv_obj_set_style_text_align(success_ssid, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(success_ssid, 10, 220);
    lv_label_set_long_mode(success_ssid, LV_LABEL_LONG_DOT);

    success_ip = make_label(scr_success, "0.0.0.0",
                            &lv_font_montserrat_12, C_DIM);
    lv_obj_set_width(success_ip, 220);
    lv_obj_set_style_text_align(success_ip, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(success_ip, 10, 248);

    success_buttons = lv_obj_create(scr_success);
    lv_obj_remove_style_all(success_buttons);
    lv_obj_set_size(success_buttons, 224, 40);
    lv_obj_align(success_buttons, LV_ALIGN_BOTTOM_MID, 0, -14);
    lv_obj_set_flex_flow(success_buttons, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(success_buttons, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(success_buttons, 8, 0);
    lv_obj_clear_flag(success_buttons, LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *change =
        make_ghost_btn(success_buttons, "TROCAR REDE", success_wifi_cb,
                       nullptr, &lv_font_montserrat_12);
    lv_obj_set_size(change, 104, 38);

    lv_obj_t *home =
        make_primary_btn(success_buttons, "CONTINUAR", success_home_cb,
                         nullptr, &lv_font_montserrat_14);
    lv_obj_set_size(home, 104, 38);
}

/* -------------------------------------------------------------------------- */
/* QR / configuracao pelo celular                                             */
/* -------------------------------------------------------------------------- */
void build_qr() {
    scr_qr = new_screen();

    lv_obj_t *title = make_label(scr_qr, "CONFIGURAR",
                                 &lv_font_montserrat_20, C_TEXT);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 12);

    lv_obj_t *sub =
        make_label(scr_qr, "Escaneie com a camera do celular",
                   &lv_font_montserrat_12, C_MUTED);
    lv_obj_set_width(sub, 224);
    lv_obj_set_style_text_align(sub, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(sub, LV_ALIGN_TOP_MID, 0, 38);

    qr_canvas = qr_view_create(scr_qr, 184);
    lv_obj_align(qr_canvas, LV_ALIGN_TOP_MID, 0, 60);

    qr_ssid = make_label(scr_qr, "Wi-Fi", &lv_font_montserrat_14, C_TEXT);
    lv_obj_set_width(qr_ssid, 224);
    lv_obj_set_style_text_align(qr_ssid, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(qr_ssid, LV_ALIGN_TOP_MID, 0, 250);

    qr_pass = make_label(scr_qr, "Senha", &lv_font_montserrat_12, C_MUTED);
    lv_obj_set_width(qr_pass, 224);
    lv_obj_set_style_text_align(qr_pass, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(qr_pass, LV_ALIGN_TOP_MID, 0, 268);

    qr_url = make_label(scr_qr, "http://192.168.4.1",
                        &lv_font_montserrat_14, C_CYAN);
    lv_obj_set_width(qr_url, 224);
    lv_obj_set_style_text_align(qr_url, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(qr_url, LV_ALIGN_TOP_MID, 0, 288);

    qr_hint = make_label(scr_qr, "A pagina abre sozinha ao conectar",
                         &lv_font_montserrat_12, C_DIM);
    lv_obj_set_width(qr_hint, 232);
    lv_obj_set_style_text_align(qr_hint, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(qr_hint, LV_ALIGN_TOP_MID, 0, 306);
}

void config_done_timer_cb(lv_timer_t *timer) {
    lv_timer_del(timer);
    g_done_timer = nullptr;
    show_orb();
}

void build_config_done() {
    scr_done = new_screen();

    done_icon = lv_obj_create(scr_done);
    lv_obj_remove_style_all(done_icon);
    lv_obj_set_size(done_icon, 88, 88);
    lv_obj_align(done_icon, LV_ALIGN_TOP_MID, 0, 52);
    lv_obj_set_style_radius(done_icon, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(done_icon, C_BLUE_TINT, 0);
    lv_obj_set_style_bg_opa(done_icon, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(done_icon, 2, 0);
    lv_obj_set_style_border_color(done_icon, C_GREEN, 0);
    lv_obj_set_style_border_opa(done_icon, 220, 0);
    lv_obj_clear_flag(done_icon, LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *check = make_label(done_icon, LV_SYMBOL_OK,
                                 &lv_font_montserrat_48, C_GREEN);
    lv_obj_center(check);

    done_title = make_label(scr_done, "CONFIGURADO",
                            &lv_font_montserrat_28, C_TEXT);
    lv_obj_align(done_title, LV_ALIGN_TOP_MID, 0, 166);

    done_sub = make_label(scr_done, "Seu assistente esta pronto",
                          &lv_font_montserrat_14, C_MUTED);
    lv_obj_set_width(done_sub, 220);
    lv_obj_set_style_text_align(done_sub, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(done_sub, LV_ALIGN_TOP_MID, 0, 208);

    lv_obj_t *opening = make_label(scr_done, "ABRINDO...",
                                   &lv_font_montserrat_12, C_DIM);
    lv_obj_align(opening, LV_ALIGN_BOTTOM_MID, 0, -38);
}

/* -------------------------------------------------------------------------- */
/* Esfera / assistente                                                        */
/* -------------------------------------------------------------------------- */
OrbVisualState orb_state_from_assistant(AssistantState state) {
    switch (state) {
        case AssistantState::Listening:
            return OrbVisualState::Listening;
        case AssistantState::Speaking:
            return OrbVisualState::Speaking;
        case AssistantState::Waiting:
            return OrbVisualState::Idle;
        case AssistantState::Connecting:
            return OrbVisualState::Connecting;
        case AssistantState::Muted:
            return OrbVisualState::Muted;
        case AssistantState::Error:
            return OrbVisualState::Error;
        case AssistantState::Idle:
        default:
            return OrbVisualState::Idle;
    }
}

void orb_tap_cb(lv_event_t *event) {
    (void)event;
    if (g_assistant == nullptr) {
        return;
    }
    if (g_assistant->state() == AssistantState::Waiting) {
        // Fallback: um toque tambem acorda o Jarvis, sem precisar falar.
        g_assistant->wake();
    } else {
        g_assistant->toggleMute();
    }
    g_orb_ui_at = 0;
}

void orb_settings_cb(lv_event_t *event) {
    (void)event;
    show_settings();
}

void build_orb() {
    scr_orb = new_screen();

    lv_obj_t *brand = make_label(scr_orb, "JARVIS",
                                 &lv_font_montserrat_12, C_DIM);
    lv_obj_align(brand, LV_ALIGN_TOP_LEFT, 14, 12);

    orb_gear = make_icon_btn(scr_orb, LV_SYMBOL_SETTINGS, orb_settings_cb);
    lv_obj_set_size(orb_gear, 30, 30);
    lv_obj_align(orb_gear, LV_ALIGN_TOP_RIGHT, -8, 6);

    orb_obj = orb_create(scr_orb, 190);
    lv_obj_align(orb_obj, LV_ALIGN_TOP_MID, 0, 24);
    lv_obj_add_event_cb(orb_obj, orb_tap_cb, LV_EVENT_CLICKED, nullptr);
    lv_obj_move_foreground(orb_gear);

    orb_status = make_label(scr_orb, "Ouvindo...",
                            &lv_font_montserrat_16, C_TEXT);
    lv_obj_set_width(orb_status, 224);
    lv_obj_set_height(orb_status, 20);
    lv_label_set_long_mode(orb_status, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_align(orb_status, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(orb_status, LV_ALIGN_TOP_MID, 0, 216);

    lv_obj_t *chat = lv_obj_create(scr_orb);
    lv_obj_set_size(chat, 216, 56);
    lv_obj_align(chat, LV_ALIGN_TOP_MID, 0, 238);
    lv_obj_set_style_bg_color(chat, C_CARD, 0);
    lv_obj_set_style_bg_opa(chat, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(chat, 14, 0);
    lv_obj_set_style_border_width(chat, 1, 0);
    lv_obj_set_style_border_color(chat, C_LINE, 0);
    lv_obj_set_style_border_opa(chat, 255, 0);
    lv_obj_set_style_pad_all(chat, 0, 0);
    lv_obj_clear_flag(chat, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(chat, LV_OBJ_FLAG_CLICKABLE);

    orb_user = make_label(chat, "Voce: ...", &lv_font_montserrat_12, C_MUTED);
    lv_obj_set_width(orb_user, 200);
    lv_obj_set_pos(orb_user, 8, 5);
    lv_label_set_long_mode(orb_user, LV_LABEL_LONG_DOT);

    orb_ai = make_label(chat, "IA: toque na esfera para pausar o microfone",
                        &lv_font_montserrat_12, C_TEXT);
    lv_obj_set_width(orb_ai, 200);
    lv_obj_set_height(orb_ai, 30);
    lv_obj_set_pos(orb_ai, 8, 21);
    lv_label_set_long_mode(orb_ai, LV_LABEL_LONG_DOT);

    orb_hint = make_label(scr_orb, "Toque na esfera para pausar",
                          &lv_font_montserrat_12, C_DIM);
    lv_obj_set_width(orb_hint, 232);
    lv_obj_set_style_text_align(orb_hint, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(orb_hint, LV_ALIGN_BOTTOM_MID, 0, -6);
}

void refresh_orb_ui() {
    if (g_screen != SCR_ORB || g_assistant == nullptr || orb_obj == nullptr) {
        return;
    }

    const uint32_t now = millis();
    if (g_orb_ui_at != 0 && now - g_orb_ui_at < 90) {
        return;
    }
    g_orb_ui_at = now;

    const AssistantState state = g_assistant->state();
    const bool waitingNow = state == AssistantState::Waiting;
    if (state != g_last_assistant_state) {
        g_last_assistant_state = state;
        orb_set_visual(orb_obj, orb_state_from_assistant(state));
    }

    orb_set_level(orb_obj, g_assistant->level());

    String status = g_assistant->statusText();
    if (status != g_last_status) {
        g_last_status = status;
        lv_label_set_text(orb_status, status.c_str());
    }

    if (state == AssistantState::Speaking) {
        lv_obj_set_style_text_color(orb_status, C_CYAN, 0);
    } else if (state == AssistantState::Listening) {
        lv_obj_set_style_text_color(orb_status, C_GREEN, 0);
    } else if (state == AssistantState::Waiting) {
        lv_obj_set_style_text_color(orb_status, C_CYAN, 0);
    } else if (state == AssistantState::Error) {
        lv_obj_set_style_text_color(orb_status, C_RED, 0);
    } else {
        lv_obj_set_style_text_color(orb_status, C_TEXT, 0);
    }

    String user = g_assistant->userText();
    user = user.isEmpty() ? String("Voce: ...") : String("Voce: ") + user;
    if (user != g_last_user) {
        g_last_user = user;
        lv_label_set_text(orb_user, user.c_str());
    }

    String ai = g_assistant->aiText();
    if (ai.isEmpty()) {
        ai = waitingNow ? String("IA: diga Jarvis para comecar")
                        : String("IA: ...");
    } else {
        ai = String("IA: ") + ai;
    }
    if (ai != g_last_ai) {
        g_last_ai = ai;
        lv_label_set_text(orb_ai, ai.c_str());
    }

    const bool mutedNow = g_assistant->muted();
    if (mutedNow != g_last_muted || waitingNow != g_last_waiting) {
        g_last_muted = mutedNow;
        g_last_waiting = waitingNow;
        if (mutedNow) {
            lv_label_set_text(orb_hint,
                              "Toque na esfera para voltar a ouvir");
        } else if (waitingNow) {
            lv_label_set_text(orb_hint, "Diga \"Jarvis\" para comecar");
        } else {
            lv_label_set_text(orb_hint, "Toque na esfera para pausar");
        }
    }
}

/* -------------------------------------------------------------------------- */
/* Ajustes                                                                    */
/* -------------------------------------------------------------------------- */
void refresh_settings_volume() {
    if (settings_volume == nullptr || g_config == nullptr) {
        return;
    }
    char text[24];
    snprintf(text, sizeof(text), "Volume: %u%%",
             static_cast<unsigned>(g_config->volume()));
    lv_label_set_text(settings_volume, text);
}

void settings_volume_cb(lv_event_t *event) {
    if (g_config == nullptr) {
        return;
    }
    const intptr_t delta =
        reinterpret_cast<intptr_t>(lv_event_get_user_data(event));
    int next = static_cast<int>(g_config->volume()) + static_cast<int>(delta);
    if (next < 0) {
        next = 0;
    } else if (next > 100) {
        next = 100;
    }
    g_config->saveVolume(static_cast<uint8_t>(next));
    if (g_assistant != nullptr) {
        g_assistant->setVolume(static_cast<uint8_t>(next));
    }
    refresh_settings_volume();
}

void settings_wifi_cb(lv_event_t *event) {
    (void)event;
    if (g_assistant != nullptr) {
        g_assistant->stop();
    }
    g_wifi_from_settings = true;
    show_wifi(true);
}

void settings_reset_api_cb(lv_event_t *event) {
    (void)event;
    if (g_config != nullptr) {
        g_config->clearApi();
    }
    if (g_assistant != nullptr) {
        g_assistant->stop();
    }
    if (g_portal != nullptr) {
        g_portal->stop();
    }
    show_qr();
}

void settings_back_cb(lv_event_t *event) {
    (void)event;
    show_orb();
}

void reset_reboot_timer_cb(lv_timer_t *timer) {
    lv_timer_del(timer);
    ESP.restart();
}

void reset_confirm_cb(lv_event_t *event) {
    (void)event;
    if (g_reset_pending) {
        return;
    }
    g_reset_pending = true;

    if (g_assistant != nullptr) {
        g_assistant->stop();
    }
    if (g_portal != nullptr) {
        g_portal->stop();
    }
    if (g_wifi != nullptr) {
        g_wifi->setAutoReconnect(false);
        g_wifi->disconnect();
    }
    if (g_config != nullptr) {
        g_config->factoryReset();
    }

    Serial.println("[sys] reset de fabrica solicitado; reiniciando...");
    lv_timer_create(reset_reboot_timer_cb, 700, nullptr);
}

void reset_cancel_cb(lv_event_t *event) {
    (void)event;
    if (!g_reset_pending) {
        show_settings();
    }
}

void settings_reset_all_cb(lv_event_t *event) {
    (void)event;
    show_reset_confirm();
}

void build_reset_confirm() {
    scr_reset = new_screen();

    lv_obj_t *icon = lv_obj_create(scr_reset);
    lv_obj_remove_style_all(icon);
    lv_obj_set_size(icon, 72, 72);
    lv_obj_align(icon, LV_ALIGN_TOP_MID, 0, 48);
    lv_obj_set_style_radius(icon, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(icon, C_RED, 0);
    lv_obj_set_style_bg_opa(icon, 26, 0);
    lv_obj_set_style_border_width(icon, 2, 0);
    lv_obj_set_style_border_color(icon, C_RED, 0);
    lv_obj_set_style_border_opa(icon, 190, 0);
    lv_obj_clear_flag(icon, LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *bang = make_label(icon, "!", &lv_font_montserrat_48, C_RED);
    lv_obj_center(bang);

    lv_obj_t *title = make_label(scr_reset, "RESETAR TUDO?",
                                 &lv_font_montserrat_20, C_TEXT);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 140);

    lv_obj_t *sub = make_label(
        scr_reset, "Rede, API, modelo e volume\nserao apagados.", 
        &lv_font_montserrat_14, C_MUTED);
    lv_obj_set_width(sub, 220);
    lv_obj_set_style_text_align(sub, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_line_space(sub, 4, 0);
    lv_obj_align(sub, LV_ALIGN_TOP_MID, 0, 176);

    lv_obj_t *buttons = lv_obj_create(scr_reset);
    lv_obj_remove_style_all(buttons);
    lv_obj_set_size(buttons, 224, 42);
    lv_obj_align(buttons, LV_ALIGN_BOTTOM_MID, 0, -28);
    lv_obj_set_flex_flow(buttons, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(buttons, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(buttons, 10, 0);
    lv_obj_clear_flag(buttons, LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *cancel = make_ghost_btn(buttons, "CANCELAR", reset_cancel_cb,
                                      nullptr, &lv_font_montserrat_12);
    lv_obj_set_size(cancel, 104, 40);

    lv_obj_t *erase =
        make_primary_btn(buttons, "APAGAR", reset_confirm_cb, nullptr,
                         &lv_font_montserrat_12);
    lv_obj_set_size(erase, 104, 40);
    lv_obj_set_style_bg_color(erase, C_RED, 0);
    lv_obj_set_style_shadow_color(erase, C_RED, 0);
    lv_obj_set_style_bg_color(erase, C_RED, LV_STATE_PRESSED);
}

void build_settings() {
    scr_settings = new_screen();

    lv_obj_t *back =
        make_icon_btn(scr_settings, LV_SYMBOL_LEFT, settings_back_cb);
    lv_obj_align(back, LV_ALIGN_TOP_LEFT, 10, 10);

    lv_obj_t *title = make_label(scr_settings, "AJUSTES",
                                 &lv_font_montserrat_20, C_TEXT);
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, 54, 16);

    settings_net = make_label(scr_settings, "Rede: ...",
                              &lv_font_montserrat_14, C_TEXT);
    lv_obj_set_width(settings_net, 220);
    lv_obj_set_pos(settings_net, 16, 66);
    lv_label_set_long_mode(settings_net, LV_LABEL_LONG_DOT);

    settings_provider = make_label(scr_settings, "Provedor: ...",
                                   &lv_font_montserrat_12, C_MUTED);
    lv_obj_set_width(settings_provider, 220);
    lv_obj_set_pos(settings_provider, 16, 92);
    lv_label_set_long_mode(settings_provider, LV_LABEL_LONG_DOT);

    settings_model = make_label(scr_settings, "Modelo: ...",
                                &lv_font_montserrat_12, C_MUTED);
    lv_obj_set_width(settings_model, 220);
    lv_obj_set_pos(settings_model, 16, 110);
    lv_label_set_long_mode(settings_model, LV_LABEL_LONG_DOT);

    settings_volume = make_label(scr_settings, "Volume: 78%",
                                 &lv_font_montserrat_14, C_TEXT);
    lv_obj_set_width(settings_volume, 110);
    lv_obj_set_pos(settings_volume, 16, 136);

    lv_obj_t *minus =
        make_icon_btn(scr_settings, LV_SYMBOL_MINUS, settings_volume_cb,
                      reinterpret_cast<void *>(static_cast<intptr_t>(-10)));
    lv_obj_set_size(minus, 32, 32);
    lv_obj_align(minus, LV_ALIGN_TOP_RIGHT, -58, 130);

    lv_obj_t *plus =
        make_icon_btn(scr_settings, LV_SYMBOL_PLUS, settings_volume_cb,
                      reinterpret_cast<void *>(static_cast<intptr_t>(10)));
    lv_obj_set_size(plus, 32, 32);
    lv_obj_align(plus, LV_ALIGN_TOP_RIGHT, -12, 130);

    lv_obj_t *wifi = make_ghost_btn(scr_settings, "TROCAR REDE",
                                    settings_wifi_cb, nullptr,
                                    &lv_font_montserrat_14);
    lv_obj_set_size(wifi, 208, 44);
    lv_obj_align(wifi, LV_ALIGN_TOP_MID, 0, 176);

    lv_obj_t *api = make_ghost_btn(scr_settings, "RECONFIGURAR API",
                                   settings_reset_api_cb, nullptr,
                                   &lv_font_montserrat_14);
    lv_obj_set_size(api, 208, 44);
    lv_obj_align(api, LV_ALIGN_TOP_MID, 0, 228);

    lv_obj_t *reset = make_danger_btn(scr_settings, "RESETAR TUDO",
                                      settings_reset_all_cb);
    lv_obj_align(reset, LV_ALIGN_TOP_MID, 0, 282);
}

/* -------------------------------------------------------------------------- */
/* Overlay de conexao / toast                                                 */
/* -------------------------------------------------------------------------- */
void cancel_connecting_cb(lv_event_t *event) {
    (void)event;
    if (g_wifi != nullptr) {
        g_wifi->cancelConnect();
    }
    hide_connecting_overlay();
    set_password_hint("Conexao cancelada", C_MUTED);
}

void show_connecting_overlay(lv_obj_t *parent, const String &ssid) {
    if (g_conn_overlay != nullptr) {
        lv_obj_del(g_conn_overlay);
        g_conn_overlay = nullptr;
    }

    lv_obj_t *overlay = lv_obj_create(parent);
    g_conn_overlay = overlay;
    lv_obj_set_size(overlay, UI_SCREEN_W, UI_SCREEN_H);
    lv_obj_set_pos(overlay, 0, 0);
    lv_obj_set_style_radius(overlay, 0, 0);
    lv_obj_set_style_border_width(overlay, 0, 0);
    lv_obj_set_style_pad_all(overlay, 0, 0);
    lv_obj_set_style_bg_color(overlay, C_BG_TOP, 0);
    lv_obj_set_style_bg_opa(overlay, 235, 0);
    lv_obj_clear_flag(overlay, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(overlay, LV_OBJ_FLAG_CLICKABLE);

    lv_obj_set_style_opa(overlay, LV_OPA_TRANSP, 0);
    lv_anim_t fade;
    lv_anim_init(&fade);
    lv_anim_set_var(&fade, overlay);
    lv_anim_set_values(&fade, 0, 255);
    lv_anim_set_time(&fade, 120);
    lv_anim_set_path_cb(&fade, lv_anim_path_ease_out);
    lv_anim_set_exec_cb(&fade, anim_opa_cb);
    lv_anim_start(&fade);

    lv_obj_t *spinner = lv_spinner_create(overlay, 900, 60);
    lv_obj_set_size(spinner, 34, 34);
    lv_obj_align(spinner, LV_ALIGN_CENTER, 0, -28);
    lv_obj_set_style_arc_width(spinner, 3, LV_PART_MAIN);
    lv_obj_set_style_arc_color(spinner, C_CYAN, LV_PART_MAIN);
    lv_obj_set_style_arc_width(spinner, 3, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(spinner, C_CYAN, LV_PART_INDICATOR);

    lv_obj_t *label = make_label(overlay, "Conectando...",
                                 &lv_font_montserrat_16, C_TEXT);
    lv_obj_align(label, LV_ALIGN_CENTER, 0, 22);

    lv_obj_t *name = make_label(overlay, ssid.c_str(),
                                &lv_font_montserrat_12, C_MUTED);
    lv_obj_set_width(name, 210);
    lv_obj_set_style_text_align(name, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(name, LV_ALIGN_CENTER, 0, 46);
    lv_label_set_long_mode(name, LV_LABEL_LONG_DOT);

    lv_obj_t *cancel =
        make_ghost_btn(overlay, "CANCELAR", cancel_connecting_cb, nullptr,
                       &lv_font_montserrat_12);
    lv_obj_set_size(cancel, 104, 34);
    lv_obj_align(cancel, LV_ALIGN_BOTTOM_MID, 0, -34);
}

void hide_connecting_overlay() {
    if (g_conn_overlay != nullptr) {
        lv_obj_del(g_conn_overlay);
        g_conn_overlay = nullptr;
    }
    g_connecting = false;
}

void show_toast(const char *message, lv_color_t color, lv_obj_t *parent) {
    lv_obj_t *toast = lv_obj_create(parent != nullptr ? parent : lv_scr_act());
    lv_obj_set_size(toast, 208, 40);
    lv_obj_align(toast, LV_ALIGN_BOTTOM_MID, 0, -16);
    lv_obj_set_style_radius(toast, 12, 0);
    lv_obj_set_style_bg_color(toast, C_CARD, 0);
    lv_obj_set_style_bg_opa(toast, 245, 0);
    lv_obj_set_style_border_width(toast, 1, 0);
    lv_obj_set_style_border_color(toast, color, 0);
    lv_obj_set_style_border_opa(toast, 160, 0);
    lv_obj_set_style_shadow_width(toast, 12, 0);
    lv_obj_set_style_shadow_color(toast, C_TEXT, 0);
    lv_obj_set_style_shadow_opa(toast, 28, 0);
    lv_obj_clear_flag(toast, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *label = make_label(toast, message,
                                 &lv_font_montserrat_12, C_TEXT);
    lv_obj_set_width(label, 188);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_center(label);

    lv_obj_set_style_opa(toast, LV_OPA_TRANSP, 0);
    lv_anim_t in;
    lv_anim_init(&in);
    lv_anim_set_var(&in, toast);
    lv_anim_set_values(&in, 0, 255);
    lv_anim_set_time(&in, 180);
    lv_anim_set_path_cb(&in, lv_anim_path_ease_out);
    lv_anim_set_exec_cb(&in, anim_opa_cb);
    lv_anim_start(&in);

    lv_anim_t out;
    lv_anim_init(&out);
    lv_anim_set_var(&out, toast);
    lv_anim_set_values(&out, 255, 0);
    lv_anim_set_time(&out, 300);
    lv_anim_set_delay(&out, 2200);
    lv_anim_set_path_cb(&out, lv_anim_path_ease_in);
    lv_anim_set_exec_cb(&out, anim_opa_cb);
    lv_anim_set_ready_cb(&out, lv_obj_del_anim_ready_cb);
    lv_anim_start(&out);
}

/* -------------------------------------------------------------------------- */
/* Navegacao                                                                  */
/* -------------------------------------------------------------------------- */
void show_welcome() {
    g_screen = SCR_WELCOME;
    welcome_animate();
    lv_scr_load_anim(scr_welcome, LV_SCR_LOAD_ANIM_FADE_ON, 180, 0, false);
}

void show_wifi(bool rescan, bool back) {
    (void)back;
    g_screen = SCR_WIFI;
    lv_scr_load_anim(scr_wifi, LV_SCR_LOAD_ANIM_FADE_ON, 180, 0, false);

    if (rescan) {
        start_scan_ui();
    } else if (g_wifi != nullptr && g_wifi->scanning()) {
        lv_obj_clear_flag(wifi_scan_row, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_state(wifi_refresh_btn, LV_STATE_DISABLED);
    } else if (g_wifi != nullptr && g_wifi->networkCount() > 0) {
        populate_wifi();
    } else {
        start_scan_ui();
    }
}

void show_password(const String &ssid) {
    g_selected_ssid = ssid;
    g_selected_open = false;
    g_screen = SCR_PASSWORD;

    lv_label_set_text(password_title, ssid.c_str());
    lv_textarea_set_text(password_field, "");
    g_password_hidden = true;
    lv_textarea_set_password_mode(password_field, true);
    lv_label_set_text(password_eye_label, LV_SYMBOL_EYE_OPEN);
    lv_obj_set_style_border_color(password_box, C_CYAN, 0);
    lv_obj_set_style_border_opa(password_box, 220, 0);
    set_password_hint("Toque em OK para conectar", C_MUTED);
    lv_textarea_set_cursor_pos(password_field, 0);
    lv_keyboard_set_mode(password_kb, LV_KEYBOARD_MODE_TEXT_LOWER);

    lv_scr_load_anim(scr_password, LV_SCR_LOAD_ANIM_FADE_ON, 180, 0, false);
}

void show_success() {
    g_screen = SCR_SUCCESS;
    g_success_transition_pending = true;
    g_success_at = millis();

    const String ssid = (g_wifi != nullptr) ? g_wifi->connectedSsid() : String();
    const String ip = (g_wifi != nullptr) ? g_wifi->ip() : String("0.0.0.0");

    lv_label_set_text(success_ssid, ssid.c_str());
    lv_label_set_text(success_ip, ip.c_str());

    success_animate();
    lv_scr_load_anim(scr_success, LV_SCR_LOAD_ANIM_FADE_ON, 200, 0, false);
}

void show_boot() {
    g_screen = SCR_BOOT;
    if (boot_label != nullptr && g_pending_ssid.length() > 0) {
        String text = "Conectando a ";
        text += g_pending_ssid;
        text += "...";
        lv_label_set_text(boot_label, text.c_str());
    }
    lv_scr_load_anim(scr_boot, LV_SCR_LOAD_ANIM_FADE_ON, 180, 0, false);
}

void show_qr() {
    g_screen = SCR_QR;
    g_success_transition_pending = false;
    if (g_done_timer != nullptr) {
        lv_timer_del(g_done_timer);
        g_done_timer = nullptr;
    }

    bool portalOk = true;
    if (g_portal != nullptr && !g_portal->active()) {
        portalOk = g_portal->start();
    }

    if (g_portal != nullptr) {
        const String ssid = String("Wi-Fi: ") + g_portal->ssid();
        const String pass = String("Senha: ") + g_portal->password();
        lv_label_set_text(qr_ssid, ssid.c_str());
        lv_label_set_text(qr_pass, pass.c_str());
        lv_label_set_text(qr_url, g_portal->url().c_str());

        if (!portalOk) {
            lv_label_set_text(qr_hint, "Nao foi possivel criar a rede");
            lv_obj_set_style_text_color(qr_hint, C_RED, 0);
        } else if (!qr_view_set_text(qr_canvas,
                                     g_portal->qrPayload().c_str())) {
            lv_label_set_text(qr_hint, "QR grande demais");
            lv_obj_set_style_text_color(qr_hint, C_RED, 0);
        } else {
            lv_label_set_text(qr_hint, "A pagina abre sozinha ao conectar");
            lv_obj_set_style_text_color(qr_hint, C_DIM, 0);
        }
    }

    lv_scr_load_anim(scr_qr, LV_SCR_LOAD_ANIM_FADE_ON, 200, 0, false);
}

void show_config_done() {
    g_screen = SCR_CONFIG_DONE;
    g_success_transition_pending = false;

    if (g_done_timer != nullptr) {
        lv_timer_del(g_done_timer);
        g_done_timer = nullptr;
    }
    g_done_timer = lv_timer_create(config_done_timer_cb, 1700, nullptr);
    if (g_done_timer == nullptr) {
        show_orb();
        return;
    }

    lv_scr_load_anim(scr_done, LV_SCR_LOAD_ANIM_FADE_ON, 220, 0, false);
}

void show_orb() {
    g_screen = SCR_ORB;
    g_success_transition_pending = false;
    if (g_done_timer != nullptr) {
        lv_timer_del(g_done_timer);
        g_done_timer = nullptr;
    }

    if (g_portal != nullptr) {
        g_portal->stop();
    }

    g_last_status = "\x01";
    g_last_user = "\x01";
    g_last_ai = "\x01";
    g_last_assistant_state = static_cast<AssistantState>(255);
    g_last_muted = false;
    g_last_waiting = false;
    g_orb_ui_at = 0;

    if (g_assistant != nullptr && g_config != nullptr &&
        g_wifi != nullptr && g_config->hasApi() && g_wifi->connected()) {
        g_assistant->start();
    }

    lv_scr_load_anim(scr_orb, LV_SCR_LOAD_ANIM_FADE_ON, 220, 0, false);
}

void show_settings() {
    g_screen = SCR_SETTINGS;

    String net = "Rede: ";
    net += (g_config != nullptr && g_config->hasWifi())
               ? g_config->wifiSsid()
               : String("nao configurada");
    lv_label_set_text(settings_net, net.c_str());

    String provider = "Provedor: Google Gemini Live";
    if (g_config != nullptr && g_config->provider() != "google" &&
        !g_config->provider().isEmpty()) {
        provider = String("Provedor: ") + g_config->provider();
    }
    lv_label_set_text(settings_provider, provider.c_str());

    String model = "Modelo: ";
    model += (g_config != nullptr && !g_config->model().isEmpty())
                 ? g_config->model()
                 : String("-");
    lv_label_set_text(settings_model, model.c_str());
    refresh_settings_volume();

    lv_scr_load_anim(scr_settings, LV_SCR_LOAD_ANIM_FADE_ON, 200, 0, false);
}

void show_reset_confirm() {
    g_screen = SCR_RESET_CONFIRM;
    g_reset_pending = false;
    lv_scr_load_anim(scr_reset, LV_SCR_LOAD_ANIM_FADE_ON, 200, 0, false);
}

void continue_after_connect() {
    if (g_config != nullptr && g_config->hasApi()) {
        show_orb();
    } else {
        show_qr();
    }
}

void begin_connect(const String &ssid, const String &password) {
    g_connecting = true;
    g_selected_ssid = ssid;
    g_pending_ssid = ssid;
    g_pending_pass = password;
    show_connecting_overlay(lv_scr_act(), ssid);

    if (g_wifi != nullptr) {
        g_wifi->connect(ssid, password);
    }
}

}  // namespace

/* -------------------------------------------------------------------------- */
/* API publica                                                                */
/* -------------------------------------------------------------------------- */
void ui_init(WifiManager &wifi, DeviceConfig &config, SetupPortal &portal,
             Assistant &assistant) {
    g_wifi = &wifi;
    g_config = &config;
    g_portal = &portal;
    g_assistant = &assistant;

    build_splash();
    build_boot();
    build_welcome();
    build_wifi();
    build_password();
    build_success();
    build_qr();
    build_config_done();
    build_orb();
    build_settings();
    build_reset_confirm();

    g_screen = SCR_SPLASH;
    lv_scr_load(scr_splash);
    splash_start();
}

void ui_process() {
    if (g_wifi == nullptr) {
        return;
    }

    WifiEvent event;
    while (g_wifi->popEvent(event)) {
        switch (event.type) {
            case WifiEventType::ScanDone:
                if (g_screen == SCR_WIFI) {
                    populate_wifi();
                }
                break;

            case WifiEventType::ScanFailed:
                if (g_screen == SCR_WIFI) {
                    lv_obj_add_flag(wifi_scan_row, LV_OBJ_FLAG_HIDDEN);
                    lv_obj_clear_state(wifi_refresh_btn, LV_STATE_DISABLED);
                    lv_label_set_text(wifi_empty,
                                      "Falha ao escanear\nToque em atualizar");
                    lv_obj_clear_flag(wifi_empty, LV_OBJ_FLAG_HIDDEN);
                }
                break;

            case WifiEventType::Connected: {
                const bool wasConnecting = g_connecting;
                hide_connecting_overlay();
                const bool autoConnect = g_auto_connect_attempt;
                g_auto_connect_attempt = false;

                if (g_config != nullptr &&
                    g_pending_ssid == g_wifi->connectedSsid()) {
                    g_config->saveWifi(g_pending_ssid, g_pending_pass);
                }
                g_wifi->setAutoReconnect(true);

                if (g_screen == SCR_ORB) {
                    if (g_assistant != nullptr) {
                        g_assistant->start();
                    }
                } else if (g_screen == SCR_QR ||
                           g_screen == SCR_CONFIG_DONE ||
                           g_screen == SCR_SETTINGS ||
                           g_screen == SCR_RESET_CONFIRM ||
                           ((g_screen == SCR_WIFI ||
                             g_screen == SCR_PASSWORD) &&
                            !wasConnecting)) {
                    // A tela atual tem prioridade; o auto-reconnect nao deve
                    // pular para a esfera no meio de uma configuracao.
                } else if (autoConnect) {
                    continue_after_connect();
                } else {
                    show_success();
                }
                break;
            }

            case WifiEventType::ConnectFailed: {
                const bool wasConnecting = g_connecting;
                hide_connecting_overlay();
                g_auto_connect_attempt = false;
                if (g_screen == SCR_PASSWORD && wasConnecting) {
                    set_password_error("Senha incorreta ou rede indisponivel");
                } else if (g_screen == SCR_BOOT) {
                    show_wifi(true);
                    show_toast("Nao foi possivel conectar", C_AMBER, scr_wifi);
                } else if (g_screen == SCR_ORB ||
                           g_screen == SCR_RESET_CONFIRM) {
                    // A esfera ja mostra "Conectando..."; o WifiManager
                    // continua tentando em segundo plano.
                } else if (wasConnecting) {
                    show_toast("Nao foi possivel conectar", C_RED);
                }
                break;
            }

            case WifiEventType::Disconnected:
                if (g_screen == SCR_SUCCESS) {
                    show_wifi(false, true);
                    show_toast("Conexao perdida", C_AMBER, scr_wifi);
                } else if (g_screen == SCR_ORB) {
                    show_toast("Conexao perdida. Reconectando...", C_AMBER,
                               scr_orb);
                }
                break;
        }
    }

    if (g_portal != nullptr && g_portal->popConfigured()) {
        g_portal->stop();
        if (g_assistant != nullptr) {
            g_assistant->stop();
        }
        show_config_done();
    }

    if (g_screen == SCR_SUCCESS && g_success_transition_pending &&
        millis() - g_success_at > 1200) {
        g_success_transition_pending = false;
        continue_after_connect();
    }

    if (g_screen == SCR_ORB) {
        refresh_orb_ui();
    }
}


