// config.h — ExPressif v1.0  (AITEC 2026-06-29)
// LVGL portrait 480×800, hardware rota a landscape 800×480
// Mapping: screen_x = LVGL_y,  screen_y = 479 − LVGL_x
#pragma once
#include <Arduino.h>

// ── Versionado de firmware (2026-11-14 10:59) — mismo esquema que el S2 ──────────────
// Versión = 0.{MINOR}.{FW_REVISION}: MAJOR 0 fijo (fase debug) · MINOR = nº de componentes
// con HW_STATUS=2 (cambiarlos 1→2 es decisión humana) · PATCH = FW_REVISION.
// pre_build.py lee estas líneas y genera include/fw_version.h (ver src/fw_info.h).
// HW_STATUS: 0=no implementado · 1=en progreso/sin validar · 2=funcional y validado
// HW_STATUS: Display=2     ST7701S MIPI-DSI 480x800 + LVGL v9, rotado a landscape 800x480.
// HW_STATUS: Touch=2       GT911 capacitivo.
// HW_STATUS: NeoTrellis=2  2x seesaw 4x4 RGB.
// HW_STATUS: UsbMidi=2     USB-MIDI hacia Logic Pro.
// HW_STATUS: Kaoss=2       Kaoss pad XY + presets por synth.
// HW_STATUS: Bank=1        Motif: cambio de banco bloqueado (Logic descarta CC0/CC32 y SysEx), sin validar.
// HW_STATUS: Lights=1      Control WLED Fase 2 parcial (brillo y presets), sin validar a fondo.
// HW_STATUS: WiFi=2        C6 esp-hosted, validado en banco (2026-10-12).
// HW_STATUS: Ota=1         Ciclo OTA validado (2026-11-14); flashes azules del panel en la subida pendientes.
//
// ⚠️ ============================================================ ⚠️
// 🚫  NO TOCAR FW_REVISION  —  SE GESTIONA AUTOMÁTICAMENTE       🚫
//     • pre_upload.py  →  sube en cada flash USB (pio run -t upload)
//     • pre-commit     →  sube en cada commit con cambios en el ExPressif
//     • un OTA por ElegantOTA NO lo sube (no pasa por pio upload)
// ⚠️ ============================================================ ⚠️
#define FW_REVISION 2

// ── Display — LVGL portrait ───────────────────────────────────────────
#define P4_W          480
#define P4_H          800

// ── Layout ExPressif (coordenadas LVGL portrait) ──────────────────────
//
//  LVGL portrait         →   pantalla landscape
//  ──────────────────────────────────────────────
//  TAP  pos(0,   0)   240×160  →  izq-abajo  (screen x:0→160,   y:240→480)
//  HOLD pos(240, 0)   240×160  →  izq-arriba (screen x:0→160,   y:0→240)
//  PAD  pos(0,   160) 480×480  →  centro     (screen x:160→640, y:0→480)
//  SCALE pos(240,640) 240×160  →  der-arriba (screen x:640→800, y:0→240)
//  MODO  pos(0,  640) 240×160  →  der-abajo  (screen x:640→800, y:240→480)
//
#define PAD_START_Y   150   // LVGL y donde empieza el pad (= 150px strip lateral en pantalla)
#define PAD_SIZE      500   // pad: extensión LVGL y (= 500px ancho en pantalla)
#define BTN_W         240   // botón: extensión en LVGL x (= 240px vertical en pantalla)
#define BTN_H         150   // botón: extensión en LVGL y (= 150px horizontal en pantalla)

// ── NeoTrellis I2C (v2) ───────────────────────────────────────────────
#define TRELLIS_SDA_PIN    31    // SDA=31, SCL=33 (2026-06-30)
#define TRELLIS_SCL_PIN    33
#define TRELLIS_ADDR_L     0x2F
#define TRELLIS_ADDR_R     0x2E
#define TRELLIS_BRIGHTNESS   25   // 0-255: nivel max-canal LEDs activos
#define TRELLIS_DIM_ABS       3   // 0-255: nivel max-canal LEDs en reposo
#define NEO_INTRO_MS       3000   // secuencia "matrix azul" al encender (= BOOT_SCREEN_MS) (2026-10-11 19:41)
#define NEO_INTRO_COL   0x0033FFu // azul de la estela
#define NEO_INTRO_HEAD  0xAACCFFu // cabeza de la gota (azul casi blanco)
#define TRELLIS_BR_REF       80   // % de brillo pantalla en el que BRIGHTNESS/DIM_ABS valen tal cual; L2/L6 escalan (2026-10-11 19:28)

