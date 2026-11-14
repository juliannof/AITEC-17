// display/UIHilo.cpp — Pantalla del modo HILO (AITEC 2026-11-14 11:15)
//
// FASE 1 del brief aitec_hilo_brief_2026-11-12.md: estructura y navegación, SIN MIDI.
//
// Layout físico landscape 800×480 (valores en config.h, HILO_*):
//   ┌────────┬────────┬───────────────────┬────────┐
//   │  HOLD  │ PRESET │ JV-2080 · HILO    │  MODO  │  franja superior HILO_STRIP_H (70 px)
//   ├────────┴────────┴───────────────────┴────────┤  margen muerto HILO_STRIP_GAP (10 px)
//   │  ──────────────────●──────────────────────   │  hilo 800 × 400
//   └──────────────────────────────────────────────┘
//
//   HOLD    → alterna g_holdMode (misma variable que Kaos y el L5 del NeoTrellis).
//   PRESET  → INACTIVO hasta la Fase 4 (editor de memorias Hilo).
//   Info    → hereda la función del botón TAP de Kaos: toque corto = cicla synth,
//             toque largo = abre/cierra el Banco (decisión del usuario, 2026-11-14).
//   MODO    → siguiente modo (Hilo → Kaos → Lights → Hilo).
//   Hilo    → LV_OBJ_FLAG_PRESS_LOCK: si el dedo sube hasta la franja durante el gesto, el
//             hilo sigue recibiendo la pulsación y ningún botón se activa (criterio 4 del brief).
//             El marcador sigue el dedo (X e Y) para validar ejes y PRESS_LOCK en hardware.
//
// Convenio de coordenadas (igual que UILights/UIKaoss): LVGL portrait 480×800, hardware rota a
// landscape 800×480 → screen_x = LVGL_y, screen_y = 479 − LVGL_x.
// Los objetos se colocan con put() (rectángulo físico) y los textos con rot_label() (rotados 90°).
#include "UIHilo.h"
#include "UIMode.h"
#include "UIBank.h"
#include "UIKaoss.h"
#include "../config.h"
#include "lvgl.h"
#include <stdio.h>

#define PH_H   480   // alto físico (landscape)

static lv_obj_t* s_cont      = NULL;   // superposición a pantalla completa
static lv_obj_t* s_btn_hold  = NULL;
static lv_obj_t* s_lbl_hold  = NULL;
static lv_obj_t* s_btn_info  = NULL;
static lv_obj_t* s_lbl_info  = NULL;
static lv_obj_t* s_thread    = NULL;   // área táctil del hilo
static lv_obj_t* s_thread_ln = NULL;   // línea del hilo
static lv_obj_t* s_marker    = NULL;   // marcador de contacto
static bool      s_open      = false;
static bool      s_info_long = false;  // LONG_PRESSED ya abrió/cerró el Banco → suprime el cambio de synth

// Posición vertical física del centro del hilo (centro del área 80..480)
#define THREAD_TOP   (HILO_STRIP_H + HILO_STRIP_GAP)        // 80
#define THREAD_H     (480 - THREAD_TOP)                      // 400
#define THREAD_CY    (THREAD_TOP + THREAD_H / 2)             // 280
#define THREAD_LN_H  4

// ── Helpers locales (mismo patrón que UILights/UIKaoss: sin header compartido) ──────────
static void rot_label(lv_obj_t* lbl) {
    lv_obj_set_style_transform_rotation(lbl, 900, 0);
    lv_obj_set_style_transform_pivot_x(lbl, LV_PCT(50), 0);
    lv_obj_set_style_transform_pivot_y(lbl, LV_PCT(50), 0);
}

// Rectángulo FÍSICO (esquina sx,sy; w×h) → posición/tamaño LVGL portrait.
static void put(lv_obj_t* o, int sx, int sy, int w, int h) {
    lv_obj_set_pos(o, PH_H - sy - h, sx);
    lv_obj_set_size(o, h, w);
}

static const char* synthNameH() {
    switch (g_currentSynth) {
        case ExSynth::JV2080: return "JV-2080";
        case ExSynth::TRITON: return "TRITON";
        case ExSynth::TG55:   return "TG55";
        case ExSynth::D110:   return "D-110";
        case ExSynth::WAVE:   return "WAVE";
        case ExSynth::MOTIF:  return "MOTIF";
        default:              return "?";
    }
}

static uint32_t synthColorH() {
    switch (g_currentSynth) {
        case ExSynth::JV2080: return COL_SYNTH_JV;
        case ExSynth::TRITON: return COL_SYNTH_TRI;
        case ExSynth::TG55:   return COL_SYNTH_TG;
        case ExSynth::D110:   return COL_SYNTH_D110;
        case ExSynth::WAVE:   return COL_SYNTH_WAVE;
        case ExSynth::MOTIF:  return COL_SYNTH_MOTIF;
        default:              return COL_ACCENT;
    }
}

