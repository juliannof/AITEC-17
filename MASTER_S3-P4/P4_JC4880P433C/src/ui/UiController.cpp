// ui/UiController.cpp — Controlador central del estado de interfaz (AITEC 2026-11-14 11:28)
// Ver UiController.h. Fase A: sin cambio de comportamiento respecto al reparto anterior
// (UIMode.cpp + flags escritos por cada pantalla); solo centraliza quién decide.
#include "UiController.h"
#include "../display/UIBank.h"
#include "../display/UILights.h"
#include "../display/UIHilo.h"
#include <Arduino.h>

// Espejos de solo lectura (definidos en main.cpp). Los escribe ÚNICAMENTE este módulo.
extern volatile bool g_hiloOpen;
extern volatile bool g_lightsOpen;
extern volatile bool g_bankOpen;
extern volatile bool g_sleeping;

// Estado empaquetado en 32 bit para lectura atómica desde Core0: bits 0-7 modo, 8-15 overlay,
// 16-23 energía. Escribe solo Core1. Antes de uiCtlInit(): KAOS/NONE/ACTIVE = "nada abierto", que
// es lo que había por defecto antes de existir este módulo.
static inline uint32_t pack(UiState s) {
    return (uint32_t)s.mode | ((uint32_t)s.overlay << 8) | ((uint32_t)s.power << 16);
}
static inline UiState unpack(uint32_t v) {
    return UiState{ (UiMode)(v & 0xFF), (UiOverlay)((v >> 8) & 0xFF), (UiPower)((v >> 16) & 0xFF) };
}
static volatile uint32_t s_packed = pack(UiState{ UiMode::KAOS, UiOverlay::NONE, UiPower::ACTIVE });

static const char* modeName(UiMode m) {
    switch (m) { case UiMode::HILO: return "HILO"; case UiMode::KAOS: return "KAOS"; default: return "LIGHTS"; }
}
static const char* eventName(UiEvent e) {
    switch (e) {
        case UiEvent::MODE_NEXT:   return "MODE_NEXT";
        case UiEvent::BANK_TOGGLE: return "BANK_TOGGLE";
        case UiEvent::BANK_CLOSE:  return "BANK_CLOSE";
        default:                   return "SLEEP_TOGGLE";
    }
}

// Publica el estado nuevo Y los espejos. Se llama ANTES de mostrar/ocultar las vistas, igual que
// antes cada pantalla ponía su flag al principio de su show() — y para el Banco, antes de
// neotrellisRestoreKaoss() en hide().
static void publish(UiState s) {
    s_packed     = pack(s);
    g_hiloOpen   = (s.mode == UiMode::HILO);
    g_lightsOpen = (s.mode == UiMode::LIGHTS);
    g_bankOpen   = (s.overlay == UiOverlay::BANK);
    g_sleeping   = (s.power == UiPower::SLEEP);
}

UiState uiCtlState() { return unpack(s_packed); }

void uiCtlInit() {
    UiState n{ UiMode::HILO, UiOverlay::NONE, UiPower::ACTIVE };
    publish(n);
    uiHiloShow();
    log_i("[UI] init: modo=%s", modeName(n.mode));
}

void uiCtlRequest(UiEvent e) {
    UiState s = unpack(s_packed);
    // (2026-11-14 12:10) El Banco vuelve a ser como ANTES de esta sesión: se cierra por su cuenta (botón X →
    // uiBankHide() directo, y escribe g_bankOpen él mismo). Se reconcilia con el estado REAL de la vista para
    // que el overlay del controlador no se quede en BANCO tras cerrarlo desde su propia pantalla.
    if (s.overlay == UiOverlay::BANK && !uiBankIsOpen()) {
        s.overlay = UiOverlay::NONE;
        publish(s);
    }
    UiState n = s;

    switch (e) {
        case UiEvent::MODE_NEXT: {
            bool closeBank = (s.overlay == UiOverlay::BANK);   // el Banco pertenece a Hilo/Kaos
            n.overlay = UiOverlay::NONE;
            switch (s.mode) {
                case UiMode::HILO:   n.mode = UiMode::KAOS;   break;
                case UiMode::KAOS:   n.mode = UiMode::LIGHTS; break;
                case UiMode::LIGHTS: n.mode = UiMode::HILO;   break;
            }
            publish(n);
            if (closeBank) uiBankHide();
            switch (s.mode) {                                  // vistas, mismo orden que el UIMode.cpp anterior
                case UiMode::HILO:   uiHiloHide();                    break;   // → KAOS: pantalla base, basta con ocultar Hilo
                case UiMode::KAOS:   uiLightsShow();                  break;   // → LIGHTS
                case UiMode::LIGHTS: uiLightsHide(); uiHiloShow();    break;   // → HILO
            }
            break;
        }
        case UiEvent::BANK_TOGGLE:
            if (s.mode == UiMode::LIGHTS) return;              // en Lights no hay Banco
            if (s.overlay == UiOverlay::BANK) {
                n.overlay = UiOverlay::NONE;
                publish(n);
                uiBankHide();
            } else {
                n.overlay = UiOverlay::BANK;
                publish(n);
                uiBankShow();
            }
            break;
        case UiEvent::BANK_CLOSE:
            if (s.overlay != UiOverlay::BANK) return;
            n.overlay = UiOverlay::NONE;
            publish(n);
            uiBankHide();
            break;
        case UiEvent::SLEEP_TOGGLE:
            // Los efectos del reposo (brillo, WLED, log) siguen en main.cpp en la Fase A; aquí solo el estado.
            n.power = (s.power == UiPower::SLEEP) ? UiPower::ACTIVE : UiPower::SLEEP;
            publish(n);
            break;
    }
    log_i("[UI] %s: modo=%s overlay=%s power=%s", eventName(e), modeName(n.mode),
          n.overlay == UiOverlay::BANK ? "BANCO" : "-", n.power == UiPower::SLEEP ? "REPOSO" : "ACTIVO");
}
