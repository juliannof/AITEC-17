// display/UIHiloEdit.h — Editor de la memoria del modo HILO (AITEC 2026-11-14 12:55)
// Superposición a pantalla completa (mismo patrón que UIKaosEdit): se abre desde el botón PRESET de la
// pantalla Hilo; los cambios se guardan en NVS (nvs/HiloStore) solo con GUARDAR, CANCELAR los descarta.
// Campos (pasos con − / +, repetición al mantener): escala (st), bend range del SYNTH (st), Y → CC A,
// Y → CC B, sensibilidad de Y (%), LFO on/off, frecuencia, profundidad (cents), retardo (s), profundidad × Y.
// Botones con la FORMA de Kaos (display/UiButtons).
#pragma once
#include "lvgl.h"

void uiHiloEditCreate(lv_obj_t* parent);   // oculto; crear tras uiKaosEditCreate() (queda por encima de Hilo y Banco)
void uiHiloEditShow();
void uiHiloEditHide();
bool uiHiloEditIsOpen();
