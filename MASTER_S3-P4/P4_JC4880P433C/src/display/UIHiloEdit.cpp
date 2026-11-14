// display/UIHiloEdit.cpp — Editor de la memoria del modo HILO (AITEC 2026-11-14 12:55)
//
// Layout físico landscape 800×480 (convenio de UILights/UIHilo: screen_x = LVGL_y, screen_y = 479 − LVGL_x):
//   título "HILO  M01 · JV-2080" arriba;
//   dos columnas de 5 filas [nombre | valor | − | +]: izquierda ESCALA, BEND SYNTH, Y>CC A, Y>CC B, SENS Y;
//   derecha LFO, LFO HZ, LFO PROF., LFO RETARDO, PROF. x Y;
//   abajo [CANCELAR] [GUARDAR].
// El BEND RANGE es del SYNTH (afecta a las 20 memorias), igual que el canal en el editor de Kaos.
// Geometría de primera pasada, sin validar en hardware.
#include "UIHiloEdit.h"
#include "UIHilo.h"
#include "UiButtons.h"
#include "../hilo/HiloMemory.h"
#include "../nvs/HiloStore.h"
#include "../kaoss/KaosParams.h"
#include "../config.h"
#include "lvgl.h"
#include <stdio.h>

#define PH_H 480

enum Field { F_SCALE, F_BEND, F_CCA, F_CCB, F_SENS, F_LFO, F_RATE, F_DEPTH, F_DELAY, F_DEPTHY, F_COUNT };
static const char* kName[F_COUNT] = {
    "ESCALA", "BEND SYNTH", "Y > CC A", "Y > CC B", "SENS Y",
    "LFO", "LFO HZ", "LFO PROF.", "LFO RETARDO", "PROF. x Y"
};

#define ROW_Y0     56
#define ROW_PITCH  64
#define ROW_H      54
#define COL_L      10
#define COL_R      410

static lv_obj_t* s_cont  = NULL;
static lv_obj_t* s_title = NULL;
static lv_obj_t* s_val[F_COUNT]  = {};
static lv_obj_t* s_hint[F_COUNT] = {};   // nombre del CC (solo filas CC A / CC B)
static bool      s_open  = false;

static ExSynth  s_synth    = ExSynth::JV2080;
static uint8_t  s_slot     = 0;
static HiloSlot s_pend     = {};
static uint8_t  s_pendBend = HILO_BEND_RANGE_ST;

struct StepCtx { uint8_t field; int8_t dir; };
static StepCtx s_ctx[F_COUNT][2];

static const char* synthLabel(ExSynth s) {
    switch (s) {
        case ExSynth::JV2080: return "JV-2080";
        case ExSynth::TRITON: return "TRITON";
        case ExSynth::TG55:   return "TG55";
        case ExSynth::D110:   return "D-110";
        case ExSynth::WAVE:   return "WAVE";
        case ExSynth::MOTIF:  return "MOTIF";
        default:              return "?";
    }
}

static void rot_label(lv_obj_t* lbl) {
    lv_obj_set_style_transform_rotation(lbl, 900, 0);
    lv_obj_set_style_transform_pivot_x(lbl, LV_PCT(50), 0);
    lv_obj_set_style_transform_pivot_y(lbl, LV_PCT(50), 0);
}

// Label ROTADO 90°, caja de diseño landscape w×h centrada en el rectángulo físico (sx,sy).
static lv_obj_t* make_label(const char* text, const lv_font_t* font, uint32_t col, lv_text_align_t align,
                            int sx, int sy, int w, int h) {
    lv_obj_t* l = lv_label_create(s_cont);
    lv_label_set_text(l, text);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(col), 0);
    lv_obj_set_style_text_align(l, align, 0);
    int cx = PH_H - sy - h / 2;
    int cy = sx + w / 2;
    lv_obj_set_size(l, w, h);
    lv_obj_set_pos(l, cx - w / 2, cy - h / 2);
    rot_label(l);
    return l;
}

static int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

