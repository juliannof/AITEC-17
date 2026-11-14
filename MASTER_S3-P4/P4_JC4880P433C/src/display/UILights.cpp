// display/UILights.cpp — Pantalla LIGHTS: control de brillo de los dos WLED (AITEC 2026-10-12 15:54)
//
// Fase 2, primera parte: un lv_slider estándar por dispositivo (Lamparita 191 y
// Led Ordenador 195). Mover el slider enciende la luz a ese brillo; en 0 la apaga.
// Las órdenes van a la tarea WLED (Core0) con "último valor gana" (wledSetBrightness),
// así que se puede mover sin saturar al S2 del 195. Nunca hay HTTP en este task.
//
// Convenio de coordenadas (igual que UIKaoss/UIBank): LVGL portrait 480×800,
// hardware rota a landscape 800×480 → screen_x = LVGL_y, screen_y = 479 − LVGL_x.
// Los sliders NO se rotan: son lv_slider HORIZONTALES nativos (ancho > alto), que en la
// pantalla física se ven VERTICALES, como faders (2026-10-12 15:53: antes eran horizontales).
// Con ese mapeo el valor máximo queda ARRIBA sin invertir el rango. Verificado en
// LVGL 9.5.0: lv_slider aplica la transformación al punto táctil.
//
// Layout físico (800×480):
//   y  10: título "LIGHTS"                                     [símbolo WiFi] (arriba a la derecha)
//   y  50:    87%                    OFF
//   y 105: ┃ ● ┃  (barra 18×260, pomo 46; el pomo no pisa el texto)   ┃   ┃
//   y 388: LAMPARITA              LED ORDENADOR                [WIFI OTA]
//   y 424: [PRESETS ▼] bajo cada fader (lista desplegable)       [MODO]
//
// (2026-11-14 11:36) BOTONES con la FORMA validada de Kaos (display/UiButtons: colores + franja de
// 4 px, sin borde ni redondeo). El SÍMBOLO WiFi es el único indicador de red: VERDE conectado,
// ROJO no; se quitó el texto de estado. MODO sustituye a VOLVER (siguiente modo: Hilo).
//
// Nota: geometría de primera pasada, sin validar visualmente en hardware.
#include "UILights.h"
#include "UIMode.h"
#include "UiButtons.h"
#include "UIWifiCfg.h"
#include "UIPresets.h"
#include "../ota/OtaManager.h"
#include "../config.h"
#include "../lights/WledClient.h"
#include "lvgl.h"
#include <stdio.h>
#include <string.h>

#define PH_H      480
#define COL_W     240   // ancho de columna de texto (valor y nombre)
#define SL_W      18    // grosor físico de la BARRA del fader (2026-10-12 15:54: antes 64, el relleno amarillo era demasiado ancho)
#define SL_KNOB   14    // relleno del pomo: el pomo mide SL_W + 2·SL_KNOB (46 px) y es lo que se toca
#define SL_CLICK  22    // área táctil extra a cada lado de la barra
// Reparto vertical (2026-10-12 16:27): el POMO (barra + 2·SL_KNOB = 46 px) sobresale SL_KNOB_HALF por
// cada extremo del recorrido, así que el fader se acorta lo justo para que el pomo
// no pise el valor (arriba) ni el nombre (abajo).
#define SL_KNOB_HALF  ((SL_W + 2 * SL_KNOB) / 2)               // 23 px
#define VAL_Y         50                                       // valor: 50..78
#define VAL_H         28
#define CAP_Y         392                                      // nombre: 392..420; PRESETS ▼ en 424
#define SL_TOP        (VAL_Y + VAL_H + 4 + SL_KNOB_HALF)       // 105: el pomo arriba llega a 82
#define SL_H          (CAP_Y - 4 - SL_KNOB_HALF - SL_TOP)      // 260: el pomo abajo llega a 388

// Centro físico (x) de cada columna.
static const int      kColCX[WLED_DEV_COUNT] = { 200, 440 };
static const char*    kName[WLED_DEV_COUNT]  = { "LAMPARITA", "LED ORDENADOR" };

