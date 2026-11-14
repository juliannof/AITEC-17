// display/UIHilo.h — Pantalla del modo HILO (AITEC 2026-11-14 11:15)
// Brief: aitec_hilo_brief_2026-11-12.md. FASE 1: solo estructura — franja superior
// (HOLD | PRESET | Info | MODO) + área del hilo con marcador de contacto. SIN MIDI.
// Es una superposición a pantalla completa sobre la pantalla base Kaos (como UILights);
// se crea DESPUÉS de uiKaossCreate() y ANTES de uiBankCreate() para que el Banco quede encima.
#pragma once
#include "lvgl.h"

void uiHiloCreate(lv_obj_t* parent);   // oculta por defecto
void uiHiloShow();                     // VISTA: solo la llama ui/UiController (que publica g_hiloOpen)
void uiHiloHide();                     // VISTA: solo la llama ui/UiController
bool uiHiloIsOpen();
void uiHiloUpdateInfo();               // refresca la casilla Info (synth activo) — hook de uiKaossUpdateSynth()
void uiHiloUpdateHold();               // refresca el botón HOLD — hook de uiKaossUpdateHold()