// Botón de la franja: fondo oscuro, borde de 2 px y texto en `col`. Devuelve el botón; el label por `lblOut`.
static lv_obj_t* make_strip_btn(const char* text, int sx, int sy, int w, int h, uint32_t col,
                                const lv_font_t* font, lv_obj_t** lblOut) {
    lv_obj_t* b = lv_btn_create(s_cont);
    put(b, sx, sy, w, h);
    lv_obj_set_style_bg_color(b, lv_color_hex(COL_BTN_BG), 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(b, 2, 0);
    lv_obj_set_style_border_color(b, lv_color_hex(col), 0);
    lv_obj_set_style_radius(b, 8, 0);
    lv_obj_set_style_shadow_width(b, 0, 0);
    lv_obj_t* l = lv_label_create(b);
    lv_label_set_text(l, text);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(col), 0);
    lv_obj_center(l);
    rot_label(l);
    if (lblOut) *lblOut = l;
    return b;
}

// ── Callbacks ──────────────────────────────────────────────────────────────────────────
// HOLD: alterna la MISMA variable que Kaos y el L5 del NeoTrellis; uiKaossUpdateHold() refresca
// Kaos y (por el hook) este botón.
static void hold_cb(lv_event_t* e) {
    if (lv_event_get_code(e) != LV_EVENT_PRESSED) return;
    g_holdMode = !g_holdMode;
    uiKaossUpdateHold();
}

// Info = TAP de Kaos: corto → cicla synth; largo → Banco (uiModeBankToggle, válido en Hilo y Kaos).
static void info_cb(lv_event_t* e) {
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_PRESSED) {
        s_info_long = false;
    } else if (code == LV_EVENT_LONG_PRESSED) {
        s_info_long = true;
        uiModeBankToggle();
    } else if (code == LV_EVENT_RELEASED) {
        if (!s_info_long) {
            g_currentSynth = (ExSynth)(((uint8_t)g_currentSynth + 1) % NUM_SYNTHS);
            uiKaossUpdateSynth();    // recarga Kaos + hook → uiHiloUpdateInfo()
            uiBankSynthChanged();    // sincroniza banco, igual que el resto de caminos de cambio de synth
        }
        s_info_long = false;
    }
}

static void modo_cb(lv_event_t* e) {
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    uiModeNext();
}