// ── MIDI ──────────────────────────────────────────────────────────────
#define MIDI_CH           1
#define CC_X              74    // eje horizontal (cutoff / brillo)
#define CC_Y              71    // eje vertical   (resonancia / depth)
#define NOTE_VELOCITY     100

// ── Escalas ───────────────────────────────────────────────────────────
#define SCALE_MAJOR       0
#define SCALE_MINOR       1
#define SCALE_PENTA       2
#define SCALE_CHROMATIC   3
#define NUM_SCALES        4

// ── Octava ────────────────────────────────────────────────────────────
#define OCTAVE_DEFAULT    4
#define OCTAVE_MIN        1
#define OCTAVE_MAX        7

// ── Splash ────────────────────────────────────────────────────────────
#define BOOT_SCREEN_MS    3000

// ── Scroll "ExPressive" en grilla 8×8 ────────────────────────────────
#define SCROLL_STEP_MS      80    // ms por columna
#define SCROLL_IDLE_TICKS   60    // 60×50ms = 3s idle antes de scroll

// ── Modos ────────────────────────────────────────────────────────────
enum class ExMode : uint8_t {
    KAOSS_XY    = 0,
    NOTE_GRID   = 1,
    ARPEGGIATOR = 2
};

// ── Modos de interfaz (2026-10-12 13:22) ────────────────────────────────────────
// (2026-11-14 11:15) Tres modos: HILO (principal, arranque), KAOS (Kaos XY, la pantalla base de
// siempre) y LIGHTS. Ciclo del botón MODO (L1 NeoTrellis y botón táctil): Hilo → Kaos → Lights → Hilo.
// Hilo y Lights son superposiciones sobre la pantalla base Kaos; KAOS = ninguna abierta.
// El Banco es una superposición de Hilo y Kaos (L4 largo / casilla Info), no un modo; no en Lights.
// Brief: aitec_hilo_brief_2026-11-12.md. Antes (2 modos): EXPRESSIF=0, LIGHTS=1.
enum class UiMode : uint8_t { HILO = 0, KAOS = 1, LIGHTS = 2 };
#define COL_UIMODE_HILO      0xFF44AA   // rosa    — LED de L1 en modo Hilo (a ajustar en hardware)
#define COL_UIMODE_EXPRESSIF 0x00AAFF   // azul    — LED de L1 en modo Kaos (nombre histórico)
#define COL_UIMODE_LIGHTS    0xFFDD00   // amarillo — LED de L1 en modo Lights

// ── Pantalla Hilo (2026-11-14 11:15) — coordenadas FÍSICAS landscape 800×480 ──
// Franja superior HOLD | PRESET | Info | MODO y debajo el hilo (800×400). Ver display/UIHilo.cpp.
#define HILO_STRIP_H    70    // alto de la franja superior (la mano entra por abajo)
#define HILO_STRIP_GAP  10    // margen muerto entre franja e hilo, y entre botones
#define HILO_BTN_W      150   // ancho de HOLD / PRESET / MODO
#define HILO_MARKER_D   28    // diámetro del marcador de contacto (Fase 1: validación táctil)

// ── Motor del hilo: pitch bend (Fase 2, 2026-11-14 11:45) — ver hilo/HiloEngine.cpp ────────────
// Valores por defecto del brief (memoria M01 = vibrato). En la Fase 4 saldrán de NVS ("hilo").
// (2026-11-14 12:50) 2 → 5: ~19 mm por semitono del Trautonium original (estimación sobre ~93 mm de pantalla,
// SIN VERIFICAR: medir el ancho real del área táctil). 0,625 cents/px; el bend se satura a ±HILO_BEND_RANGE_ST
// desde el punto de contacto (con ±2 st, a ~320 px de recorrido).
#define HILO_SCALE_ST       5     // semitonos que abarca el ANCHO COMPLETO del hilo (escala_st, 1-24)
#define HILO_BEND_RANGE_ST  2     // bend range del synth en ± semitonos (1-24): DEBE coincidir con el patch.
                                  // Sin RPN 0 automático hasta verificar cada synth contra manual (brief §10)
