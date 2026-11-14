// hilo/HiloEngine.cpp — Motor del modo HILO (AITEC 2026-11-14 11:45 → 12:55)
//
// X (brief §4, confirmado por el usuario 2026-11-14): pitch bend RELATIVO.
//   · Toque = 0 cents en el punto de contacto (sin salto). cents = base + dx_px·(escala_st·100/HILO_THREAD_PX);
//     bend14 = 8192 + cents/(bendRange·100)·8191, saturado a 0..16383.
//   · HOLD OFF: al soltar, el bend vuelve a 8192 con slew lineal de HILO_SLEW_MS.
//   · HOLD ON: al soltar se queda y el siguiente toque CONTINÚA desde ese valor (base = bend actual).
//     Si se apaga HOLD con el dedo levantado, vuelve al centro.
//   · Interpolación lineal entre muestras táctiles (tramo = separación entre muestras, 10-50 ms).
//   · La coordenada sale de la tarea táctil rápida (Fase 3) cuando corre; el ANCLA usa la coordenada del
//     toque-abajo si es reciente (HILO_ANCHOR_MS), para no perder los píxeles que el dedo ya recorrió entre
//     el toque real y el aviso de LVGL.
// Y: presión → hasta DOS CC (volumen / brillo, "aftertouch" del CS-80). Posición vertical dentro del hilo
//   (arriba = 127), recorrido = sens % del alto. Se envía solo si cambia; el CC NO se reinicia al soltar (brief).
// LFO (opcional, por memoria): vibrato en firmware que se SUMA al bend del ribbon. Frecuencia fija, retardo de
//   entrada + rampa de HILO_LFO_FADE_MS, profundidad máxima en cents, opcionalmente × Y. Solo con el dedo apoyado.
// Seguridad: fuera de Hilo, en reposo o al cambiar de canal con el bend ≠ centro, envía el centro (8192) una vez.
// No envía Note On/Off nunca (criterio 6 del brief).
//
// Hilos: tarea en Core0 (prioridad 3). Core1 solo llama a hiloEngineTouch/SetParams (spinlock). El estado
// interno del motor es privado de la tarea.
#include "HiloEngine.h"
#include "../config.h"
#include "../midi/MIDIOut.h"
#include "../kaoss/KaossPad.h"
#include "../display/Display.h"
#include <Arduino.h>
#include <math.h>

#define BEND_CENTER   8192.0f
#define BEND_MAX      16383
#define BEND_HALF     8191.0f
#define TWO_PI_F      6.2831853f

// ── Estado compartido Core1 → tarea ─────────────────────────────────────────────────────
static portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;
static struct {
    bool     pressing;     // gesto del hilo en curso (LVGL: PRESSED … RELEASED)
    int16_t  x, y;         // coordenadas FÍSICAS de respaldo
    uint32_t seq;
    uint32_t ms;
} s_in = {};

static HiloParams s_par = { HILO_SCALE_ST, HILO_BEND_RANGE_ST, HILO_CC_NONE, HILO_CC_NONE, 100, 0, 50, 20, 4, 0 };

void hiloEngineTouch(bool pressing, int16_t x, int16_t y) {
    portENTER_CRITICAL(&s_mux);
    s_in.pressing = pressing;
    s_in.x = x;
    s_in.y = y;
    s_in.seq++;
    s_in.ms = millis();
    portEXIT_CRITICAL(&s_mux);
}

void hiloEngineSetParams(const HiloParams& p) {
    portENTER_CRITICAL(&s_mux);
    s_par = p;
    portEXIT_CRITICAL(&s_mux);
}

// ── Conversiones ────────────────────────────────────────────────────────────────────────
static float bendToCents(float bend, uint8_t range) {
    return (bend - BEND_CENTER) / BEND_HALF * (float)(range * 100);
}

static float centsToBend(float cents, uint8_t range) {
    float lim = (float)(range * 100);
    if (cents >  lim) cents =  lim;
    if (cents < -lim) cents = -lim;
    return BEND_CENTER + cents / lim * BEND_HALF;
}

