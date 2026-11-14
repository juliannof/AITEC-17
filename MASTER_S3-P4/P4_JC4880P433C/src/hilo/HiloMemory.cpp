// hilo/HiloMemory.cpp — Memoria activa del modo HILO (AITEC 2026-11-14 12:55). Ver HiloMemory.h.
#include "HiloMemory.h"
#include "HiloEngine.h"
#include "../config.h"
#include <stdio.h>

static volatile uint8_t s_preset    = 0;
static HiloSlot         s_slot      = {};
static uint8_t          s_bend      = HILO_BEND_RANGE_ST;
static ExSynth          s_lastSynth = (ExSynth)255;   // fuerza la primera carga
static char             s_l1[32]    = {};
static char             s_l2[32]    = {};

static void pushToEngine() {
    HiloParams p;
    p.scaleSt     = s_slot.scaleSt;
    p.bendRangeSt = s_bend;
    p.ccA         = s_slot.ccA;
    p.ccB         = s_slot.ccB;
    p.sens        = s_slot.sens;
    p.lfoOn       = s_slot.lfoOn;
    p.lfoRate10   = s_slot.lfoRate10;
    p.lfoDepth    = s_slot.lfoDepth;
    p.lfoDelay10  = s_slot.lfoDelay10;
    p.lfoDepthY   = s_slot.lfoDepthY;
    hiloEngineSetParams(p);
}

static void buildLines() {
    if (s_slot.lfoOn) snprintf(s_l1, sizeof(s_l1), "%u st  LFO %u.%uHz", (unsigned)s_slot.scaleSt,
                               (unsigned)(s_slot.lfoRate10 / 10), (unsigned)(s_slot.lfoRate10 % 10));
    else              snprintf(s_l1, sizeof(s_l1), "%u st  sin LFO", (unsigned)s_slot.scaleSt);
    if (s_slot.ccA != HILO_CC_NONE && s_slot.ccB != HILO_CC_NONE)
        snprintf(s_l2, sizeof(s_l2), "Y: CC%u + CC%u", (unsigned)s_slot.ccA, (unsigned)s_slot.ccB);
    else if (s_slot.ccA != HILO_CC_NONE)
        snprintf(s_l2, sizeof(s_l2), "Y: CC%u", (unsigned)s_slot.ccA);
    else if (s_slot.ccB != HILO_CC_NONE)
        snprintf(s_l2, sizeof(s_l2), "Y: CC%u", (unsigned)s_slot.ccB);
    else
        snprintf(s_l2, sizeof(s_l2), "Y: sin CC");
}

void hiloMemReload() {
    ExSynth syn = (ExSynth)g_currentSynth;
    hiloLoad(syn, s_preset, s_slot);          // memoria vacía → valores por defecto
    s_bend = hiloLoadBendRange(syn);
    s_lastSynth = syn;
    buildLines();
    pushToEngine();
}

void hiloMemInit() {
    s_preset = 0;
    hiloMemReload();
}

void hiloMemSyncToSynth() {
    if ((ExSynth)g_currentSynth != s_lastSynth) hiloMemReload();
}

void hiloMemSetPreset(uint8_t n) {
    if (n >= HILO_SLOTS) n = HILO_SLOTS - 1;
    s_preset = n;
    hiloMemReload();
}

uint8_t         hiloMemGetPreset()  { return s_preset; }
const HiloSlot& hiloMemSlot()       { return s_slot; }
uint8_t         hiloMemBendRange()  { return s_bend; }
const char*     hiloMemLine1()      { return s_l1; }
const char*     hiloMemLine2()      { return s_l2; }