#define HILO_THREAD_PX      800   // ancho físico del hilo en px: cents/px = escala_st·100 / HILO_THREAD_PX
#define HILO_OUT_PERIOD_MS  10    // periodo del emisor (~100 Hz)
#define HILO_SLEW_MS        80    // retorno lineal al centro al soltar con HOLD OFF
#define HILO_SEG_MIN_MS     10    // el tramo de interpolación entre dos muestras táctiles dura lo que
#define HILO_SEG_MAX_MS     50    // separa las muestras, acotado a este rango

// ── Hilo Fase 3/4 (2026-11-14 12:55) ─────────────────────────────────────────────────────
#define HILO_SLOTS          20    // memorias por synth (NVS "hilo"), mismo reparto que Kaos
#define HILO_CC_NONE        0xFF  // destino de presión sin asignar
#define HILO_TOUCH_PERIOD_MS 5    // la tarea táctil rápida lee la GT911 cada 5 ms (≈200 Hz de sondeo); el
                                  // ritmo real de coordenadas NUEVAS lo marca la propia GT911 ([TOUCH-DIAG])
#define HILO_ANCHOR_MS      300   // el ancla de un toque usa la coordenada del toque-abajo si es de hace <300 ms
#define HILO_LFO_FADE_MS    300   // el vibrato (LFO) entra en rampa de 300 ms tras el retardo
#define HILO_AREA_TOP       (HILO_STRIP_H + HILO_STRIP_GAP)   // y físico donde empieza el hilo (80)
#define HILO_AREA_H         (480 - HILO_AREA_TOP)             // alto del hilo = recorrido de Y (400 px)

// ── Diagnóstico temporal del touch (2026-11-14 11:15) — Fase 0 modo Hilo ──
// 1 = Display.cpp loguea cada segundo (solo con dedo apoyado) las lecturas/s del read_cb de LVGL
// y cuántas traen coordenadas nuevas. Sirve para decidir si hace falta leer la GT911 fuera de LVGL.
// Poner a 0 (o borrar el bloque [TOUCH-DIAG]) una vez medido.
#define TOUCH_DIAG      1

// ── Colores NeoTrellis (RGB 24-bit) ───────────────────────────────────
#define COL_MODE_KAOSS    0xFF1100
#define COL_MODE_GRID     0x00FF44
#define COL_MODE_ARP      0xFF6600
#define COL_SCALE_ROOT    0xFFFFFF
#define COL_SCALE_NOTE    0x004488
#define COL_FUNC_HOLD     0xFFAA00
#define COL_TRELLIS_OFF   0x000000

// ── Colores UI LVGL ───────────────────────────────────────────────────
#define COL_BG            0x000000
#define COL_PAD_BG        0x050A14
#define COL_PAD_GRID      0x0D1A2A
#define COL_ACCENT        0x00AAFF
#define COL_NOTE_ON       0xFF6600
#define COL_BTN_BG        0x0A0F18
#define COL_BTN_ACTIVE    0x1A2840
#define COL_BTN_HOLD      0x332200
#define COL_BTN_MODE      0x0A1A2A   // botón táctil MODO (2026-10-12 13:22, antes COL_BTN_PANIC)
#define COL_BTN_SCALE     0x002200
#define COL_BTN_TAP       0x001433
#define COL_TEXT          0xCCDDEE
#define COL_TEXT_DIM      0x445566

// ── Estado global (definidos en main.cpp) ────────────────────────────
extern volatile ExMode  g_currentMode;
extern volatile uint8_t g_currentScale;
extern volatile uint8_t g_rootNote;
extern volatile uint8_t g_currentOctave;
extern volatile bool    g_holdMode;
extern volatile int16_t g_lastCCX;
extern volatile int16_t g_lastCCY;
extern volatile bool    g_touched;
extern volatile bool    g_bootDone;

