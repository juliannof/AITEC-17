// display/UiButtons.h — FORMA de botón del ExPressif, la validada de Kaos (AITEC 2026-11-14 11:36)
//
// Regla del usuario: lo validado de la UI de botones de Kaos es SU FORMA — los COLORES y la FRANJA —,
// no sus posiciones ni tamaños. Todas las pantallas (Kaos, Hilo, Lights) construyen sus botones con
// este componente; cada una pone la posición y el tamaño que le convenga.
//
// La forma (copiada literalmente de UIKaoss.cpp::make_btn):
//   · fondo oscuro `bg`, SIN borde, radio 0, sin scroll, clicable;
//   · FRANJA de 4 px pegada al borde que mira al contenido: color `dim` en reposo, y al pulsar el
//     acento aclarado ×3 (como Kaos); un estado "activo" (HOLD ON) deja la franja en `accent`;
//   · etiqueta montserrat_24 en COL_TEXT con desplazamiento +15 (arriba en pantalla) y, opcional,
//     subetiqueta montserrat_14 con desplazamiento −15.
//
// Coordenadas FÍSICAS landscape 800×480 (esquina sx,sy; ancho w; alto h) — el componente hace la
// conversión al LVGL portrait rotado (screen_x = LVGL_y, screen_y = 479 − LVGL_x).
#pragma once
#include "lvgl.h"
#include <stdint.h>

// Lado FÍSICO del botón donde va la franja (el que mira al contenido).
enum class UiBtnEdge : uint8_t { TOP, BOTTOM, LEFT, RIGHT };

// Esquema de colores de un botón: acento (pulsado/activo), reposo de la franja y fondo.
struct UiBtnColors { uint32_t accent, dim, bg; };

// Esquemas de Kaos, en UN solo sitio (los valores salen de config.h / UIKaoss original):
UiBtnColors uiBtnColorsHold();                    // HOLD:   COL_FUNC_HOLD / COL_BTN_HOLD / COL_BTN_BG
UiBtnColors uiBtnColorsSynth(uint32_t synthCol);  // TAP:    synth / COL_BTN_TAP / COL_BTN_BG
UiBtnColors uiBtnColorsPreset(uint32_t synthCol); // PRESET: synth / 20 % del synth / COL_BTN_BG
UiBtnColors uiBtnColorsMode(uint32_t nextModeCol);// MODO:   color del modo SIGUIENTE / COL_BTN_MODE / COL_BTN_MODE
UiBtnColors uiBtnColorsNeutral(uint32_t accent);  // resto de acciones: acento / 20 % / COL_BTN_BG

struct UiBtnCtx;   // opaco (solo con feedback automático)
struct UiBtn {
    lv_obj_t* obj;     // el botón
    lv_obj_t* strip;   // la franja
    lv_obj_t* lbl;     // etiqueta principal
    UiBtnCtx* ctx;     // colores vivos (NULL si autoFeedback = false)
};

// Crea un botón. `cb` (opcional) se registra con LV_EVENT_ALL y `user` como user_data, igual que Kaos.
// autoFeedback = true: el componente ilumina la franja al pulsar y la apaga al soltar (registra su
// propio callback ANTES que `cb`, así `cb` puede imponer después el estado activo). Kaos lo pone a
// false porque ya lo hace en su btn_event_cb. lblOffset: 15 si el botón lleva subetiqueta (Kaos),
// 0 para etiqueta única centrada. font: NULL = montserrat_24 (Kaos).
UiBtn uiBtnCreate(lv_obj_t* parent, int sx, int sy, int w, int h, UiBtnEdge edge,
                  const char* label, const UiBtnColors& colors,
                  lv_event_cb_t cb = nullptr, void* user = nullptr,
                  bool autoFeedback = true, const lv_font_t* font = nullptr, int lblOffset = 15);

// Subetiqueta montserrat_14 con desplazamiento −15 (abajo en pantalla). Devuelve el label.
lv_obj_t* uiBtnAddSub(lv_obj_t* btnObj, const char* text, uint32_t col);

// Color de la franja ahora mismo: ilumina (acento ×3) o reposo (dim). Función libre: Kaos la usa con sus arrays.
void uiBtnStripLit(lv_obj_t* strip, uint32_t accent, uint32_t dim, bool lit);

// Fija el color de la franja explícitamente (p. ej. HOLD ON → acento).
void uiBtnSetStrip(const UiBtn& b, uint32_t col);

// Cambia acento y reposo de un botón con feedback automático (p. ej. al cambiar de synth) y repinta la franja en reposo.
void uiBtnSetColors(const UiBtn& b, uint32_t accent, uint32_t dim);
uint32_t uiBtnAccent(const UiBtn& b);
uint32_t uiBtnDim(const UiBtn& b);

// Oscurece 'col' a 'pct'% de brillo (el mismo cálculo que usaba UIKaoss::darken).
uint32_t uiBtnDarken(uint32_t col, uint8_t pct);
