// display/UIPresets.cpp — Lista desplegable de presets WLED (AITEC 2026-10-12 16:05)
//
// Por qué NO lv_dropdown (verificado en LVGL 9.5.0): elige la opción comparando el
// toque EN BRUTO (lv_indev_get_point → p.y) con las coordenadas SIN transformar de su
// etiqueta (get_id_on_point), y su lista se reparenta a la pantalla
// (lv_obj_set_parent(list, screen)), fuera de nuestro contenedor. Con el mapeo manual
// del proyecto saldría de lado y elegiría mal. Se hace el mismo "desplegable" con el
// patrón que ya funciona en UIWifiCfg/UIBank: botones + lv_label rotado.
//
// Convenio: LVGL portrait 480×800, hardware landscape 800×480 → screen_x = LVGL_y,
// screen_y = 479 − LVGL_x. Todo en coordenadas FÍSICAS y put()/place_rot() convierten.
//
// ORDEN IMPORTANTE (trampa de LVGL 9): el estilo ANTES de put(); lv_obj_remove_style_all()
// borra también el estilo local donde lv_obj_set_pos/size guardan la geometría.
//
// Layout físico (800×480): título arriba; rejilla 2 columnas × 8 filas (16 presets máx.,
// WLED_PRESET_MAX); abajo CERRAR. Al tocar un preset se aplica y se cierra.
//
// Nota: geometría de primera pasada, sin validar visualmente en hardware.
#include "UIPresets.h"
#include "../config.h"
#include "lvgl.h"
#include <stdio.h>
#include <string.h>

#define PH_H      480
#define COLS      2
#define ROWS      8
#define CELL_W    352
#define CELL_H    40
#define GAP       8
#define GRID_X    44                       // (800 − (2·352 + 8)) / 2
#define GRID_Y    48
#define CLOSE_Y   (GRID_Y + ROWS * (CELL_H + GAP))   // 432; botones de 44 → termina en 476 (< 480)

static lv_obj_t*   s_cont  = NULL;
static lv_obj_t*   s_title = NULL;
static lv_obj_t*   s_state = NULL;
static lv_obj_t*   s_btn[WLED_PRESET_MAX];
static lv_obj_t*   s_lbl[WLED_PRESET_MAX];
static lv_timer_t* s_tmr   = NULL;
static bool        s_open  = false;
static WledDev     s_dev   = WLED_DEV_MAIN;
static WledPreset  s_list[WLED_PRESET_MAX];
static int         s_count = 0;
static uint32_t    s_seen  = 0;
static char        s_shown[WLED_PRESET_MAX][40];
static char        s_stateTxt[32];

static void rot_label(lv_obj_t* lbl) {
    lv_obj_set_style_transform_rotation(lbl, 900, 0);
    lv_obj_set_style_transform_pivot_x(lbl, LV_PCT(50), 0);
    lv_obj_set_style_transform_pivot_y(lbl, LV_PCT(50), 0);
}

static void put(lv_obj_t* o, int sx, int sy, int w, int h) {
    lv_obj_set_pos(o, PH_H - sy - h, sx);
    lv_obj_set_size(o, h, w);
}

static void place_rot(lv_obj_t* o, int sx, int sy, int w, int h) {
    int cx = PH_H - sy - h / 2;
    int cy = sx + w / 2;
    lv_obj_set_size(o, w, h);
    lv_obj_set_pos(o, cx - w / 2, cy - h / 2);
    rot_label(o);
}

static void style_btn(lv_obj_t* b, uint32_t bg, uint32_t border) {
    lv_obj_set_style_bg_color(b, lv_color_hex(bg), 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_border_color(b, lv_color_hex(border), 0);
    lv_obj_set_style_radius(b, 6, 0);
    lv_obj_set_style_shadow_width(b, 0, 0);
    lv_obj_set_style_pad_all(b, 0, 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(COL_BTN_ACTIVE), LV_STATE_PRESSED);
}

static void set_state_text(const char* t, uint32_t col) {
    if (strcmp(t, s_stateTxt) == 0) return;        // no invalidar sin cambios
    strlcpy(s_stateTxt, t, sizeof(s_stateTxt));
    lv_label_set_text(s_state, t);
    lv_obj_set_style_text_color(s_state, lv_color_hex(col), 0);
}

static void refresh() {
    uint32_t seq = wledPresetsSeq(s_dev);
    if (seq != s_seen) {
        s_seen  = seq;
        s_count = wledPresetsGet(s_dev, s_list, WLED_PRESET_MAX);
    }
    for (int i = 0; i < WLED_PRESET_MAX; i++) {
        if (i < s_count) {
            char t[40];
            snprintf(t, sizeof(t), "%s%s", s_list[i].playlist ? LV_SYMBOL_LOOP "  " : "", s_list[i].name);
            if (strcmp(t, s_shown[i]) != 0) {
                strlcpy(s_shown[i], t, sizeof(s_shown[i]));
                lv_label_set_text(s_lbl[i], t);
            }
            lv_obj_clear_flag(s_btn[i], LV_OBJ_FLAG_HIDDEN);
        } else {
            s_shown[i][0] = '\0';
            lv_obj_add_flag(s_btn[i], LV_OBJ_FLAG_HIDDEN);
        }
    }
    if (s_count > 0)           set_state_text("TOCA UN PRESET", COL_UIMODE_LIGHTS);
    else if (wledWifiState() == WLED_WIFI_CONNECTING || wledWifiState() == WLED_WIFI_IDLE)
                               set_state_text("CONECTANDO...", COL_ACCENT);
    else if (!wledWifiConnected()) set_state_text("SIN WIFI", 0xFF5555);
    else                       set_state_text("CARGANDO...", COL_ACCENT);
}

static void tick_cb(lv_timer_t* t) {
    (void)t;
    if (s_open) refresh();
}

static void preset_cb(lv_event_t* e) {
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    int i = (int)(uintptr_t)lv_event_get_user_data(e);
    if (i < 0 || i >= s_count) return;
    wledApplyPreset(s_dev, s_list[i].id);          // no bloquea; la tarea WLED lo envía
    uiPresetsHide();
}

static void close_cb(lv_event_t* e) {
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    uiPresetsHide();
}

static void refresh_cb(lv_event_t* e) {
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    wledPresetsRequest(s_dev);                      // relee /presets.json (por si cambiaron en la web de WLED)
    s_count = 0;
    refresh();
}

static lv_obj_t* make_action(const char* text, int sx, int sy, int w, int h, lv_event_cb_t cb, uint32_t fg) {
    lv_obj_t* b = lv_btn_create(s_cont);
    style_btn(b, COL_BTN_BG, fg);          // estilo ANTES de put()
    put(b, sx, sy, w, h);
    lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, NULL);
    lv_obj_t* l = lv_label_create(b);
    lv_label_set_text(l, text);
    lv_obj_set_style_text_font(l, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(fg), 0);
    lv_obj_center(l);
    rot_label(l);
    return b;
}

