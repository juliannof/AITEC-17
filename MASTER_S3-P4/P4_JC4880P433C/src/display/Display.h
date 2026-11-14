// src/display/Display.h
#pragma once
#include <Arduino.h>
#include "lvgl.h"

void initDisplay();
void displaySetBrightness(uint8_t percent);

// ── Lectura táctil rápida (Hilo, Fase 3, 2026-11-14 12:55) ──────────────────────────────────────
// Una tarea propia (Core0) sondea la GT911 cada HILO_TOUCH_PERIOD_MS y guarda la última muestra. Con la
// tarea en marcha es la ÚNICA dueña del bus I2C del touch: el read_cb de LVGL consume la muestra
// guardada en vez de leer el bus. Coordenadas CRUDAS en el espacio de LVGL portrait (x 0-479, y 0-799).
struct TouchSample {
    bool     touching;
    uint16_t x, y, strength;
    uint32_t seq;      // +1 cada vez que cambia (apoyar, soltar o moverse): marca las muestras NUEVAS reales
    uint32_t ms;       // millis() del último cambio
    uint16_t downX, downY;   // coordenada del último toque-abajo
    uint32_t downMs;         // millis() del último toque-abajo
};
void displayStartTouchTask();                // llamar tras initDisplay() en el arranque NORMAL (no en OTA-only)
bool touchFastGet(TouchSample* out);         // false si la tarea no corre (entonces se usa la ruta de LVGL)
lv_display_t* getDisplay();
lv_obj_t* displayGetRoot();
lv_obj_t* displayGetContentArea();