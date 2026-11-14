// main.cpp — ExPressif v1.0  (AITEC 2026-06-29)
#include <Arduino.h>
#include <USB.h>
#include <USBMIDI.h>
#include <LittleFS.h>
#include "config.h"
#include "midi/MIDIOut.h"
#include "midi/MIDIClock.h"
#include "display/Display.h"
#include "display/UIBoot.h"
#include "display/UIKaoss.h"
#include "display/UIHilo.h"
#include "ui/UiController.h"
#include "hilo/HiloEngine.h"
#include "hilo/HiloMemory.h"
#include "nvs/HiloStore.h"
#include "display/UIHiloEdit.h"
#include "kaoss/KaossPad.h"
#include "neotrellis/NeoTrellis.h"
#include "display/UIBank.h"
#include "display/UIKaosEdit.h"
#include "display/UIBrightnessPopup.h"
#include "display/UIPresetPopup.h"
#include "display/UILights.h"
#include "display/UIWifiCfg.h"
#include "display/UIPresets.h"
#include "display/UIMode.h"
#include "lights/WledClient.h"
#include "nvs/FavStore.h"
#include "nvs/KaosStore.h"
#include "nvs/WifiStore.h"
#include "ota/OtaManager.h"
#include "fw_info.h"

USBMIDI MIDI;

// ── Estado global ────────────────────────────────────────────────────
volatile ExMode  g_currentMode   = ExMode::KAOSS_XY;
volatile uint8_t g_currentScale  = SCALE_MAJOR;
volatile uint8_t g_rootNote      = 0;
volatile uint8_t g_currentOctave = OCTAVE_DEFAULT;
volatile bool    g_holdMode      = false;
volatile int16_t g_lastCCX       = -1;
volatile int16_t g_lastCCY       = -1;
volatile bool    g_touched       = false;
volatile bool    g_bootDone      = false;

// ── Flags NeoTrellis → LVGL (Core 0 → Core 1) ────────────────────────
volatile bool    g_trellis_holdToggle = false;
volatile bool    g_trellis_modeNext   = false;   // L1 (2026-10-12 13:22, antes g_trellis_panic)
volatile int8_t  g_trellis_setPreset  = -1;   // -1=none, 0-19=preset directo (2026-07-14)
volatile bool    g_trellis_nextSynth  = false;
volatile int8_t  g_trellis_setSynth   = -1;
volatile bool    g_trellis_openBank   = false;
volatile int8_t  g_trellis_bankSlot   = -1;
volatile bool    g_trellis_bankPrev   = false;   // columna 0 (2026-07-04)
volatile bool    g_trellis_bankNext   = false;   // columna 7 (2026-07-04)
volatile bool    g_trellis_brightDown = false;   // L2 (2026-07-14)
volatile bool    g_trellis_brightUp   = false;   // L6 (2026-07-14)

volatile uint8_t g_displayBrightness  = 80;      // 10-100%, ajustable con L2/L6 (2026-07-14)

// ── Reposo (2026-10-11 19:22) ─────────────────────────────────────────
volatile bool     g_trellis_sleepToggle = false;  // L0
volatile bool     g_sleeping            = false;   // ESPEJO de solo lectura: lo escribe SOLO ui/UiController.cpp (2026-11-14 11:28)
volatile uint32_t g_lastActivityMs      = 0;
volatile bool     g_touchWake           = false;

// ── Sintetizador activo ───────────────────────────────────────────────
volatile ExSynth g_currentSynth = ExSynth::JV2080;

// ── Canal MIDI y estado Bank ──────────────────────────────────────────
// Canal fijo = 1 para todos los synths (2026-07-12) — Logic enruta por
// track, no el firmware. Ver UIBank.cpp:activate_sound_mode().
volatile uint8_t g_midiChannel = 1;
// ESPEJOS de solo lectura de g_bankOpen / g_lightsOpen / g_hiloOpen: los escribe SOLO ui/UiController.cpp
// (2026-11-14 11:28). Nadie más: para cambiar de pantalla se pide un evento con uiCtlRequest().
volatile bool    g_bankOpen    = false;
volatile bool    g_lightsOpen   = false;   // pantalla LIGHTS (2026-10-12 13:22)
volatile bool    g_hiloOpen     = false;   // pantalla HILO (2026-11-14 11:15)
volatile uint8_t g_bankTab     = 0;

