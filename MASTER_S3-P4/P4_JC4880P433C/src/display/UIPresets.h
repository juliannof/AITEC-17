// display/UIPresets.h — Lista desplegable de presets WLED (AITEC 2026-10-12 16:10)
// Se abre desde el botón PRESETS bajo cada fader de UILights. Muestra los presets
// del dispositivo (leídos de /presets.json) y al tocar uno lo aplica ({"ps":N}).
// NO usa lv_dropdown: su selección compara el toque en bruto con las coordenadas
// sin transformar de la lista y su lista cuelga de la pantalla (ver UIPresets.cpp).
#pragma once
#include "lvgl.h"
#include "../lights/WledClient.h"

void uiPresetsCreate(lv_obj_t* parent);    // oculto por defecto; crear tras uiLightsCreate()
void uiPresetsShow(WledDev dev);
void uiPresetsHide();
bool uiPresetsIsOpen();