// CC con "sin asignar" como paso previo al 0: NONE ↔ 0..127
static uint8_t stepCC(uint8_t cur, int dir) {
    int v = (cur == HILO_CC_NONE) ? -1 : (int)cur;
    v = clampi(v + dir, -1, 127);
    return (v < 0) ? (uint8_t)HILO_CC_NONE : (uint8_t)v;
}

static void adjust(int f, int dir) {
    switch (f) {
        case F_SCALE:  s_pend.scaleSt    = (uint8_t)clampi((int)s_pend.scaleSt + dir, 1, 24);      break;
        case F_BEND:   s_pendBend        = (uint8_t)clampi((int)s_pendBend + dir, 1, 24);          break;
        case F_CCA:    s_pend.ccA        = stepCC(s_pend.ccA, dir);                                break;
        case F_CCB:    s_pend.ccB        = stepCC(s_pend.ccB, dir);                                break;
        case F_SENS:   s_pend.sens       = (uint8_t)clampi((int)s_pend.sens + dir * 10, 10, 100);  break;
        case F_LFO:    s_pend.lfoOn      = s_pend.lfoOn ? 0 : 1;                                   break;
        case F_RATE:   s_pend.lfoRate10  = (uint8_t)clampi((int)s_pend.lfoRate10 + dir * 5, 5, 100); break;
        case F_DEPTH:  s_pend.lfoDepth   = (uint8_t)clampi((int)s_pend.lfoDepth + dir * 5, 0, 100); break;
        case F_DELAY:  s_pend.lfoDelay10 = (uint8_t)clampi((int)s_pend.lfoDelay10 + dir, 0, 20);   break;
        case F_DEPTHY: s_pend.lfoDepthY  = s_pend.lfoDepthY ? 0 : 1;                               break;
        default: break;
    }
}

static void refresh_field(int f) {
    char b[24];
    switch (f) {
        case F_SCALE:  snprintf(b, sizeof(b), "%u st", (unsigned)s_pend.scaleSt); break;
        case F_BEND:   snprintf(b, sizeof(b), "+-%u st", (unsigned)s_pendBend);   break;
        case F_CCA:
        case F_CCB: {
            uint8_t cc = (f == F_CCA) ? s_pend.ccA : s_pend.ccB;
            if (cc == HILO_CC_NONE) snprintf(b, sizeof(b), "OFF");
            else                    snprintf(b, sizeof(b), "CC%u", (unsigned)cc);
            if (s_hint[f]) {
                const char* nm = (cc == HILO_CC_NONE) ? "" : kaosParamName(s_synth, cc);
                lv_label_set_text(s_hint[f], nm ? nm : "");
            }
            break;
        }
        case F_SENS:   snprintf(b, sizeof(b), "%u %%", (unsigned)s_pend.sens); break;
        case F_LFO:    snprintf(b, sizeof(b), "%s", s_pend.lfoOn ? "ON" : "OFF"); break;
        case F_RATE:   snprintf(b, sizeof(b), "%u.%u Hz", (unsigned)(s_pend.lfoRate10 / 10), (unsigned)(s_pend.lfoRate10 % 10)); break;
        case F_DEPTH:  snprintf(b, sizeof(b), "%u c", (unsigned)s_pend.lfoDepth); break;
        case F_DELAY:  snprintf(b, sizeof(b), "%u.%u s", (unsigned)(s_pend.lfoDelay10 / 10), (unsigned)(s_pend.lfoDelay10 % 10)); break;
        case F_DEPTHY: snprintf(b, sizeof(b), "%s", s_pend.lfoDepthY ? "ON" : "OFF"); break;
        default: b[0] = '\0'; break;
    }
    if (s_val[f]) lv_label_set_text(s_val[f], b);
}

static void refresh_all() {
    for (int f = 0; f < F_COUNT; f++) refresh_field(f);
    if (s_title) {
        char t[48];
        snprintf(t, sizeof(t), "HILO  M%02u  -  %s", (unsigned)(s_slot + 1), synthLabel(s_synth));
        lv_label_set_text(s_title, t);
    }
}