// ── Flags cross-core NeoTrellis→LVGL (Core0→Core1) ───────────────────
extern volatile bool   g_trellis_holdToggle;  // toggle g_holdMode
extern volatile bool   g_trellis_modeNext;    // L1 — alterna ExPressif↔Lights (2026-10-12 13:22, antes g_trellis_panic)
extern volatile int8_t g_trellis_setPreset;   // -1=none, 0-19=preset directo (2026-07-14, antes 0-3)
extern volatile bool   g_trellis_nextSynth;   // cicla sintetizador activo
extern volatile int8_t g_trellis_setSynth;    // -1=none, selección directa L8,9,10,12,13,14 (solo modo Kaoss, 2026-07-12)
extern volatile bool   g_trellis_openBank;    // abre/cierra UIBank
extern volatile int8_t g_trellis_bankSlot;    // slot (0-7) pulsado en modo Bank (-1=ninguno) (2026-07-04: antes 0-15)
extern volatile bool   g_trellis_bankPrev;    // columna 0 (L0,4,8,12) — página anterior (2026-07-04)
extern volatile bool   g_trellis_bankNext;    // columna 7 (R3,7,11,15) — página siguiente (2026-07-04)
extern volatile bool   g_trellis_brightDown;  // L2 — brillo pantalla − (2026-07-14, antes SCALE)
extern volatile bool   g_trellis_brightUp;    // L6 — brillo pantalla + (2026-07-14)

// ── Brillo de pantalla ──────────────────────────────────────────────────
extern volatile uint8_t g_displayBrightness;  // 10-100%, paso 10, ajustable con L2/L6 NeoTrellis (2026-07-14)

// ── Reposo (pantalla + NeoTrellis apagados) (2026-10-11 19:22) ──────────
// Entra con L0 o por inactividad; sale con L0 o tocando la pantalla.
// Duerme solo si no hay MIDI Clock entrante (Logic en marcha).
#define SLEEP_TIMEOUT_MS   300000UL          // 5 min sin toque/tecla → reposo
extern volatile bool     g_trellis_sleepToggle;  // L0 — alterna reposo/despierto
extern volatile bool     g_sleeping;             // true = pantalla y NeoTrellis apagados
extern volatile uint32_t g_lastActivityMs;       // millis() de la última tecla/toque
extern volatile bool     g_touchWake;            // touch pidió despertar (Core1 lo consume)

// ── Bank / Canal MIDI ─────────────────────────────────────────────────────
extern volatile uint8_t g_midiChannel;   // canal MIDI activo — fijo en 1 (2026-07-12): Logic enruta por track, no el firmware
// ESPEJOS DE SOLO LECTURA (2026-11-14 11:28): los escribe únicamente ui/UiController.cpp. Fuente de verdad = UiState.
extern volatile bool    g_lightsOpen;    // pantalla LIGHTS visible (2026-10-12 13:22)
extern volatile bool    g_hiloOpen;      // pantalla HILO visible (2026-11-14 11:15)
extern volatile bool    g_bankOpen;      // UIBank visible
extern volatile uint8_t g_bankTab;       // pestaña activa (0=FAV 1=SON 2=PERFORM) (2026-07-04: antes 2=CH)

// ── UIBank — grid unificado 2 cols × 4 filas = 8 ítems/página (2026-07-04) ──
// Reemplaza los grids independientes de FAV (16/pág) y Sonidos (10/pág): las
// 3 tabs (Favoritos/Sonidos/Performances) comparten la misma geometría — menos
// widgets vivos por página (antes hasta 16, hoy 8) para touch más ligero.
// Cada ítem de Sonidos/Performances corresponde a un trío de teclas NeoTrellis
// contiguas (ver NeoTrellis.cpp neotrellisBankShowPage) — botón físico grande.
#define UIBANK_GRID_COLS         2
#define UIBANK_GRID_ROWS         4
#define UIBANK_GRID_PER_PAGE     (UIBANK_GRID_COLS * UIBANK_GRID_ROWS)   // 8