TaskHandle_t taskCore0Handle = NULL;
TaskHandle_t taskCore1Handle = NULL;

// ── Core 0 — periféricos ──────────────────────────────────────────────
void taskCore0(void* pv) {
    for (;;) {
        midiClockPoll();   // metrónomo visual L0 (2026-07-14) — único lector de MIDI entrante
        neotrellisUpdate();
        // 5 ms en reposo para el latido fluido de L0 (2026-10-11 19:39); la
        // lectura de teclas sigue a 20 ms dentro de neotrellisUpdate().
        vTaskDelay(pdMS_TO_TICKS(g_sleeping ? 5 : 20));
    }
}

// ── Core 1 — UI LVGL ─────────────────────────────────────────────────
void taskCore1(void* pv) {
    static bool uiReady = false;
    static uint32_t s_lastBankFlush = 0;   // último PC por banco (2026-07-13) — flush periódico, no por tap

    for (;;) {
        // Flush NVS de "último PC por banco" cada 60s SOLO si hay cambios
        // (bankLastSelFlushIfDirty() comprueba el dirty flag internamente) —
        // evita escribir flash en el camino del touch (ver FavStore.h).
        // También se hace al cerrar Bank (uiBankHide()); esto es el respaldo
        // por si la sesión de Bank se queda abierta mucho tiempo.
        uint32_t now = millis();
        if (now - s_lastBankFlush >= 60000) {
            s_lastBankFlush = now;
            bankLastSelFlushIfDirty();
        }

        // ── Reposo (2026-10-11 19:22) ────────────────────────────────────
        // Dormir: L0 o inactividad. Despertar: L0 o touch. Los LEDs del
        // NeoTrellis los repinta Core0 al ver el cambio de g_sleeping.
        if (g_touchWake) {
            g_touchWake = false;
            g_trellis_sleepToggle = true;      // touch = misma ruta que L0
        }
        if (g_bootDone && uiReady) {
            if (!g_sleeping && midiClockIsRunning()) g_lastActivityMs = now;  // Logic en marcha → no duerme solo
            bool autoSleep = !g_sleeping && (now - g_lastActivityMs >= SLEEP_TIMEOUT_MS);
            if (g_trellis_sleepToggle || autoSleep) {
                bool byAuto = autoSleep && !g_trellis_sleepToggle;   // reposo por inactividad, no por botón
                g_trellis_sleepToggle = false;
                uiCtlRequest(UiEvent::SLEEP_TOGGLE);   // el controlador cambia el estado y publica g_sleeping (2026-11-14 11:28)
#if WLED_SLEEP_LIGHTS
                // (2026-10-12 16:52) El reposo apaga las luces y al despertar las repone. Por defecto el reposo
                // AUTOMÁTICO no las toca (WLED_SLEEP_LIGHTS_AUTO=0). Despertar siempre repone.
                if (!g_sleeping || !byAuto || WLED_SLEEP_LIGHTS_AUTO) wledLightsSleep(g_sleeping);
#endif
                g_lastActivityMs = now;
                displaySetBrightness(g_sleeping ? 0 : g_displayBrightness);
                log_i("[SLEEP] %s", g_sleeping ? "reposo" : "despierto");
            }
        } else {
            g_trellis_sleepToggle = false;
        }

        // ── Flags NeoTrellis (pueden llegar en cualquier momento) ────────
        // ── Botón de función (L1): ExPressif ↔ Lights (2026-10-12 13:22) ──
        if (g_trellis_modeNext) {
            g_trellis_modeNext = false;
            if (uiReady) uiModeNext();
        }
        // ── Flag Bank (abre/cierra sin importar uiReady) ─────────────────
        if (g_trellis_openBank) {
            g_trellis_openBank = false;
            if (uiReady) uiModeBankToggle();   // abre/cierra Banco, solo en modo ExPressif (2026-10-12 13:22)
        }
        // ── Slot NeoTrellis en modo Bank ─────────────────────────────────
        if (g_trellis_bankSlot >= 0 && uiReady) {
            uint8_t k = (uint8_t)g_trellis_bankSlot;
            g_trellis_bankSlot = -1;
            uiBankNeoKey(k);
        }
        // ── Página anterior/siguiente en modo Bank (2026-07-04) ──────────
        if (g_trellis_bankPrev && uiReady) { g_trellis_bankPrev = false; uiBankNeoPage(-1); }
        if (g_trellis_bankNext && uiReady) { g_trellis_bankNext = false; uiBankNeoPage(+1); }

        if (uiReady) {
            if (g_trellis_holdToggle) {
                g_trellis_holdToggle = false;
                g_holdMode = !g_holdMode;
                uiKaossUpdateHold();
            }
            if (g_trellis_setPreset >= 0) {
                uint8_t target = (uint8_t)g_trellis_setPreset;
                g_trellis_setPreset = -1;
                if ((bool)g_hiloOpen) {
                    // En modo HILO las 20 teclas de preset seleccionan memorias HILO (2026-11-14 12:55)
                    hiloMemSetPreset(target);
                    uiHiloUpdateInfo();
                    uiPresetPopupShow((uint8_t)(target + 1), hiloMemLine1(), hiloMemLine2());
                } else {
                    kaoss.setPreset(target);
                    uiKaossUpdatePreset();
                    // Popup de preset (2026-10-11 19:32): índice 0-19 → se muestra 1-20
                    uiPresetPopupShow((uint8_t)(target + 1), kaoss.nameX(), kaoss.nameY());
                }
            }
            if (g_trellis_nextSynth) {
                g_trellis_nextSynth = false;
                g_currentSynth = (ExSynth)(((uint8_t)g_currentSynth + 1) % NUM_SYNTHS);
                uiKaossUpdateSynth();
                uiBankSynthChanged();   // sincroniza banco (2026-07-04); refresca Sonidos/Performances/Favoritos si Bank está abierto (2026-07-12)
            }
            if (g_trellis_setSynth >= 0) {
                g_currentSynth = (ExSynth)(uint8_t)g_trellis_setSynth;
                g_trellis_setSynth = -1;
                uiKaossUpdateSynth();
                uiBankSynthChanged();   // selección directa L8,9,10,12,13,14 (2026-07-12)
            }
            if (g_trellis_brightDown) {   // L2 (2026-07-14)
                g_trellis_brightDown = false;
                g_displayBrightness = (g_displayBrightness > 20) ? (uint8_t)(g_displayBrightness - 10) : 10;
                displaySetBrightness(g_displayBrightness);
                uiBrightnessPopupShow(g_displayBrightness);
            }
            if (g_trellis_brightUp) {     // L6 (2026-07-14)
                g_trellis_brightUp = false;
                g_displayBrightness = (g_displayBrightness < 100) ? (uint8_t)(g_displayBrightness + 10) : 100;
                displaySetBrightness(g_displayBrightness);
                uiBrightnessPopupShow(g_displayBrightness);
            }
        }

        if (!g_bootDone) {
            uiBootTick();
        } else if (!uiReady) {
            uiBootDestroy();
            uiKaossCreate(displayGetRoot());
            uiHiloCreate(displayGetRoot());          // superposición sobre Kaos, por DEBAJO del Banco (2026-11-14 11:15)
            uiBankCreate(displayGetRoot());          // oculto por defecto
            uiKaosEditCreate(displayGetRoot());      // oculto por defecto (2026-07-14)
            uiHiloEditCreate(displayGetRoot());      // editor de la memoria Hilo, oculto (2026-11-14 12:55)
            uiLightsCreate(displayGetRoot());        // oculto por defecto, antes de los popups (2026-10-12 13:22)
            uiPresetsCreate(displayGetRoot());       // lista de presets WLED, oculta (2026-10-12 16:05)
            uiWifiCfgCreate(displayGetRoot());       // SSID/clave por pantalla, oculta, encima de Lights (2026-10-12 13:50)
            uiBrightnessPopupCreate(displayGetRoot()); // topmost, oculto por defecto (2026-07-14)
            uiPresetPopupCreate(displayGetRoot());     // topmost, oculto por defecto (2026-10-11 19:32)
            uiKaossStartScroll();
            uiCtlInit();                             // controlador central: HILO = modo por defecto al arrancar (2026-11-14 11:28)
            uiReady = true;
        }

        lv_tick_inc(10);
        lv_task_handler();
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

// ── Setup ─────────────────────────────────────────────────────────────
void setup() {
    log_i("=== BOOT ExPressif (AITEC) ===");
    log_i("[BOOT] FW_VERSION=%s FW_BUILD_ID=%s", FW_VERSION, FW_BUILD_ID);

    // ── Arranque OTA-only (2026-11-14 10:41) — equivalente al bloque de setup() del S2 ──
    // PRIMERO de todo: antes de favInit/kaosInit/NeoTrellis/USB/MIDI/tareas/wledInit.
    // El flag se borra en el acto (wifiStoreTakeOtaMode lee y borra): si algo falla después,
    // el siguiente arranque ya es normal y nunca queda en bucle OTA.
    if (wifiStoreTakeOtaMode()) {
        log_i("[BOOT] Flag otaMode limpiado");
        log_i("[BOOT] Modo OTA-only: solo display + WiFi/ElegantOTA");
        initDisplay();
        displaySetBrightness(BRIGHTNESS_OTA);
        otaManager.begin();
        otaManager.enableForUpload(true);   // no vuelve si todo va bien (bucle bloqueante)
        // Solo llega aquí si falló (sin credenciales / WiFi no conecta)
        log_e("[OTA-ONLY] WiFi falló, reiniciando...");
        delay(100);
        ESP.restart();
    }

    if (!LittleFS.begin(false)) log_e("LittleFS FALLO");
    else                        log_i("LittleFS OK");

    if (!favInit()) log_e("FavStore FALLO");
    else            log_i("FavStore OK (%d favoritos)", favCount());

    if (!kaosInit()) log_e("KaosStore FALLO");
    else              log_i("KaosStore OK");
    kaoss.reload();   // carga el slot 0 del synth por defecto (2026-07-14) — si no,
                       // el botón PRESET arranca vacío hasta el primer toque NeoTrellis

    if (!hiloInit()) log_e("HiloStore FALLO");   // memorias del modo Hilo (NVS "hilo", siembra M01 Trautonium y M02 CS-80) (2026-11-14 12:55)
    else             log_i("HiloStore OK");

    initDisplay();
    displaySetBrightness(g_displayBrightness);
    log_i("Display OK — 800x480 landscape");
    displayStartTouchTask();   // lectura táctil rápida de la GT911 en tarea propia — Hilo Fase 3 (2026-11-14 12:55)

    neotrellisInit();

    uiBootCreate(displayGetRoot());

    // Identidad USB PROPIA del ExPressif (2026-11-14 12:40). El core, para el ESP32-P4, usa por defecto
    // VID 0x303A / PID 0x0002 / serie "0" (el serie por MAC solo está para el S3): el Mackie master
    // (P4_JC1060P470C) y este equipo se presentaban al Mac con la MISMA identidad, así que macOS/Logic
    // reutilizaban la ficha del Mackie (nombre "iMakie-P4-Master" y su asignación como superficie Mackie,
    // lo que hacía que Logic consumiera CC0/CC32/SysEx). PID propio + serie por MAC de este chip.
    USB.PID(EXPRESSIF_USB_PID);
    USB.serialNumber(EXPRESSIF_USB_SERIAL);
    USB.productName("ExPressif V1");
    USB.manufacturerName("AITEC");
    USB.begin();
    MIDI.begin();
    midiOutInit();      // mutex del USB-MIDI: el modo Hilo añade un segundo escritor (2026-11-14 11:45)
    hiloEngineInit();   // tarea del pitch bend del modo Hilo (~100 Hz, Core0)
    hiloMemInit();      // memoria Hilo activa: carga su slot y el bend range del synth y los pasa al motor (2026-11-14 12:55)
    log_i("USB MIDI OK");

    xTaskCreatePinnedToCore(taskCore0, "Periph", 8192,  NULL, 2, &taskCore0Handle, 0);
    xTaskCreatePinnedToCore(taskCore1, "UI",    16384,  NULL, 1, &taskCore1Handle, 1);

    wledInit();   // WiFi + WLED en tarea propia (Core0, prioridad baja) — Fase 1 (2026-10-12 13:32)

    log_i("=== ExPressif ACTIVO ===");
}

void loop() { vTaskDelay(portMAX_DELAY); }
