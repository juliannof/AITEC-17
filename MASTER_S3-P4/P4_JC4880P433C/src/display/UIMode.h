// display/UIMode.h — Modos de interfaz Hilo / Kaos / Lights (2026-10-12 13:22 → 2026-11-14 11:15)
// Botón de función: L1 del NeoTrellis y botón "MODO" de la pantalla.
// Tres modos, ciclo Hilo → Kaos → Lights → Hilo; arranque en Hilo. Hilo y Lights son
// superposiciones sobre la pantalla base Kaos. El Banco es una superposición de Hilo y
// Kaos, no un modo (no se abre en Lights).
#pragma once
#include "../config.h"

UiMode uiModeCurrent();      // LIGHTS si Lights está abierta; HILO si Hilo está abierta; si no, KAOS
void   uiModeNext();         // Hilo → Kaos → Lights → Hilo (L1, botón táctil, toque en Lights)
void   uiModeBankToggle();   // L4 largo / casilla Info / tecla de synth activo: abre/cierra Banco (Hilo y Kaos)