#define UIBANK_FAV_SLOTS         128   // tope favSave (favLoad rechaza slot > 127)
// Tamaño de banco (128, uniforme en JV-2080 y Triton — ver ctxBankSize() en
// UIBank.cpp) y nº de páginas de Sonidos/Performances/Favoritos ya no son
// constantes fijas: se calculan en vivo según el synth activo (2026-07-04,
// integración multi-synth) — Favoritos además pagina sobre la lista ya
// filtrada por g_currentSynth, no sobre el total de slots NVS.

// Geometría física — Sonidos/Performances reservan franja de 58px para el
// selector de banco (igual que antes); Favoritos usa el ancho completo.
// UIBANK_TOPSTRIP_W (2026-07-13): franja del nombre de synth activo, extremo
// LVGL x alto (= screen_y≈0, borde físico superior, misma banda que la X de
// cerrar) — los 3 grids (Sonidos/Performances/Favoritos) recortan su ancho
// para no invadirla (antes llegaban a P4_W sin margen y la franja nueva
// tapaba el borde de la fila superior).
#define UIBANK_TOPSTRIP_W        36
#define UIBANK_TILE_X            60    // LVGL x donde empieza el grid (tras franja de banco)
#define UIBANK_TILE_W            (P4_W - UIBANK_TILE_X - UIBANK_TOPSTRIP_W)   // 384 — Sonidos/Performances
#define UIBANK_ROW_PITCH_BANK    (UIBANK_TILE_W / UIBANK_GRID_ROWS)   // 96
#define UIBANK_ROW_PITCH_FULL    ((P4_W - UIBANK_TOPSTRIP_W) / UIBANK_GRID_ROWS)   // 111 — Favoritos (sin franja de banco)
#define UIBANK_BTN_W_BANK        (UIBANK_ROW_PITCH_BANK - 2)          // 94
#define UIBANK_BTN_W_FULL        (UIBANK_ROW_PITCH_FULL - 2)          // 109
#define UIBANK_COL_PITCH         340
#define UIBANK_BTN_H             338   // LVGL y (botón) — igual en las 3 tabs, ancho físico del combo
#define UIBANK_BTN_RADIUS        3
// Máximo de bancos en la franja de Sonidos/Performances (2026-07-12) — MOTIF-RACK
// tiene 8 (Preset1-5, GM, User1, User2), el máximo actual entre todos los synths.
#define UIBANK_MAX_BANKS         8
// Retardo entre CC0/CC32/PC para synths con SynthSoundDesc.slowSend=true
// (MOTIF-RACK, cadena MIDI THRU larga en el UMC1820 — diagnóstico 2026-07-12).
#define UIBANK_SLOW_SEND_MS      5

// MOTIF-RACK — selección de banco/voz por SysEx Parameter Change (2026-11-14 10:08)
// Logic descarta CC0/CC32 (Bank Select) y solo reenvía el PC, así que el Motif
// recibe banco+voz por SysEx Multi Part: F0 43 1n 6F 37 pp {00=MSB,01=LSB,02=PC} dd F7
// (MOTIFRACKE2.pdf p.59 Table 8-2, sin checksum). SOLO funciona con el Motif en
// modo MULTI — en modo Voice no existe SysEx de selección de voz (E2 p.46).
#define MOTIF_SYSEX_DEV_N        0x00   // nibble n de "1n": Device No. del panel − 1 (SIN VERIFICAR, probar en hardware)
#define MOTIF_PART_IDX           0x0D   // parte 14 (0x00-0x0F = Part 1-16) = canal 14 del Motif

// Etiqueta de la pestaña de sonidos por synth (2026-11-14 10:08) — MISMO ORDEN
// que ExSynth: JV2080, TRITON, TG55, D110, WAVE, MOTIF
#define UIBANK_SON_TAB_LABELS    "SON", "SON", "SON", "SON", "SON", "VOICES"

