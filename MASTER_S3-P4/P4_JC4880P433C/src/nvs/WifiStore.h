// nvs/WifiStore.h — Credenciales WiFi en NVS (AITEC 2026-10-12 13:50)
// Namespace NVS "wifi", claves "ssid" y "pass". Se introducen desde la
// pantalla (display/UIWifiCfg.*). OJO: NVS no está cifrado — la clave queda
// en claro en la flash del equipo (aceptable para este uso, no se sube a git).
#pragma once
#include <stddef.h>

// Carga SSID y clave. Devuelve true si hay SSID guardado. Los buffers quedan
// siempre terminados en '\0' (vacíos si no hay nada).
bool wifiStoreLoad(char* ssid, size_t ssidSize, char* pass, size_t passSize);
bool wifiStoreSave(const char* ssid, const char* pass);
void wifiStoreClear();   // borra SOLO ssid/pass (no otaPass/otaMode, 2026-11-14 10:41)

// ── OTA (2026-11-14 10:41) — mismas claves que el S2 pero en el namespace "wifi" ──
// otaPass: clave Basic Auth de ElegantOTA (usuario "ota"). Sin clave → sin autenticación
// (igual que el S2). Devuelve true si hay clave; el buffer queda siempre terminado en '\0'.
bool wifiStoreOtaPass(char* out, size_t size);
// otaMode: flag "arranca en OTA-only". Set lo activa; Take lo LEE Y BORRA en el acto
// (así un fallo posterior nunca deja el equipo en bucle OTA).
void wifiStoreSetOtaMode(bool on);
bool wifiStoreTakeOtaMode();
