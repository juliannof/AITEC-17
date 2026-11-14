// display/UIMode.cpp — Modos de interfaz Hilo / Kaos / Lights (2026-10-12 13:22 → 2026-11-14 11:15)
// Solo Core1 (LVGL). El modo se deriva del estado real de las pantallas Lights e Hilo,
// sin variable propia que pueda quedar desincronizada.
// (2026-11-14 11:28) FASE A del UiController: este fichero ya NO decide nada, solo reenvía al
// controlador central (ui/UiController.*) para no tocar a los llamadores existentes. La lógica de
// transición (Hilo → Kaos → Lights → Hilo, Banco en Hilo y Kaos pero no en Lights) vive allí.
#include "UIMode.h"
#include "../ui/UiController.h"

UiMode uiModeCurrent()   { return uiCtlState().mode; }
void   uiModeNext()      { uiCtlRequest(UiEvent::MODE_NEXT); }
void   uiModeBankToggle() { uiCtlRequest(UiEvent::BANK_TOGGLE); }
