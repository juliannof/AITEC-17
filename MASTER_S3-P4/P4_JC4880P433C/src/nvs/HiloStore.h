// nvs/HiloStore.h — Almacén NVS de memorias del modo HILO (AITEC 2026-11-14 12:55)
// Namespace NVS "hilo" (el namespace "kaos" no se toca). Misma estructura de claves que KaosStore:
// slot "s<synth>_<slot 2 dígitos>", bend range por synth "b<synth>". El CANAL MIDI es el de Kaos
// (kaosLoadChannel), único por synth y compartido entre modos.
//
// Modelo (ver docs/HILO.md): X = pitch bend relativo; Y = presión → hasta DOS CC (volumen/brillo,
// "aftertouch" del CS-80); LFO opcional en firmware que se suma al bend, apagado por defecto
// (Trautonium: sin LFO; CS-80: con LFO).
#pragma once
#include <stdint.h>
#include "../config.h"   // ExSynth, HILO_*

struct HiloSlot {
    uint8_t configured;   // 0 = vacío / sin configurar
    uint8_t scaleSt;      // semitonos que abarca el ancho completo del hilo (1-24)
    uint8_t ccA;          // destino 1 de la presión Y: 0-127, o HILO_CC_NONE
    uint8_t ccB;          // destino 2 de la presión Y: 0-127, o HILO_CC_NONE
    uint8_t sens;         // % del alto del hilo que recorre el CC de 0 a 127 (10-100)
    uint8_t lfoOn;        // 0/1 — LFO de vibrato en firmware
    uint8_t lfoRate10;    // frecuencia del LFO en Hz×10 (5-100 → 0,5-10 Hz)
    uint8_t lfoDepth;     // profundidad máxima del LFO en cents (0-100)
    uint8_t lfoDelay10;   // retardo de entrada del LFO en décimas de segundo (0-20)
    uint8_t lfoDepthY;    // 1 = la profundidad del LFO se multiplica por Y (apretar más = más vibrato)
};

// Valores por defecto (memoria vacía): solo pitch bend, sin CC ni LFO.
HiloSlot hiloDefaultSlot();

// Siembra la primera vez (flag "seeded"): M01 = Trautonium (Y → CC7 volumen, sin LFO),
// M02 = CS-80 (Y → CC74 brillo + CC7 volumen, LFO 5 Hz / 20 cents / 0,4 s, profundidad × Y).
// CC7 como volumen es el valor por defecto; verificar en cada manual qué synth lo recibe.
bool hiloInit();

// false si la memoria está vacía — `out` queda con los valores por defecto en ese caso.
bool hiloLoad(ExSynth synth, uint8_t slot, HiloSlot& out);
bool hiloSave(ExSynth synth, uint8_t slot, const HiloSlot& s);

// Bend range del SYNTH en ± semitonos (1-24): DEBE coincidir con el del patch (sin RPN). Por defecto HILO_BEND_RANGE_ST.
uint8_t hiloLoadBendRange(ExSynth synth);
bool    hiloSaveBendRange(ExSynth synth, uint8_t st);
