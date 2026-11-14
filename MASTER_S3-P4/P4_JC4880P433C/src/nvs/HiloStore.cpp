// nvs/HiloStore.cpp — Almacén NVS de memorias del modo HILO (AITEC 2026-11-14 12:55)
// Ver HiloStore.h. Patrón de nvs/KaosStore.cpp (Preferences, bytes crudos).
#include "HiloStore.h"
#include <Preferences.h>
#include <stdio.h>

static Preferences s_prefs;

static void slotKey(ExSynth synth, uint8_t slot, char* out, size_t n) {
    snprintf(out, n, "s%u_%02u", (unsigned)synth, (unsigned)slot);
}

HiloSlot hiloDefaultSlot() {
    HiloSlot d = {};
    d.configured = 0;
    d.scaleSt    = HILO_SCALE_ST;
    d.ccA        = HILO_CC_NONE;
    d.ccB        = HILO_CC_NONE;
    d.sens       = 100;
    d.lfoOn      = 0;
    d.lfoRate10  = 50;     // 5,0 Hz
    d.lfoDepth   = 20;     // cents
    d.lfoDelay10 = 4;      // 0,4 s
    d.lfoDepthY  = 0;
    return d;
}

// Acota los campos a su rango válido (la NVS puede venir de otra versión o corrupta).
static void sanitize(HiloSlot& s) {
    if (s.scaleSt < 1)  s.scaleSt = 1;
    if (s.scaleSt > 24) s.scaleSt = 24;
    if (s.ccA != HILO_CC_NONE && s.ccA > 127) s.ccA = HILO_CC_NONE;
    if (s.ccB != HILO_CC_NONE && s.ccB > 127) s.ccB = HILO_CC_NONE;
    if (s.sens < 10)  s.sens = 10;
    if (s.sens > 100) s.sens = 100;
    s.lfoOn     = s.lfoOn ? 1 : 0;
    if (s.lfoRate10 < 5)   s.lfoRate10 = 5;
    if (s.lfoRate10 > 100) s.lfoRate10 = 100;
    if (s.lfoDepth > 100)  s.lfoDepth = 100;
    if (s.lfoDelay10 > 20) s.lfoDelay10 = 20;
    s.lfoDepthY = s.lfoDepthY ? 1 : 0;
}

bool hiloLoad(ExSynth synth, uint8_t slot, HiloSlot& out) {
    out = hiloDefaultSlot();
    if (slot >= HILO_SLOTS) return false;
    char key[8];
    slotKey(synth, slot, key, sizeof(key));
    if (s_prefs.getBytesLength(key) != sizeof(HiloSlot)) return false;
    HiloSlot tmp = {};
    s_prefs.getBytes(key, &tmp, sizeof(HiloSlot));
    if (!tmp.configured) return false;
    sanitize(tmp);
    out = tmp;
    return true;
}

bool hiloSave(ExSynth synth, uint8_t slot, const HiloSlot& s) {
    if (slot >= HILO_SLOTS) return false;
    HiloSlot tmp = s;
    sanitize(tmp);
    char key[8];
    slotKey(synth, slot, key, sizeof(key));
    return s_prefs.putBytes(key, &tmp, sizeof(HiloSlot)) == sizeof(HiloSlot);
}

uint8_t hiloLoadBendRange(ExSynth synth) {
    char key[4];
    snprintf(key, sizeof(key), "b%u", (unsigned)synth);
    uint8_t v = s_prefs.getUChar(key, HILO_BEND_RANGE_ST);
    return (v >= 1 && v <= 24) ? v : HILO_BEND_RANGE_ST;
}

bool hiloSaveBendRange(ExSynth synth, uint8_t st) {
    if (st < 1 || st > 24) return false;
    char key[4];
    snprintf(key, sizeof(key), "b%u", (unsigned)synth);
    return s_prefs.putUChar(key, st) == 1;
}

bool hiloInit() {
    bool ok = s_prefs.begin("hilo", false);
    if (!s_prefs.getUChar("seeded", 0)) {
        for (uint8_t sy = 0; sy < NUM_SYNTHS; sy++) {
            // M01 — Trautonium: bend relativo, Y → volumen, sin LFO (el vibrato es el dedo)
            HiloSlot t = hiloDefaultSlot();
            t.configured = 1;
            t.ccA = 7;
            hiloSave((ExSynth)sy, 0, t);
            // M02 — CS-80: Y → brillo + volumen, LFO ~5 Hz con retardo, profundidad controlada por Y
            HiloSlot c = hiloDefaultSlot();
            c.configured = 1;
            c.ccA = 74;
            c.ccB = 7;
            c.lfoOn = 1;
            c.lfoRate10 = 50;
            c.lfoDepth = 20;
            c.lfoDelay10 = 4;
            c.lfoDepthY = 1;
            hiloSave((ExSynth)sy, 1, c);
        }
        s_prefs.putUChar("seeded", 1);
    }
    return ok;
}
