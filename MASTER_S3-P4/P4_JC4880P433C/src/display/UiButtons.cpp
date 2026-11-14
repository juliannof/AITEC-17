// display/UiButtons.cpp — FORMA de botón validada de Kaos (AITEC 2026-11-14 11:36)
// Ver UiButtons.h. Construcción copiada literalmente de UIKaoss.cpp::make_btn para que Kaos quede
// idéntico; la única novedad es poder elegir posición/tamaño/borde de la franja.
#include "UiButtons.h"
#include "../config.h"

#define UIBTN_PH_H    P4_W   // alto físico landscape (480) = ancho LVGL portrait
#define UIBTN_STRIP   4      // grosor de la franja (px), el de Kaos

struct UiBtnCtx {
    lv_obj_t* strip;
    uint32_t  accent;
    uint32_t  dim;
};

// ── Helpers de color (movidos de UIKaoss.cpp tal cual) ────────────────────────────────────
uint32_t uiBtnDarken(uint32_t col, uint8_t pct) {
    uint8_t r = (uint8_t)(((col >> 16) & 0xFF) * pct / 100);
    uint8_t g = (uint8_t)(((col >>  8) & 0xFF) * pct / 100);
    uint8_t b = (uint8_t)(( col        & 0xFF) * pct / 100);
    return ((uint32_t)r << 16) | ((uint32_t)g << 8) | b;
}

static uint8_t brighten(uint8_t c) {
    uint16_t v = (uint16_t)c * 3;
    return (v > 255) ? 255 : (uint8_t)v;
}

void uiBtnStripLit(lv_obj_t* strip, uint32_t accent, uint32_t dim, bool lit) {
    if (!strip) return;
    if (lit) {
        lv_obj_set_style_bg_color(strip,
            lv_color_make(brighten((accent >> 16) & 0xFF),
                          brighten((accent >>  8) & 0xFF),
                          brighten( accent        & 0xFF)), 0);
    } else {
        lv_obj_set_style_bg_color(strip, lv_color_hex(dim), 0);
    }
}

// ── Esquemas de color de Kaos ─────────────────────────────────────────────────────────────
UiBtnColors uiBtnColorsHold()                     { return { COL_FUNC_HOLD, COL_BTN_HOLD, COL_BTN_BG }; }
UiBtnColors uiBtnColorsSynth(uint32_t synthCol)   { return { synthCol, COL_BTN_TAP, COL_BTN_BG }; }
UiBtnColors uiBtnColorsPreset(uint32_t synthCol)  { return { synthCol, uiBtnDarken(synthCol, 20), COL_BTN_BG }; }
UiBtnColors uiBtnColorsMode(uint32_t nextModeCol) { return { nextModeCol, COL_BTN_MODE, COL_BTN_MODE }; }
UiBtnColors uiBtnColorsNeutral(uint32_t accent)   { return { accent, uiBtnDarken(accent, 20), COL_BTN_BG }; }

static void rot_label(lv_obj_t* lbl) {
    lv_obj_set_style_transform_rotation(lbl, 900, 0);
    lv_obj_set_style_transform_pivot_x(lbl, LV_PCT(50), 0);
    lv_obj_set_style_transform_pivot_y(lbl, LV_PCT(50), 0);
}

// Feedback automático de la franja: pulsar → acento ×3; soltar/perder → reposo. Libera el contexto al borrar.
static void feedback_cb(lv_event_t* e) {
    UiBtnCtx* c = (UiBtnCtx*)lv_event_get_user_data(e);
    if (!c) return;
    switch (lv_event_get_code(e)) {
        case LV_EVENT_PRESSED:    uiBtnStripLit(c->strip, c->accent, c->dim, true);  break;
        case LV_EVENT_RELEASED:
        case LV_EVENT_PRESS_LOST: uiBtnStripLit(c->strip, c->accent, c->dim, false); break;
        case LV_EVENT_DELETE:     lv_free(c); break;
        default: break;
    }
}

