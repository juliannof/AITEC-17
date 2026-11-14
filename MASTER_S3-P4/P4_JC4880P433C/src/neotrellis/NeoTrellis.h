// neotrellis/NeoTrellis.h — ExPressif NeoTrellis driver (AITEC 2026-06-30)
#pragma once
#include <stdint.h>

void neotrellisInit();
void neotrellisUpdate();

// Apaga TODOS los LEDs y congela neotrellisUpdate() (2026-11-14 10:41) — previo al reinicio
// en modo OTA-only: el seesaw conserva el último color al reiniciar el ESP, y en OTA-only
// no se inicializa el NeoTrellis. Llamable desde Core1: el apagado real lo hace Core0
// (neotrellisUpdate) para no compartir el bus I2C; bloquea ≤300 ms hasta que se completa.
void neotrellisAllOff();

// Modo Bank (2026-07-04) — llamadas desde UIBank.cpp (Core1/LVGL).
// state[i]: 0=vacío/normal, 1=seleccionado (azul), 2=favorito (naranja).
// count = ítems válidos en la página activa (<= 8); el resto quedan apagados.
void neotrellisBankShowPage(const uint8_t* state, int count);
// Restaura los LEDs de modo Kaoss al cerrar Bank.
void neotrellisRestoreKaoss();
