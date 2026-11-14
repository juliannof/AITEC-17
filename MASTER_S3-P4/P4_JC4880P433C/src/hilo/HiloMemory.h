// hilo/HiloMemory.h — Memoria activa del modo HILO (AITEC 2026-11-14 12:55)
// Equivalente Hilo de kaoss/KaossPad: guarda la memoria (0-19) seleccionada, carga su HiloSlot y el bend range
// del synth activo desde NVS (nvs/HiloStore) y los pasa al motor (hilo/HiloEngine). Se recarga al cambiar de
// memoria, de synth o tras editar.
#pragma once
#include <stdint.h>
#include "../nvs/HiloStore.h"

void            hiloMemInit();                 // tras hiloInit() y hiloEngineInit(): carga y pasa los parámetros al motor
void            hiloMemSyncToSynth();          // recarga si cambió el synth (barato: sale pronto si no cambió)
void            hiloMemSetPreset(uint8_t n);   // memoria 0-19
uint8_t         hiloMemGetPreset();            // legible desde cualquier core
void            hiloMemReload();               // recarga slot + bend range activos y actualiza el motor (tras editar)
const HiloSlot& hiloMemSlot();                 // slot activo (valores por defecto si la memoria está vacía)
uint8_t         hiloMemBendRange();            // bend range del synth activo (± semitonos)

// Textos cortos para el popup de preset (2 líneas), p. ej. "5 st · LFO 5.0Hz" / "Y: CC74 + CC7".
const char*     hiloMemLine1();
const char*     hiloMemLine2();