static lv_obj_t*   s_cont   = NULL;
static lv_obj_t*   s_sl[WLED_DEV_COUNT];
static lv_obj_t*   s_val[WLED_DEV_COUNT];
static UiBtn       s_wifi   = {};       // símbolo WiFi = indicador de red (2026-11-14 11:36)
static int         s_wifiOk = -1;       // último estado pintado (-1 = ninguno): no repintar sin cambios
static lv_timer_t* s_tmr    = NULL;
static bool        s_open   = false;
static char        s_valTxt[WLED_DEV_COUNT][8];
static uint32_t    s_touchTick[WLED_DEV_COUNT];     // lv_tick del último valor movido por el usuario (2026-10-12 16:24)
static bool        s_touched[WLED_DEV_COUNT];
#define UI_HOLD_MS 3000   // tras mover un fader, el valor del usuario manda: no se resincroniza con estados antiguos

static void rot_label(lv_obj_t* lbl) {
    lv_obj_set_style_transform_rotation(lbl, 900, 0);
    lv_obj_set_style_transform_pivot_x(lbl, LV_PCT(50), 0);
    lv_obj_set_style_transform_pivot_y(lbl, LV_PCT(50), 0);
}

// Objeto SIN rotar en coordenadas físicas: esquina (sx,sy), w×h.
static void put(lv_obj_t* o, int sx, int sy, int w, int h) {
    lv_obj_set_pos(o, PH_H - sy - h, sx);
    lv_obj_set_size(o, h, w);
}

// Label ROTADO 90°, de tamaño de diseño landscape w×h, centrado en el rectángulo físico.
static void place_rot(lv_obj_t* o, int sx, int sy, int w, int h) {
    int cx = PH_H - sy - h / 2;
    int cy = sx + w / 2;
    lv_obj_set_size(o, w, h);
    lv_obj_set_pos(o, cx - w / 2, cy - h / 2);
    rot_label(o);
}

static lv_obj_t* make_label(const char* text, const lv_font_t* font, uint32_t col,
                            lv_text_align_t align, int sx, int sy, int w, int h) {
    lv_obj_t* l = lv_label_create(s_cont);
    lv_label_set_text(l, text);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(col), 0);
    lv_obj_set_style_text_align(l, align, 0);
    place_rot(l, sx, sy, w, h);
    return l;
}

// 0 → "OFF"; 1..255 → porcentaje. Solo repinta si cambia el texto.
static void set_val_label(int d, int v) {
    char t[8];
    if (v <= 0) snprintf(t, sizeof(t), "OFF");
    else        snprintf(t, sizeof(t), "%d%%", (v * 100 + 127) / 255);
    if (strcmp(t, s_valTxt[d]) == 0) return;
    strlcpy(s_valTxt[d], t, sizeof(s_valTxt[d]));
    lv_label_set_text(s_val[d], t);
}

static void slider_cb(lv_event_t* e) {
    if (lv_event_get_code(e) != LV_EVENT_VALUE_CHANGED) return;
    int d = (int)(uintptr_t)lv_event_get_user_data(e);
    int v = lv_slider_get_value(s_sl[d]);
    set_val_label(d, v);
    s_touchTick[d] = lv_tick_get();
    s_touched[d]   = true;
    wledSetBrightness((WledDev)d, (uint8_t)v);   // no bloquea; la tarea WLED lo envía
}

// Refleja el estado real de cada WLED en su slider (si el usuario no lo está moviendo).
static void sync_from_state() {
    for (int d = 0; d < WLED_DEV_COUNT; d++) {
        WledState st;
        if (lv_slider_is_dragged(s_sl[d]) || !wledGetCached((WledDev)d, st)) continue;
        if (s_touched[d] && lv_tick_elaps(s_touchTick[d]) < UI_HOLD_MS) continue;   // el valor marcado manda
        int v = st.on ? (int)st.bri : 0;
        if (lv_slider_get_value(s_sl[d]) != v) lv_slider_set_value(s_sl[d], v, LV_ANIM_OFF);
        set_val_label(d, v);
    }
}