static uint16_t bendToInt(float bend) {
    long v = lroundf(bend);
    if (v < 0) v = 0;
    if (v > BEND_MAX) v = BEND_MAX;
    return (uint16_t)v;
}

// ── Tarea emisora ───────────────────────────────────────────────────────────────────────
static void hiloTask(void* pv) {
    (void)pv;
    // Estado PRIVADO de la tarea
    float    cur = BEND_CENTER;                              // bend del ribbon (14 bit, con decimales)
    float    segFrom = BEND_CENTER, segTo = BEND_CENTER;     // tramo de interpolación en curso
    uint32_t segT0 = 0, segDur = HILO_SEG_MIN_MS;
    bool     wasPressing = false;
    int16_t  anchorX = 0;
    float    baseCents = 0.0f;
    uint32_t lastSeq = 0, lastSampleMs = 0, pressMs = 0;
    uint16_t lastSent = (uint16_t)BEND_CENTER;
    uint8_t  lastCh = 0;
    float    lfoPhase = 0.0f;
    int      ccLastA = -1, ccLastB = -1;
    uint32_t lastTick = millis();

    TickType_t wake = xTaskGetTickCount();
    for (;;) {
        vTaskDelayUntil(&wake, pdMS_TO_TICKS(HILO_OUT_PERIOD_MS));
        const uint32_t now = millis();
        const float dt = (float)(now - lastTick) / 1000.0f;
        lastTick = now;

        // ── Instantáneas ────────────────────────────────────────────────────────────────
        bool gesture; int16_t xL, yL; uint32_t seqL, msL; HiloParams P;
        portENTER_CRITICAL(&s_mux);
        gesture = s_in.pressing; xL = s_in.x; yL = s_in.y; seqL = s_in.seq; msL = s_in.ms; P = s_par;
        portEXIT_CRITICAL(&s_mux);

        TouchSample fs;
        const bool have = touchFastGet(&fs);

        const uint8_t ch = kaoss.getChannel();
        const bool active = (bool)g_hiloOpen && !(bool)g_sleeping;

        // Fuera de Hilo, reposo o cambio de canal: dejar el synth en el centro y resetear
        if (!active || (lastCh != 0 && ch != lastCh)) {
            if (lastSent != (uint16_t)BEND_CENTER && lastCh != 0) {
                sendPitchBend(lastCh, (uint16_t)BEND_CENTER);
                lastSent = (uint16_t)BEND_CENTER;
            }
            cur = segFrom = segTo = BEND_CENTER;
            wasPressing = false;
            baseCents = 0.0f;
            lfoPhase = 0.0f;
            ccLastA = ccLastB = -1;
            lastCh = ch;
            continue;
        }
        lastCh = ch;

        // Gesto activo Y dedo realmente apoyado (la tarea rápida detecta la suelta antes que LVGL)
        const bool pressing = gesture && (have ? fs.touching : true);

        // Coordenadas FÍSICAS landscape: screen_x = LVGL_y, screen_y = 479 − LVGL_x
        int16_t x, y; uint32_t seq, sampleMs;
        if (have) { x = (int16_t)fs.y; y = (int16_t)(479 - (int)fs.x); seq = fs.seq; sampleMs = fs.ms; }
        else      { x = xL;            y = yL;                         seq = seqL;   sampleMs = msL; }

        const bool holdOn = (bool)g_holdMode;

        if (pressing && !wasPressing) {
            // Flanco de pulsación: ancla = punto de contacto (0 cents ahí). Si el toque-abajo es reciente se usa
            // su coordenada, no la actual. HOLD ON continúa desde el bend actual; HOLD OFF desde 0.
            anchorX = (have && (now - fs.downMs) < HILO_ANCHOR_MS) ? (int16_t)fs.downY : x;
            baseCents    = holdOn ? bendToCents(cur, P.bendRangeSt) : 0.0f;
            lastSeq      = seq - 1;               // fuerza a procesar esta primera muestra
            lastSampleMs = sampleMs - HILO_SEG_MIN_MS;
            pressMs      = now;
            lfoPhase     = 0.0f;
            ccLastA = ccLastB = -1;               // fuerza el envío inicial de los CC de presión
        }

        // Posición vertical normalizada (0 abajo … 1 arriba) con la sensibilidad de la memoria
        float yv = 0.0f;
        if (pressing) {
            float span = (float)HILO_AREA_H * (float)P.sens / 100.0f;
            yv = ((float)(479 - y)) / span;
            if (yv < 0.0f) yv = 0.0f;
            if (yv > 1.0f) yv = 1.0f;
        }

        if (pressing) {
            if (seq != lastSeq) {
                lastSeq = seq;
                uint32_t sdt = sampleMs - lastSampleMs;
                if (sdt < HILO_SEG_MIN_MS) sdt = HILO_SEG_MIN_MS;
                if (sdt > HILO_SEG_MAX_MS) sdt = HILO_SEG_MAX_MS;
                lastSampleMs = sampleMs;

                const float centsPerPx = (float)(P.scaleSt * 100) / (float)HILO_THREAD_PX;
                const float tgtCents   = baseCents + (float)(x - anchorX) * centsPerPx;
                segFrom = cur;                    // sin saltos: el tramo nuevo parte de lo que ya sale
                segTo   = centsToBend(tgtCents, P.bendRangeSt);
                segT0   = now;
                segDur  = sdt;
            }
        } else if (wasPressing) {
            // Flanco de suelta
            if (holdOn) { segFrom = segTo = cur; }                               // HOLD ON: se queda
            else        { segFrom = cur; segTo = BEND_CENTER; segT0 = now; segDur = HILO_SLEW_MS; }
        } else if (!holdOn && segTo != BEND_CENTER) {
            // HOLD apagado con el dedo levantado (se apagó después de soltar): vuelve al centro
            segFrom = cur; segTo = BEND_CENTER; segT0 = now; segDur = HILO_SLEW_MS;
        }
        wasPressing = pressing;

        // Avance de la interpolación lineal del ribbon
        float f = (segDur == 0) ? 1.0f : (float)(now - segT0) / (float)segDur;
        if (f > 1.0f) f = 1.0f;
        if (f < 0.0f) f = 0.0f;
        cur = segFrom + (segTo - segFrom) * f;

        // ── LFO opcional: se suma al bend del ribbon, solo con el dedo apoyado ─────────────
        float outBend = cur;
        if (P.lfoOn && pressing) {
            const float t     = (float)(now - pressMs);
            const float delay = (float)P.lfoDelay10 * 100.0f;
            float env = 0.0f;
            if (t > delay) env = fminf(1.0f, (t - delay) / (float)HILO_LFO_FADE_MS);
            const float depth = (float)P.lfoDepth * env * (P.lfoDepthY ? yv : 1.0f);
            lfoPhase += TWO_PI_F * ((float)P.lfoRate10 / 10.0f) * dt;
            if (lfoPhase > TWO_PI_F) lfoPhase -= TWO_PI_F;
            if (depth > 0.0f)
                outBend = centsToBend(bendToCents(cur, P.bendRangeSt) + depth * sinf(lfoPhase), P.bendRangeSt);
        } else {
            lfoPhase = 0.0f;
        }

        const uint16_t out = bendToInt(outBend);
        if (out != lastSent) {                    // solo si cambió
            sendPitchBend(ch, out);
            lastSent = out;
        }

        // ── Presión Y → CC (volumen / brillo) ──────────────────────────────────────────────
        // El CC no se reinicia al soltar (brief §4.3): el volumen/brillo queda donde estaba.
        if (pressing) {
            const int v = (int)lroundf(yv * 127.0f);
            if (P.ccA != HILO_CC_NONE && v != ccLastA) { sendCC(ch, P.ccA, (uint8_t)v); ccLastA = v; }
            if (P.ccB != HILO_CC_NONE && v != ccLastB) { sendCC(ch, P.ccB, (uint8_t)v); ccLastB = v; }
        }
    }
}

void hiloEngineInit() {
    xTaskCreatePinnedToCore(hiloTask, "HiloBend", 4096, NULL, 3, NULL, 0);
}