void uiPresetsCreate(lv_obj_t* parent) {
    s_cont = lv_obj_create(parent);
    lv_obj_set_size(s_cont, LV_PCT(100), LV_PCT(100));
    lv_obj_set_pos(s_cont, 0, 0);
    lv_obj_set_style_bg_color(s_cont, lv_color_hex(COL_BG), 0);
    lv_obj_set_style_bg_opa(s_cont, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(s_cont, 0, 0);
    lv_obj_set_style_radius(s_cont, 0, 0);
    lv_obj_set_style_pad_all(s_cont, 0, 0);
    lv_obj_clear_flag(s_cont, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(s_cont, LV_OBJ_FLAG_HIDDEN);

    s_title = lv_label_create(s_cont);
    lv_label_set_text(s_title, "PRESETS");
    lv_obj_set_style_text_font(s_title, &lv_font_montserrat_18, 0);
    lv_obj_set_style_text_color(s_title, lv_color_hex(COL_UIMODE_LIGHTS), 0);
    lv_obj_set_style_text_align(s_title, LV_TEXT_ALIGN_LEFT, 0);
    place_rot(s_title, GRID_X, 10, 400, 28);

    s_state = lv_label_create(s_cont);
    lv_label_set_text(s_state, "");
    lv_obj_set_style_text_font(s_state, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(s_state, lv_color_hex(COL_TEXT_DIM), 0);
    lv_obj_set_style_text_align(s_state, LV_TEXT_ALIGN_RIGHT, 0);
    place_rot(s_state, 450, 12, 306, 24);
    s_stateTxt[0] = '\0';

    for (int i = 0; i < WLED_PRESET_MAX; i++) {
        int col = i / ROWS;                         // columna 0: presets 1-8, columna 1: 9-16
        int row = i % ROWS;
        int sx = GRID_X + col * (CELL_W + GAP);
        int sy = GRID_Y + row * (CELL_H + GAP);

        lv_obj_t* b = lv_btn_create(s_cont);
        style_btn(b, COL_BTN_BG, COL_TEXT_DIM);     // estilo ANTES de put()
        put(b, sx, sy, CELL_W, CELL_H);
        lv_obj_add_event_cb(b, preset_cb, LV_EVENT_CLICKED, (void*)(uintptr_t)i);
        s_btn[i] = b;

        lv_obj_t* l = lv_label_create(b);
        lv_label_set_text(l, "");
        lv_obj_set_style_text_font(l, &lv_font_montserrat_18, 0);
        lv_obj_set_style_text_color(l, lv_color_hex(COL_TEXT), 0);
        lv_obj_center(l);
        rot_label(l);
        s_lbl[i] = l;
        lv_obj_add_flag(b, LV_OBJ_FLAG_HIDDEN);
    }

    make_action("REFRESCAR", GRID_X, CLOSE_Y, 200, 44, refresh_cb, COL_ACCENT);
    make_action("CERRAR", GRID_X + 200 + GAP, CLOSE_Y, 200, 44, close_cb, 0xFF8888);

    s_tmr = lv_timer_create(tick_cb, 400, NULL);
    lv_timer_pause(s_tmr);
}

void uiPresetsShow(WledDev dev) {
    if (!s_cont) return;
    s_dev  = dev;
    s_seen = 0;                                      // fuerza copiar la lista del dispositivo elegido
    s_count = 0;
    s_stateTxt[0] = '\0';
    lv_label_set_text(s_title, dev == WLED_DEV_MAIN ? "PRESETS - LAMPARITA" : "PRESETS - LED ORDENADOR");
    wledPresetsRequest(dev);                         // refresca al abrir (cambian desde la web de WLED)
    refresh();
    lv_obj_clear_flag(s_cont, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(s_cont);
    if (s_tmr) lv_timer_resume(s_tmr);
    s_open = true;
}

void uiPresetsHide() {
    if (!s_cont) return;
    if (s_tmr) lv_timer_pause(s_tmr);
    lv_obj_add_flag(s_cont, LV_OBJ_FLAG_HIDDEN);
    s_open = false;
}

bool uiPresetsIsOpen() { return s_open; }