UiBtn uiBtnCreate(lv_obj_t* parent, int sx, int sy, int w, int h, UiBtnEdge edge,
                  const char* label, const UiBtnColors& colors,
                  lv_event_cb_t cb, void* user, bool autoFeedback,
                  const lv_font_t* font, int lblOffset) {
    UiBtn out = {};

    // ── Botón (idéntico a UIKaoss::make_btn) ─────────────────────────────────────────────
    lv_obj_t* btn = lv_obj_create(parent);
    lv_obj_set_pos(btn, UIBTN_PH_H - sy - h, sx);   // rect físico → LVGL portrait
    lv_obj_set_size(btn, h, w);
    lv_obj_set_style_bg_color(btn, lv_color_hex(colors.bg), 0);
    lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(btn, 0, 0);
    lv_obj_set_style_radius(btn, 0, 0);
    lv_obj_set_style_pad_all(btn, 0, 0);
    lv_obj_clear_flag(btn, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(btn, LV_OBJ_FLAG_CLICKABLE);

    // ── Franja: 4 px pegada al borde físico elegido (coordenadas locales del botón) ──────
    int px, py, pw, ph;   // pos y tamaño LVGL locales de la franja
    switch (edge) {
        case UiBtnEdge::TOP:    px = h - UIBTN_STRIP; py = 0;           pw = UIBTN_STRIP; ph = w;           break;
        case UiBtnEdge::BOTTOM: px = 0;               py = 0;           pw = UIBTN_STRIP; ph = w;           break;
        case UiBtnEdge::LEFT:   px = 0;               py = 0;           pw = h;           ph = UIBTN_STRIP; break;
        default: /* RIGHT */    px = 0;               py = w - UIBTN_STRIP; pw = h;       ph = UIBTN_STRIP; break;
    }
    lv_obj_t* strip = lv_obj_create(btn);
    lv_obj_set_pos(strip, px, py);
    lv_obj_set_size(strip, pw, ph);
    lv_obj_set_style_bg_color(strip, lv_color_hex(colors.dim), 0);
    lv_obj_set_style_bg_opa(strip, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(strip, 0, 0);
    lv_obj_set_style_radius(strip, 0, 0);
    lv_obj_set_style_pad_all(strip, 0, 0);
    lv_obj_clear_flag(strip, LV_OBJ_FLAG_CLICKABLE);

    // ── Etiqueta principal ───────────────────────────────────────────────────────────────
    lv_obj_t* lbl = lv_label_create(btn);
    lv_label_set_text(lbl, label ? label : "");
    lv_obj_set_style_text_color(lbl, lv_color_hex(COL_TEXT), 0);
    lv_obj_set_style_text_font(lbl, font ? font : &lv_font_montserrat_24, 0);
    lv_obj_align(lbl, LV_ALIGN_CENTER, lblOffset, 0);
    rot_label(lbl);

    // ── Callbacks: primero el feedback (si procede), luego el del llamador ───────────────
    UiBtnCtx* ctx = nullptr;
    if (autoFeedback) {
        ctx = (UiBtnCtx*)lv_malloc(sizeof(UiBtnCtx));
        if (ctx) {
            ctx->strip = strip; ctx->accent = colors.accent; ctx->dim = colors.dim;
            lv_obj_add_event_cb(btn, feedback_cb, LV_EVENT_ALL, ctx);
        }
    }
    if (cb) lv_obj_add_event_cb(btn, cb, LV_EVENT_ALL, user);

    out.obj = btn; out.strip = strip; out.lbl = lbl; out.ctx = ctx;
    return out;
}

lv_obj_t* uiBtnAddSub(lv_obj_t* btnObj, const char* text, uint32_t col) {
    if (!btnObj) return nullptr;
    lv_obj_t* sub = lv_label_create(btnObj);
    lv_label_set_text(sub, text ? text : "");
    lv_obj_set_style_text_color(sub, lv_color_hex(col), 0);
    lv_obj_set_style_text_font(sub, &lv_font_montserrat_14, 0);
    lv_obj_align(sub, LV_ALIGN_CENTER, -15, 0);
    rot_label(sub);
    return sub;
}

void uiBtnSetStrip(const UiBtn& b, uint32_t col) {
    if (b.strip) lv_obj_set_style_bg_color(b.strip, lv_color_hex(col), 0);
}

void uiBtnSetColors(const UiBtn& b, uint32_t accent, uint32_t dim) {
    if (b.ctx) { b.ctx->accent = accent; b.ctx->dim = dim; }
    uiBtnSetStrip(b, dim);
}

uint32_t uiBtnAccent(const UiBtn& b) { return b.ctx ? b.ctx->accent : 0; }
uint32_t uiBtnDim(const UiBtn& b)    { return b.ctx ? b.ctx->dim : 0; }
