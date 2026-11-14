// display/UIHilo.cpp — Pantalla del modo HILO (AITEC 2026-11-14 11:15 → 11:36)
//
// FASE 1 del brief aitec_hilo_brief_2026-11-12.md: estructura y navegación, SIN MIDI.
//
// Layout físico landscape 800×480 (valores en config.h, HILO_*):
//   ┌────────┬────────┬───────────────────┬────────┐
//   │  HOLD  │ PRESET │ JV-2080  · HILO   │  MODO  │  franja superior HILO_STRIP_H (70 px)
//   ├────────┴────────┴───────────────────┴────────┤  margen muerto HILO_STRIP_GAP (10 px)
//   │  ──────────────────●──────────────────────   │  hilo 800 × 400
//   └──────────────────────────────────────────────┘
//
// BOTONES (2026-11-14 11:36): construidos con display/UiButtons — la FORMA validada de Kaos
// (colores + franja de 4 px, sin borde ni redondeo). La franja va en el borde INFERIOR de cada
// botón (el que mira al hilo). Posición y tamaño son de esta pantalla; el aspecto, el de Kaos.
//   HOLD    → alterna g_holdMode (misma variable que Kaos y el L5 del NeoTrellis); subetiqueta ON/OFF.
//   PRESET  → abre el editor de la memoria Hilo activa (display/UIHiloEdit, Fase 4).
//   Info    → hereda la función del botón TAP de Kaos: toque corto = cicla synth,
//             toque largo = abre/cierra el Banco (decisión del usuario, 2026-11-14).
//   MODO    → siguiente modo (Hilo → Kaos → Lights → Hilo); acción al PULSAR, como en Kaos.
//   Hilo    → LV_OBJ_FLAG_PRESS_LOCK: si el dedo sube hasta la franja durante el gesto, el
//             hilo sigue recibiendo la pulsación y ningún botón se activa (criterio 4 del brief).
//             El marcador sigue el dedo (X e Y) para validar ejes y PRESS_LOCK en hardware.
//
// Convenio de coordenadas (igual que UILights/UIKaoss): LVGL portrait 480×800, hardware rota a
// landscape 800×480 → screen_x = LVGL_y, screen_y = 479 − LVGL_x.
#include "UIHilo.h"
#include "UIMode.h"
#include "UIBank.h"
#include "UIKaoss.h"
#include "UiButtons.h"
#include "UIHiloEdit.h"
#include "../hilo/HiloEngine.h"
#include "../hilo/HiloMemory.h"
#include "../config.h"
#include "lvgl.h"
#include <stdio.h>

#define PH_H   480   // alto físico (landscape)

static lv_obj_t* s_cont      = NULL;   // superposición a pantalla completa
static UiBtn     s_hold      = {};
static lv_obj_t* s_hold_sub  = NULL;   // subetiqueta ON/OFF
static UiBtn     s_preset    = {};
static UiBtn     s_info      = {};     // casilla Info = TAP de Kaos
static lv_obj_t* s_info_sub   = NULL;   // subetiqueta de Info: "HILO  M01  5st"
static lv_obj_t* s_preset_sub = NULL;   // subetiqueta de PRESET: CC de presión de la memoria
static UiBtn     s_modo      = {};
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

// Rectángulo FÍSICO (esquina sx,sy; w×h) → posición/tamaño LVGL portrait.
static void put(lv_obj_t* o, int sx, int sy, int w, int h) {
    lv_obj_set_pos(o, PH_H - sy - h, sx);
    lv_obj_set_size(o, h, w);
}

// Duplicado local del switch de UIKaoss.cpp (mismo patrón ya usado en UIBank): sin header compartido.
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

// ── Callbacks ──────────────────────────────────────────────────────────────────────────
// HOLD: alterna la MISMA variable que Kaos y el L5 del NeoTrellis; uiKaossUpdateHold() refresca
// Kaos y (por el hook) este botón. El feedback de la franja lo pone UiButtons antes que este callback.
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

// PRESET: igual que en Kaos, actúa al PULSAR — abre el editor de la memoria Hilo activa (Fase 4).
static void preset_cb(lv_event_t* e) {
    if (lv_event_get_code(e) != LV_EVENT_PRESSED) return;
    uiHiloEditShow();
}

// MODO: igual que en Kaos, actúa al PULSAR.
static void modo_cb(lv_event_t* e) {
    if (lv_event_get_code(e) != LV_EVENT_PRESSED) return;
    uiModeNext();
}

