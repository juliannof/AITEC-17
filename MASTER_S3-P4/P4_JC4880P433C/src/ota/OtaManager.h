// ota/OtaManager.h — OTA por WiFi del ExPressif, copia del OtaManager del S2 (AITEC 2026-11-14 10:41)
//
// Disparo: botón "WIFI OTA" en la pantalla LIGHTS → otaRequestReboot() → reinicio en modo
// OTA-only (main.cpp::setup() lee wifi/otaMode al principio) → enableForUpload(true):
// conecta con las credenciales de nvs/WifiStore, levanta ElegantOTA y se queda en un
// bucle bloqueante. WiFi permanece APAGADO en operación normal.
//
// Solo se cambia respecto al S2 lo que obliga el hardware (ver docs/WIFI-OTA.md §P4):
// credenciales en nvs/WifiStore, pantalla en LVGL (labels rotados), bucle con
// lv_tick_inc/lv_task_handler y sin lo específico de RS485.
#pragma once
#include <Arduino.h>
#include <functional>

using CbStatus = std::function<void(const char* msg)>;   // feedback de estado (log)

class OtaManager {
public:
    // ── Ciclo de vida ─────────────────────────────────────────
    void begin();                                    // marca inactivo (WiFi sigue apagado)
    void tick();                                     // sin trabajo: handleClient vive en el bucle bloqueante

    // ── Acciones ──────────────────────────────────────────────
    // Conecta la red guardada + ElegantOTA. NO vuelve si todo va bien (bucle bloqueante);
    // vuelve solo si falla (sin credenciales / WiFi no conecta).
    void enableForUpload(bool otaOnlyMode = false);
    void disable();                                  // desconecta y apaga WiFi

    // ── Callback de estado ────────────────────────────────────
    void onStatus(CbStatus cb) { _cbStatus = cb; }

    // ── Estado ────────────────────────────────────────────────
    bool isOtaActive()    const { return _otaActive; }
    bool isConnected()    const;
    bool hasCredentials() const;

private:
    bool     _otaActive = false;
    CbStatus _cbStatus;

    void _status(const char* msg);
    bool _loadCredentials(char* ssid, size_t ssidSize, char* pass, size_t passSize,
                          char* otaPass, size_t otaPassSize);
    void _buildScreen(const char* octet, const char* fullIp);
};

extern OtaManager otaManager;

// Equivalente a _satWiFiOta() del S2: cierra la UI, apaga pantalla y LEDs, guarda
// wifi/otaMode=1 y reinicia en modo OTA-only. Llamar desde el task LVGL (Core1).
void otaRequestReboot();