// ── Callbacks ───────────────────────────────────────────────────────────────────────────
// Toque = un paso; mantener pulsado repite (LV_EVENT_LONG_PRESSED_REPEAT) — útil en los CC (0-127).
static void step_cb(lv_event_t* e) {
    lv_event_code_t code = lv_event_get_code(e);
    if (code != LV_EVENT_CLICKED && code != LV_EVENT_LONG_PRESSED_REPEAT) return;
    StepCtx* c = (StepCtx*)lv_event_get_user_data(e);
    if (!c) return;
    adjust(c->field, c->dir);
    refresh_field(c->field);
}

static void save_cb(lv_event_t* e) {
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    s_pend.configured = 1;
    hiloSave(s_synth, s_slot, s_pend);
    hiloSaveBendRange(s_synth, s_pendBend);   // el bend range es del SYNTH: afecta a sus 20 memorias
    hiloMemReload();                          // recarga y pasa los parámetros al motor
    uiHiloUpdateInfo();                       // refresca Info / PRESET de la pantalla Hilo
    uiHiloEditHide();
}

static void cancel_cb(lv_event_t* e) {
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    uiHiloEditHide();
}

// ── API ─────────────────────────────────────────────────────────────────────────────────
void uiHiloEditCreate(lv_obj_t* parent) {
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

    s_title = make_label("HILO", &lv_font_montserrat_24, COL_UIMODE_HILO, LV_TEXT_ALIGN_LEFT, 10, 10, 600, 32);

    const UiBtnColors cStep = uiBtnColorsNeutral(COL_UIMODE_HILO);
    for (int f = 0; f < F_COUNT; f++) {
        const int col = (f < 5) ? COL_L : COL_R;
        const int y   = ROW_Y0 + (f % 5) * ROW_PITCH;

        make_label(kName[f], &lv_font_montserrat_16, COL_TEXT_DIM, LV_TEXT_ALIGN_LEFT, col, y + 16, 128, 22);
        s_val[f] = make_label("", &lv_font_montserrat_24, COL_TEXT, LV_TEXT_ALIGN_CENTER, col + 130, y + 4, 100, 30);
        if (f == F_CCA || f == F_CCB)
            s_hint[f] = make_label("", &lv_font_montserrat_14, COL_TEXT_DIM, LV_TEXT_ALIGN_CENTER, col + 130, y + 34, 100, 16);

        s_ctx[f][0] = { (uint8_t)f, -1 };
        s_ctx[f][1] = { (uint8_t)f, +1 };
        uiBtnCreate(s_cont, col + 240, y, 60, ROW_H, UiBtnEdge::BOTTOM, "-", cStep, step_cb, &s_ctx[f][0], true, nullptr, 0);
        uiBtnCreate(s_cont, col + 310, y, 60, ROW_H, UiBtnEdge::BOTTOM, "+", cStep, step_cb, &s_ctx[f][1], true, nullptr, 0);
    }

    uiBtnCreate(s_cont, 10,  410, 180, 60, UiBtnEdge::TOP, "CANCELAR", uiBtnColorsNeutral(COL_TEXT_DIM),
                cancel_cb, NULL, true, nullptr, 0);
    uiBtnCreate(s_cont, 200, 410, 180, 60, UiBtnEdge::TOP, "GUARDAR", uiBtnColorsNeutral(COL_WIFI_OK),
                save_cb, NULL, true, nullptr, 0);
}

void uiHiloEditShow() {
    if (!s_cont) return;
    s_synth    = (ExSynth)g_currentSynth;
    s_slot     = hiloMemGetPreset();
    s_pend     = hiloMemSlot();          // memoria activa (valores por defecto si estaba vacía)
    s_pend.configured = 1;
    s_pendBend = hiloMemBendRange();
    refresh_all();
    lv_obj_clear_flag(s_cont, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(s_cont);
    s_open = true;
}

void uiHiloEditHide() {
    if (!s_cont) return;
    lv_obj_add_flag(s_cont, LV_OBJ_FLAG_HIDDEN);
    s_open = false;
}

bool uiHiloEditIsOpen() { return s_open; }