#define COL_FAV_STAR             0xFF8800   // círculo naranja = favorito
#define UIBANK_FAV_DOT           20         // diámetro círculo favorito (2026-07-04: antes 12, muy pequeño)
#define UIBANK_FAV_DOT_MARGIN    38         // distancia borde del botón → CENTRO del círculo (2026-07-05: antes 26, borde del círculo quedaba a solo 16px del borde del botón)
#define UIBANK_FAV_RESERVE       (UIBANK_FAV_DOT_MARGIN + UIBANK_FAV_DOT / 2 + 4)   // espacio reservado al texto (~40)
#define UIBANK_LBL_W             (UIBANK_BTN_H - 4)                 // 334 — ancho combo "BANCO:NNN Nombre"
#define UIBANK_LBL_W2            (UIBANK_LBL_W - UIBANK_FAV_RESERVE) // ancho texto con margen (Sonidos/Performances)
#define UIBANK_LBL_OFS           (UIBANK_FAV_RESERVE / 2)            // desplaza el texto para dejar sitio al círculo
#define UIBANK_FAV_DOT_OFS       -((UIBANK_BTN_H / 2) - UIBANK_FAV_DOT_MARGIN)      // eje local-y (izquierda física)

// ── Sintetizador activo ───────────────────────────────────────────────
enum class ExSynth : uint8_t { JV2080=0, TRITON=1, TG55=2, D110=3, WAVE=4, MOTIF=5 };
// Modo de sonido activo en el JV-2080 (2026-07-02) — mismo valor que el byte
// de datos del SysEx DT1 "Sound Mode" (JV-2080_OM.pdf p.187-188, verificado).
enum class JVSoundMode : uint8_t { PERFORMANCE = 0, PATCH = 1 };
// Device ID del JV-2080 para todo SysEx Roland (byte 3: F0 41 [dev] 6A...)
// (2026-07-02 18:31). Configurable en el propio synth: panel SYSTEM →
// [F3](MIDI) → Device ID, rango 10H-1FH. Si no coincide con el panel, el
// JV-2080 ignora el SysEx en silencio (sin NAK) — CC/PC no llevan Device ID
// y siguen funcionando igual, por eso el síntoma es "cambia en la interfaz
// pero no en el synth". Valor de fábrica = 0x10.
#define JV2080_DEVICE_ID   0x10

// ── Triton (Korg) — SysEx MODE CHANGE (2026-07-04) ─────────────────────
// F0 42 3g 50 4E 00 mm F7 (TRITON_Rack_MIDIimp.TXT Func 4E, nota *11,
// verificado). g=canal, mm: 0=COMBI PLAY, 2=PROG PLAY — únicos modos que
// nos interesan (resto: 1=COMBI EDIT, 3=PROG EDIT, 4=MULTI, 5=DEMO/SNG,
// 6=SAMPLING, 7=GLOBAL, 8=DISK, no aplican al browser de patches).
#define KORG_ID            0x42
#define TRITON_MODEL_ID    0x50
#define TRITON_MODE_COMBI  0x00
#define TRITON_MODE_PROG   0x02

#define NUM_SYNTHS       6

// ── Iluminación WLED por WiFi (Fase 1, 2026-10-12 13:32) ───────────────────────────
// Ver docs/EXPRESSIF_WLED.md. WiFi del P4 vía ESP32-C6 (esp-hosted, SDIO con
// los pines por defecto del core: CLK18 CMD19 D0-D3 14-17 RST54).
// Las credenciales NO van aquí: src/secrets.h (ignorado por git).
#define WLED_ENABLE            1                  // 0 = desactiva todo el módulo (WiFi incluido)
#define WLED_IP_MAIN           "192.168.1.191"    // principal
#define WLED_IP_WS             "192.168.1.195"    // workstation (ESP32-S2: peticiones pequeñas)
#define WLED_WIFI_ON_DEMAND    1                  // 1 = WiFi SOLO para operar las luces (2026-10-12 16:13); 0 = siempre conectada
#define WLED_WIFI_IDLE_MS      60000              // con ON_DEMAND: desconecta tras este tiempo sin pedir nada
#define WLED_SLEEP_LIGHTS      1                  // (2026-10-12 16:52) el reposo del ExPressif apaga las luces; al despertar las repone
#define WLED_SLEEP_LIGHTS_AUTO 0                  // 1 = también en el reposo AUTOMÁTICO por inactividad. 0 (def.): solo con el botón
                                                  //     (el Led Ordenador ilumina el escritorio: no apagarlo mientras se trabaja con ratón)
