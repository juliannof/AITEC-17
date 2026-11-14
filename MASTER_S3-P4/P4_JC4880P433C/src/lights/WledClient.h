// lights/WledClient.h — Cliente WLED por WiFi (AITEC 2026-10-12 13:32)
// FASE 1: conecta al WiFi (ESP32-C6, esp-hosted) y lee el estado de los WLED,
// solo para diagnóstico por log. El control (on/bri/ps/color) es Fase 2.
// Ver docs/EXPRESSIF_WLED.md. Todo corre en una tarea propia (Core0): NUNCA
// llamar a HTTP desde el task LVGL (Core1).
#pragma once
#include <stdint.h>

struct WledState {
    bool    valid;     // la lectura fue correcta
    bool    on;
    uint8_t bri;       // 0-255
    int16_t ps;        // preset activo (-1 = ninguno)
};

enum WledDev : uint8_t { WLED_DEV_MAIN = 0, WLED_DEV_WS = 1, WLED_DEV_COUNT = 2 };

void  wledInit();                               // crea la tarea; no bloquea setup()
bool  wledWifiConnected();
bool  wledGetCached(WledDev dev, WledState& out);   // último estado leído (sin red)

// Estado del WiFi y credenciales (2026-10-12 13:50: configuración por pantalla)
enum WledWifiState : uint8_t { WLED_WIFI_NOCREDS = 0, WLED_WIFI_CONNECTING, WLED_WIFI_CONNECTED, WLED_WIFI_FAILED,
                               WLED_WIFI_IDLE /* (2026-10-12 16:13) desconectada a propósito: nadie opera las luces */ };
WledWifiState wledWifiState();
void  wledWifiIp(char* buf, unsigned size);     // "192.168.1.x" o "" si no hay
// Barrido de redes (2026-10-12 13:58): lo ejecuta la tarea WLED (Core0), nunca la UI.
struct WledNet {
    char   ssid[33];
    int8_t rssi;       // dBm
    bool   secure;     // false = red abierta
};
void     wledScanRequest();                       // pide un barrido (no bloquea)
bool     wledScanBusy();                          // true mientras barre (~2-5 s)
int      wledScanError();                         // 0 ok · -1 WiFi.mode(STA) falló (C6/esp-hosted) · -2 barrido no lanzado/falló · -3 timeout (2026-10-12 14:25)
uint32_t wledScanSeq();                           // sube cada vez que hay lista nueva
int      wledScanGet(WledNet* out, int maxN);     // copia la última lista (más fuerte primero)

// Control (2026-10-12 15:26, Fase 2): brillo. 0 = apagar; 1..255 = encender a ese brillo.
// No bloquea: guarda el valor y la tarea WLED lo envía (el último valor gana,
// separación mínima WLED_CMD_MIN_MS) — apto para llamarlo en cada movimiento de un slider.
void  wledSetBrightness(WledDev dev, uint8_t bri);

// Presets (2026-10-12 16:04): lista leída de GET /presets.json (filtrada, sin cargar todo en RAM).
struct WledPreset {
    uint8_t id;
    bool    playlist;
    char    name[24];
};
void     wledPresetsRequest(WledDev dev);                       // pide (re)cargar la lista; no bloquea
uint32_t wledPresetsSeq(WledDev dev);                           // sube cada vez que hay lista nueva
int      wledPresetsGet(WledDev dev, WledPreset* out, int maxN);// copia la lista (ordenada por id)
void     wledApplyPreset(WledDev dev, uint8_t id);              // POST {"ps":id}; no bloquea

// WiFi bajo demanda (2026-10-12 16:13): con WLED_WIFI_ON_DEMAND el radio solo se asocia mientras
// alguien opera las luces. Llamar mientras la pantalla Lights esté abierta (el
// control y los presets ya lo hacen solos). Desconecta WLED_WIFI_IDLE_MS después.
void  wledWifiRequest();

// Reposo (2026-10-12 16:52): true = guardar el estado real de cada luz y apagarla; false = reponer
// SOLO las que estaban encendidas. No bloquea: conecta el WiFi si hace falta (bajo demanda).
void  wledLightsSleep(bool sleeping);

void  wledCredentialsChanged();                 // llamar tras guardar credenciales nuevas: reconecta sin reiniciar
