// ui/UiController.h — Controlador central del estado de interfaz (AITEC 2026-11-14 11:28)
//
// ÚNICA fuente de verdad de "dónde estoy": modo (Hilo/Kaos/Lights), overlay (Banco) y energía
// (activo/reposo). Solo este módulo escribe el estado. Las pantallas (UIHilo, UILights, UIBank…)
// son vistas pasivas: se muestran/ocultan cuando el controlador lo ordena, y NADIE más debe llamar a
// uiBankShow/Hide, uiLightsShow/Hide o uiHiloShow/Hide.
//
// FASE A (esta): estado + eventos de modo, Banco y reposo. Los flags g_hiloOpen / g_lightsOpen /
// g_bankOpen / g_sleeping siguen existiendo pero son ESPEJOS DE SOLO LECTURA: los escribe únicamente
// este módulo (así NeoTrellis, Display y el resto siguen funcionando sin cambios).
// Fases siguientes: B = teclas del NeoTrellis como eventos + tabla de política; C = LEDs desde el
// snapshot; D = sustituir los hooks de synth/HOLD por notificación de cambio de estado.
//
// Hilos: uiCtlRequest() SOLO desde Core1 (tarea LVGL, toca objetos LVGL). uiCtlState() es un
// snapshot atómico (32 bit) legible desde cualquier core.
//
// Nota de directiva: CLAUDE.md pide el estado en config.h; aquí el estado queda ENCAPSULADO en el
// módulo (excepción aceptada por el usuario, 2026-11-14) y fuera solo se publica el snapshot.
#pragma once
#include <stdint.h>
#include "../config.h"   // UiMode

enum class UiOverlay : uint8_t { NONE = 0, BANK = 1 };
enum class UiPower   : uint8_t { ACTIVE = 0, SLEEP = 1 };

struct UiState {
    UiMode    mode;
    UiOverlay overlay;
    UiPower   power;
};

enum class UiEvent : uint8_t {
    MODE_NEXT,      // Hilo → Kaos → Lights → Hilo (cierra el Banco si estaba abierto)
    BANK_TOGGLE,    // abre/cierra el Banco (Hilo y Kaos; no en Lights)
    BANK_CLOSE,     // cierra el Banco (botón X del propio Banco)
    SLEEP_TOGGLE    // reposo ↔ activo (L0, toque que despierta, inactividad)
};

void    uiCtlInit();                 // tras crear las pantallas: estado inicial = HILO (modo por defecto)
void    uiCtlRequest(UiEvent e);     // ÚNICA vía para cambiar el estado — solo Core1
UiState uiCtlState();                // snapshot atómico, cualquier core
