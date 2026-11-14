// display/UILights.h — Pantalla LIGHTS (2026-10-12 15:27)
// Fase 2 (parcial): sliders de brillo de Lamparita (191) y Led Ordenador (195).
// Pendiente: presets, color/efecto y apagado en reposo. Ver docs/EXPRESSIF_WLED.md.
#pragma once
#include "lvgl.h"

void uiLightsCreate(lv_obj_t* parent);   // oculta por defecto; crear ANTES de los popups (z-order)
void uiLightsShow();                     // pone g_lightsOpen = true
void uiLightsHide();                     // pone g_lightsOpen = false
bool uiLightsIsOpen();