// Símbolo WiFi = indicador de red (2026-11-14 11:36): verde conectado, rojo no. Sin texto.
// Cualquier estado que no sea CONECTADO (conectando, fallo, sin credenciales, apagado) es rojo.
static void set_wifi(bool ok) {
    if (!s_wifi.obj || s_wifiOk == (ok ? 1 : 0)) return;   // no invalidar sin cambios
    s_wifiOk = ok ? 1 : 0;
    uint32_t col = ok ? (uint32_t)COL_WIFI_OK : (uint32_t)COL_WIFI_KO;
    lv_obj_set_style_text_color(s_wifi.lbl, lv_color_hex(col), 0);
    uiBtnSetColors(s_wifi, col, uiBtnDarken(col, 20));      // franja de reposo y acento al pulsar
}

static void tick_cb(lv_timer_t* t) {
    (void)t;
    if (!s_open) return;
    if (!g_sleeping) wledWifiRequest();   // (2026-10-12 16:13) WiFi bajo demanda: mientras se miran/operan las luces
    sync_from_state();
    set_wifi(wledWifiState() == WLED_WIFI_CONNECTED);
}

static void wifi_btn_cb(lv_event_t* e) {
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    uiWifiCfgShow();
}

// Botón PRESETS bajo cada fader (2026-10-12 16:05): abre la lista desplegable de ESE dispositivo.
static void presets_main_cb(lv_event_t* e) {
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    uiPresetsShow(WLED_DEV_MAIN);
}
static void presets_ws_cb(lv_event_t* e) {
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    uiPresetsShow(WLED_DEV_WS);
}

static void back_btn_cb(lv_event_t* e) {
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    uiModeNext();   // MODO: Lights → Hilo (2026-11-14 11:36, antes VOLVER → ExPressif)
}

// WIFI OTA (2026-11-14 10:41): un toque → reinicio en modo OTA-only. Sin confirmación,
// igual que la entrada "WiFi OTA" del SAT del S2 (ver ota/OtaManager.h).
static void ota_btn_cb(lv_event_t* e) {
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    otaRequestReboot();
}

// Botones con la FORMA de Kaos (2026-11-14 11:36): display/UiButtons — colores + franja de 4 px, sin
// borde ni redondeo. Sustituye a los antiguos make_button/make_subtle_button (contorno de 2 px y
// esquinas de 8 px). Etiqueta única centrada (lblOffset 0) salvo que se pase subetiqueta. Las acciones
// siguen disparándose en CLICKED (los callbacks lo comprueban).
static UiBtn mk_btn(const char* text, int sx, int sy, int w, int h, UiBtnEdge edge, lv_event_cb_t cb,
                    const UiBtnColors& colors, const lv_font_t* font = nullptr, int lblOffset = 0) {
    return uiBtnCreate(s_cont, sx, sy, w, h, edge, text, colors, cb, NULL, true, font, lblOffset);
}

