// hilo/HiloEngine.h — Motor del modo HILO (AITEC 2026-11-14 11:45 → 12:55)
// Modelo (ver docs/HILO.md): X = pitch bend RELATIVO al punto de apoyo (vibrato = movimiento real del
// dedo, sin LFO por defecto); Y = presión → hasta DOS CC (volumen / brillo); LFO de vibrato OPCIONAL en
// firmware que se suma al bend (apagado por defecto: Trautonium; activo en la memoria CS-80).
//
// Reparto de trabajo:
//   · UIHilo (Core1/LVGL) solo avisa del INICIO y FIN del gesto (el hilo tiene PRESS_LOCK) con
//     hiloEngineTouch(), que además aporta coordenadas de respaldo.
//   · Las coordenadas salen de la tarea táctil rápida (display/Display, Fase 3) cuando está en marcha.
//   · El motor, en SU PROPIA TAREA a ~100 Hz, hace todo lo demás: ancla, cents, interpolación, HOLD,
//     LFO, CC de presión y envío MIDI (sendPitchBend / sendCC, serializados con el mutex de MIDIOut).
//   · No envía Note On/Off nunca.
#pragma once
#include <stdint.h>

// Parámetros de la memoria activa + bend range del synth (los carga hilo/HiloMemory).
struct HiloParams {
    uint8_t scaleSt;       // semitonos en el ancho completo (1-24)
    uint8_t bendRangeSt;   // bend range del synth en ± semitonos (1-24)
    uint8_t ccA, ccB;      // destinos de la presión Y (0-127 o HILO_CC_NONE)
    uint8_t sens;          // % del alto del hilo que recorre 0-127 (10-100)
    uint8_t lfoOn;         // 0/1
    uint8_t lfoRate10;     // Hz × 10
    uint8_t lfoDepth;      // cents
    uint8_t lfoDelay10;    // décimas de segundo
    uint8_t lfoDepthY;     // 1 = profundidad × Y
};

// Crea la tarea emisora. Llamar UNA vez en setup(), tras MIDI.begin() y midiOutInit().
void hiloEngineInit();

// Gesto del hilo: pressing=true desde el PRESSED del área del hilo hasta su RELEASED. x,y en px FÍSICOS
// landscape (x 0-799, y 0-479): coordenadas de respaldo si no hay tarea táctil rápida. Solo Core1.
void hiloEngineTouch(bool pressing, int16_t x, int16_t y);

// Sustituye los parámetros (memoria o synth distintos, o tras editar). Solo Core1. Barata.
void hiloEngineSetParams(const HiloParams& p);