// Hilo: el marcador sigue el dedo (X e Y). Aún sin MIDI (Fase 2).
static void thread_cb(lv_event_t* e) {
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_RELEASED) {
        if (s_marker) lv_obj_add_flag(s_marker, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    if (code != LV_EVENT_PRESSED && code != LV_EVENT_PRESSING) return;
    lv_indev_t* indev = lv_indev_get_act();
    if (!indev || !s_marker) return;
    lv_point_t pt;
    lv_indev_get_point(indev, &pt);
    int sx = pt.y;               // screen_x = LVGL_y
    int sy = (PH_H - 1) - pt.x;  // screen_y = 479 − LVGL_x
    put(s_marker, sx - HILO_MARKER_D / 2, sy - HILO_MARKER_D / 2, HILO_MARKER_D, HILO_MARKER_D);
    lv_obj_clear_flag(s_marker, LV_OBJ_FLAG_HIDDEN);
}

// ── API ────────────────────────────────────────────────────────────────────────────────
void uiHiloCreate(lv_obj_t* parent) {
    s_cont = lv_obj_create(parent);
    lv_obj_set_size(s_cont, LV_PCT(100), LV_PCT(100));
    lv_obj_set_pos(s_cont, 0, 0);
    lv_obj_set_style_bg_color(s_cont, lv_color_hex(COL_BG), 0);
    lv_obj_set_style_bg_opa(s_cont, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(s_cont, 0, 0);
    lv_obj_set_style_radius(s_cont, 0, 0);
    lv_obj_set_style_pad_all(s_cont, 0, 0);
    lv_obj_clear_flag(s_cont, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(s_cont, LV_OBJ_FLAG_HIDDEN);   // oculta; main.cpp la muestra al arrancar (modo por defecto)

    // ── Área del hilo (800×400) — primero, para que la franja quede por encima ──────────
    s_thread = lv_obj_create(s_cont);
    put(s_thread, 0, THREAD_TOP, 800, THREAD_H);
    lv_obj_set_style_bg_color(s_thread, lv_color_hex(COL_PAD_BG), 0);
    lv_obj_set_style_bg_opa(s_thread, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(s_thread, 0, 0);
    lv_obj_set_style_radius(s_thread, 0, 0);
    lv_obj_set_style_pad_all(s_thread, 0, 0);
    lv_obj_clear_flag(s_thread, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(s_thread, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(s_thread, LV_OBJ_FLAG_PRESS_LOCK);   // el gesto sigue en el hilo aunque el dedo suba a la franja
    lv_obj_add_event_cb(s_thread, thread_cb, LV_EVENT_ALL, NULL);

    // Línea del hilo (decorativa, no recibe toques)
    s_thread_ln = lv_obj_create(s_cont);
    lv_obj_remove_style_all(s_thread_ln);   // ANTES de colocar/dimensionar (trampa 1, docs/WIFI_EXPRESSIF.md)
    put(s_thread_ln, 0, THREAD_CY - THREAD_LN_H / 2, 800, THREAD_LN_H);
    lv_obj_set_style_bg_color(s_thread_ln, lv_color_hex(synthColorH()), 0);
    lv_obj_set_style_bg_opa(s_thread_ln, LV_OPA_COVER, 0);
    lv_obj_clear_flag(s_thread_ln, LV_OBJ_FLAG_CLICKABLE);

    // Marcador de contacto (oculto hasta que hay dedo)
    s_marker = lv_obj_create(s_cont);
    lv_obj_remove_style_all(s_marker);
    put(s_marker, 0, 0, HILO_MARKER_D, HILO_MARKER_D);
    lv_obj_set_style_radius(s_marker, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(s_marker, lv_color_hex(COL_TEXT), 0);
    lv_obj_set_style_bg_opa(s_marker, LV_OPA_COVER, 0);
    lv_obj_clear_flag(s_marker, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(s_marker, LV_OBJ_FLAG_HIDDEN);

    // ── Franja superior: HOLD | PRESET | Info | MODO ───────────────────────────────────
    const int x0 = 0;
    const int x1 = HILO_BTN_W + HILO_STRIP_GAP;                              // 160
    const int xm = 800 - HILO_BTN_W;                                         // 650
    const int xi = x1 + HILO_BTN_W + HILO_STRIP_GAP;                         // 320
    const int wi = xm - HILO_STRIP_GAP - xi;                                 // 320

    s_btn_hold = make_strip_btn("HOLD  OFF", x0, 0, HILO_BTN_W, HILO_STRIP_H, COL_TEXT_DIM,
                                &lv_font_montserrat_16, &s_lbl_hold);
    lv_obj_add_event_cb(s_btn_hold, hold_cb, LV_EVENT_ALL, NULL);

    // PRESET inactivo hasta la Fase 4 (editor de memorias Hilo): sin callback, aspecto atenuado
    make_strip_btn("PRESET", x1, 0, HILO_BTN_W, HILO_STRIP_H, COL_TEXT_DIM, &lv_font_montserrat_16, NULL);

    s_btn_info = make_strip_btn("", xi, 0, wi, HILO_STRIP_H, synthColorH(), &lv_font_montserrat_24, &s_lbl_info);
    lv_obj_add_event_cb(s_btn_info, info_cb, LV_EVENT_ALL, NULL);

    lv_obj_t* btn_modo = make_strip_btn("KAOS >", xm, 0, HILO_BTN_W, HILO_STRIP_H, COL_UIMODE_EXPRESSIF,
                                        &lv_font_montserrat_16, NULL);
    lv_obj_add_event_cb(btn_modo, modo_cb, LV_EVENT_ALL, NULL);

    uiHiloUpdateInfo();
    uiHiloUpdateHold();
}

void uiHiloShow() {
    if (!s_cont) return;
    lv_obj_clear_flag(s_cont, LV_OBJ_FLAG_HIDDEN);
    s_open = true;   // (2026-11-14 11:28) g_hiloOpen lo publica ui/UiController.cpp, no esta vista
    uiHiloUpdateInfo();
    uiHiloUpdateHold();
}

void uiHiloHide() {
    if (!s_cont) return;
    if (s_marker) lv_obj_add_flag(s_marker, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(s_cont, LV_OBJ_FLAG_HIDDEN);
    s_open = false;
}

bool uiHiloIsOpen() { return s_open; }

// Casilla Info: synth activo (color del synth). Memoria/escala llegan en la Fase 4.
void uiHiloUpdateInfo() {
    if (!s_lbl_info) return;
    char buf[40];
    snprintf(buf, sizeof(buf), "%s  -  HILO", synthNameH());
    lv_label_set_text(s_lbl_info, buf);
    uint32_t col = synthColorH();
    lv_obj_set_style_text_color(s_lbl_info, lv_color_hex(col), 0);
    if (s_btn_info)   lv_obj_set_style_border_color(s_btn_info, lv_color_hex(col), 0);
    if (s_thread_ln)  lv_obj_set_style_bg_color(s_thread_ln, lv_color_hex(col), 0);
}

void uiHiloUpdateHold() {
    if (!s_btn_hold || !s_lbl_hold) return;
    bool on = g_holdMode;
    lv_label_set_text(s_lbl_hold, on ? "HOLD  ON" : "HOLD  OFF");
    uint32_t col = on ? (uint32_t)COL_FUNC_HOLD : (uint32_t)COL_TEXT_DIM;
    lv_obj_set_style_text_color(s_lbl_hold, lv_color_hex(col), 0);
    lv_obj_set_style_border_color(s_btn_hold, lv_color_hex(col), 0);
    lv_obj_set_style_bg_color(s_btn_hold, lv_color_hex(on ? (uint32_t)COL_BTN_HOLD : (uint32_t)COL_BTN_BG), 0);
}