void uiLightsCreate(lv_obj_t* parent) {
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

    make_label("LIGHTS", &lv_font_montserrat_24, COL_UIMODE_LIGHTS, LV_TEXT_ALIGN_LEFT, 24, 10, 300, 32);

    for (int d = 0; d < WLED_DEV_COUNT; d++) {
        int cx = kColCX[d];

        // Valor encima del fader.
        s_val[d] = make_label("OFF", &lv_font_montserrat_24, COL_TEXT, LV_TEXT_ALIGN_CENTER,
                              cx - COL_W / 2, VAL_Y, COL_W, VAL_H);
        strlcpy(s_valTxt[d], "OFF", sizeof(s_valTxt[d]));

        // lv_slider estándar. Horizontal NATIVO (ancho > alto) = vertical en pantalla;
        // el máximo queda arriba sin invertir el rango.
        lv_obj_t* sl = lv_slider_create(s_cont);
        put(sl, cx - SL_W / 2, SL_TOP, SL_W, SL_H);
        lv_slider_set_range(sl, 0, 255);
        lv_slider_set_value(sl, 0, LV_ANIM_OFF);
        lv_obj_set_style_bg_color(sl, lv_color_hex(COL_BTN_BG), LV_PART_MAIN);
        lv_obj_set_style_bg_color(sl, lv_color_hex(COL_UIMODE_LIGHTS), LV_PART_INDICATOR);
        lv_obj_set_style_bg_color(sl, lv_color_hex(COL_TEXT), LV_PART_KNOB);
        lv_obj_set_style_pad_all(sl, SL_KNOB, LV_PART_KNOB);   // pomo grande sobre barra fina
        lv_obj_set_ext_click_area(sl, SL_CLICK);               // la barra es fina: más área táctil
        lv_obj_add_event_cb(sl, slider_cb, LV_EVENT_VALUE_CHANGED, (void*)(uintptr_t)d);
        s_sl[d] = sl;

        // Nombre debajo.
        make_label(kName[d], &lv_font_montserrat_18, COL_TEXT, LV_TEXT_ALIGN_CENTER,
                   cx - COL_W / 2, CAP_Y, COL_W, 28);
    }

    // Símbolo WiFi (2026-11-14 11:36): es el ÚNICO indicador de red — verde conectado, rojo no — y sigue
    // abriendo la configuración. Sin texto de estado. Arriba a la derecha, a la altura del título;
    // franja por debajo (hacia los faders). Arranca en rojo; tick_cb/uiLightsShow lo ponen en verde.
    s_wifi = mk_btn(LV_SYMBOL_WIFI, 724, 10, 60, 48, UiBtnEdge::BOTTOM, wifi_btn_cb,
                    uiBtnColorsNeutral(COL_WIFI_KO), &lv_font_montserrat_24);
    lv_obj_set_style_text_color(s_wifi.lbl, lv_color_hex(COL_WIFI_KO), 0);
    s_wifiOk = 0;

    // PRESETS (2026-10-12 16:05): un botón con desplegable por dispositivo, bajo el nombre. La franja
    // va arriba (hacia el fader).
    const UiBtnColors cLights = uiBtnColorsNeutral(COL_UIMODE_LIGHTS);
    mk_btn("PRESETS  " LV_SYMBOL_DOWN, kColCX[WLED_DEV_MAIN] - 100, 424, 200, 44, UiBtnEdge::TOP, presets_main_cb, cLights);
    mk_btn("PRESETS  " LV_SYMBOL_DOWN, kColCX[WLED_DEV_WS]   - 100, 424, 200, 44, UiBtnEdge::TOP, presets_ws_cb,   cLights);

    // MODO (sustituye a VOLVER): colores y subetiqueta del modo SIGUIENTE (Hilo), como el MODO de Kaos.
    UiBtn modo = mk_btn("MODO", 620, 398, 164, 72, UiBtnEdge::TOP, back_btn_cb,
                        uiBtnColorsMode(COL_UIMODE_HILO), nullptr, 15);
    uiBtnAddSub(modo.obj, "HILO >", COL_UIMODE_HILO);

    // WIFI OTA (2026-11-14 10:41): geometría de primera pasada (520,330 200×60), ajustar en hardware.
    // Franja a la izquierda (hacia los faders); rojo OTA.
    mk_btn("WIFI OTA", 520, 330, 200, 60, UiBtnEdge::LEFT, ota_btn_cb, uiBtnColorsNeutral(COL_OTA));

    s_tmr = lv_timer_create(tick_cb, 500, NULL);
    lv_timer_pause(s_tmr);
}

void uiLightsShow() {
    if (!s_cont) return;
    lv_obj_clear_flag(s_cont, LV_OBJ_FLAG_HIDDEN);
    s_open = true;   // (2026-11-14 11:28) g_lightsOpen lo publica ui/UiController.cpp, no esta vista
    wledWifiRequest();              // abrir Lights = demanda inmediata
    sync_from_state();
    set_wifi(wledWifiState() == WLED_WIFI_CONNECTED);   // símbolo WiFi al instante, sin esperar al timer (2026-11-14 11:36)
    if (s_tmr) lv_timer_resume(s_tmr);
}

void uiLightsHide() {
    if (!s_cont) return;
    uiWifiCfgHide();   // la pantalla de WiFi pertenece al modo Lights
    uiPresetsHide();   // y la lista de presets
    if (s_tmr) lv_timer_pause(s_tmr);
    lv_obj_add_flag(s_cont, LV_OBJ_FLAG_HIDDEN);
    s_open = false;
}

bool uiLightsIsOpen() { return s_open; }