// Hilo: el marcador sigue el dedo (X e Y) y las muestras CRUDAS (px físicos) se publican al motor
// (hilo/HiloEngine), que en su tarea a ~100 Hz calcula e interpola el pitch bend (Fase 2, 2026-11-14 11:45).
// Aquí no se calcula ni se envía nada de MIDI.
static void thread_cb(lv_event_t* e) {
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
        if (s_marker) lv_obj_add_flag(s_marker, LV_OBJ_FLAG_HIDDEN);
        hiloEngineTouch(false, 0, 0);
        return;
    }
    if (code != LV_EVENT_PRESSED && code != LV_EVENT_PRESSING) return;
    lv_indev_t* indev = lv_indev_get_act();
    if (!indev) return;
    lv_point_t pt;
    lv_indev_get_point(indev, &pt);
    int sx = pt.y;               // screen_x = LVGL_y
    int sy = (PH_H - 1) - pt.x;  // screen_y = 479 − LVGL_x
    hiloEngineTouch(true, (int16_t)sx, (int16_t)sy);
    if (!s_marker) return;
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
    lv_obj_add_flag(s_cont, LV_OBJ_FLAG_HIDDEN);   // oculta; el UiController la muestra al arrancar (modo por defecto)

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

    // ── Franja superior: HOLD | PRESET | Info | MODO (forma de botón de Kaos, franja hacia el hilo) ──
    const int x1 = HILO_BTN_W + HILO_STRIP_GAP;                              // 160
    const int xm = 800 - HILO_BTN_W;                                         // 650
    const int xi = x1 + HILO_BTN_W + HILO_STRIP_GAP;                         // 320
    const int wi = xm - HILO_STRIP_GAP - xi;                                 // 320
    const UiBtnEdge edge = UiBtnEdge::BOTTOM;                                // el borde que mira al hilo

    s_hold = uiBtnCreate(s_cont, 0, 0, HILO_BTN_W, HILO_STRIP_H, edge, "HOLD",
                         uiBtnColorsHold(), hold_cb, NULL);
    s_hold_sub = uiBtnAddSub(s_hold.obj, "OFF", COL_TEXT_DIM);

    // PRESET: abre el editor de la memoria Hilo activa (Fase 4); la subetiqueta resume los CC de presión
    s_preset = uiBtnCreate(s_cont, x1, 0, HILO_BTN_W, HILO_STRIP_H, edge, "PRESET",
                           uiBtnColorsPreset(synthColorH()), preset_cb, NULL);
    s_preset_sub = uiBtnAddSub(s_preset.obj, "", COL_TEXT_DIM);

    // Info = TAP de Kaos: nombre del synth; la subetiqueta indica el modo y la memoria activa
    s_info = uiBtnCreate(s_cont, xi, 0, wi, HILO_STRIP_H, edge, synthNameH(),
                         uiBtnColorsSynth(synthColorH()), info_cb, NULL);
    s_info_sub = uiBtnAddSub(s_info.obj, "HILO", COL_TEXT_DIM);

    // MODO: color y subetiqueta del modo SIGUIENTE (Kaos), igual que "LIGHTS >" en Kaos
    s_modo = uiBtnCreate(s_cont, xm, 0, HILO_BTN_W, HILO_STRIP_H, edge, "MODO",
                         uiBtnColorsMode(COL_UIMODE_EXPRESSIF), modo_cb, NULL);
    uiBtnAddSub(s_modo.obj, "KAOS >", COL_UIMODE_EXPRESSIF);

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
// Misma lógica de color que uiKaossUpdateSynth(): acento = synth; reposo de TAP = COL_BTN_TAP,
// reposo de PRESET = 20 % del synth.
void uiHiloUpdateInfo() {
    if (!s_info.obj) return;
    hiloMemSyncToSynth();   // recarga la memoria si cambió el synth (punto común de todos los cambios de synth)
    uint32_t col = synthColorH();
    lv_label_set_text(s_info.lbl, synthNameH());
    uiBtnSetColors(s_info, col, COL_BTN_TAP);
    uiBtnSetColors(s_preset, col, uiBtnDarken(col, 20));
    if (s_thread_ln) lv_obj_set_style_bg_color(s_thread_ln, lv_color_hex(col), 0);
    // Memoria activa (Fase 4): "HILO  M03  5st" y el resumen de los CC de presión en PRESET
    if (s_info_sub) {
        char b[32];
        snprintf(b, sizeof(b), "HILO  M%02u  %ust", (unsigned)(hiloMemGetPreset() + 1), (unsigned)hiloMemSlot().scaleSt);
        lv_label_set_text(s_info_sub, b);
    }
    if (s_preset_sub) lv_label_set_text(s_preset_sub, hiloMemLine2());
}

// Igual que uiKaossUpdateHold(): fondo, subetiqueta ON/OFF y franja (acento si ON, reposo si OFF).
void uiHiloUpdateHold() {
    if (!s_hold.obj || !s_hold_sub) return;
    bool on = g_holdMode;
    lv_obj_set_style_bg_color(s_hold.obj, lv_color_hex(on ? (uint32_t)COL_BTN_HOLD : (uint32_t)COL_BTN_BG), 0);
    lv_label_set_text(s_hold_sub, on ? "ON" : "OFF");
    lv_obj_set_style_text_color(s_hold_sub, lv_color_hex(on ? (uint32_t)COL_FUNC_HOLD : (uint32_t)COL_TEXT_DIM), 0);
    uiBtnSetStrip(s_hold, on ? uiBtnAccent(s_hold) : uiBtnDim(s_hold));
}