#define WLED_SLEEP_FADE_DS     20                 // fundido de apagado, décimas de s (20 = 2 s)
#define WLED_WAKE_FADE_DS      8                  // fundido al reponer (0,8 s)
#define WLED_START_DELAY_MS    5000               // deja arrancar UI/USB-MIDI antes de iniciar WiFi
#define WLED_WIFI_TIMEOUT_MS   20000              // espera máx. a asociar
#define WLED_HTTP_TIMEOUT_MS   2000               // por petición
#define WLED_CMD_MIN_MS        120                // separación mín. entre órdenes al mismo WLED (2026-10-12 15:26); el último valor gana
#define WLED_POLL_MS           30000              // Fase 1: lectura periódica de diagnóstico
#define WLED_TASK_STACK        8192
#define WIFI_SSID_MAX          32                 // longitud máx. SSID (802.11)
#define WLED_SCAN_TIMEOUT_MS   15000              // máx. espera del barrido (2026-10-12 14:25); la librería esperaría 60 s
#define WLED_PRESET_MAX        16                 // presets máx. por dispositivo en la lista (2026-10-12 16:04)
#define WLED_PRESETS_TIMEOUT_MS 6000              // lectura de presets.json (el del 191 pesa ~37 KB)
#define WLED_SCAN_MAX          12                 // redes máx. en la lista del barrido (2026-10-12 13:58)
#define WIFI_PASS_MAX          63                 // longitud máx. clave WPA2 (2026-10-12 13:50: credenciales por pantalla → NVS)

// ── Identidad USB del ExPressif (2026-11-14 12:40) ──────────────────────────────────────────
// Distinta de la del Mackie master para que macOS/Logic no los confundan (ver main.cpp, USB.PID).
// PID de uso local/prototipo (no registrado en espressif/usb-pids) bajo el VID de Espressif 0x303A.
// Serie "__MAC__" = el core lo sustituye por la MAC del chip: único por placa y estable entre reflasheos.
#define EXPRESSIF_USB_PID     0x4A01
#define EXPRESSIF_USB_SERIAL  "__MAC__"

// ── OTA por WiFi (2026-11-14 10:41) — copia del OTA del S2 (docs/WIFI-OTA.md) ──
// Disparo: botón "WIFI OTA" en LIGHTS → NVS wifi/otaMode=1 → reinicio en modo OTA-only
// (solo display + WiFi + ElegantOTA, sin USB/MIDI/NeoTrellis/tareas).
#define BRIGHTNESS_OTA          60       // % de brillo de pantalla en modo OTA (escala displaySetBrightness, 0-100)
#define OTA_WIFI_TIMEOUT_MS     10000    // espera máx. de asociación WiFi (el S2 usa 10 s)
#define OTA_PROGRESS_MS         1000     // refresco máx. del porcentaje de subida (1/s, como el S2)
#define OTA_LV_TICK_MS          10       // paso del reloj LVGL en el bucle OTA (igual que taskCore1)
#define COL_OTA                 0xFF0000 // rojo OTA (el S2 usa rojo para todo lo de OTA)
// Indicador WiFi de la pantalla LIGHTS (2026-11-14 11:36): el símbolo WiFi lo es TODO — verde = conectado,
// rojo = no (sin credenciales, conectando o fallo). Ya no hay texto de estado.
#define COL_WIFI_OK             0x00CC66
#define COL_WIFI_KO             0xFF3030
#define COL_SYNTH_JV     0x0044FF
#define COL_SYNTH_TRI    0x8800FF
#define COL_SYNTH_TG     0x00CC00
#define COL_SYNTH_D110   0x00BBAA
#define COL_SYNTH_WAVE   0xFF6600
#define COL_SYNTH_MOTIF  0xFFDD00
extern volatile ExSynth g_currentSynth;
