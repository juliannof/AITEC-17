// nvs/WifiStore.cpp — Credenciales WiFi en NVS (AITEC 2026-10-12 13:50)
#include "WifiStore.h"
#include <Preferences.h>
#include <string.h>

// Una instancia por llamada: se usa desde el task LVGL (Core1) y desde el
// task WLED (Core0), así no se comparte estado de Preferences entre cores.
bool wifiStoreLoad(char* ssid, size_t ssidSize, char* pass, size_t passSize) {
    if (ssid && ssidSize) ssid[0] = '\0';
    if (pass && passSize) pass[0] = '\0';
    Preferences p;
    // (2026-10-12 14:59) Lectura/escritura (readOnly=false) a propósito: en solo lectura, mientras
    // el namespace no existe, Preferences registra "nvs_open failed: NOT_FOUND"
    // como [E] en cada consulta (la tarea WLED consulta cada 500 ms sin credenciales).
    // Abrirlo en RW lo crea vacío una vez y no vuelve a haber error.
    if (!p.begin("wifi", false)) return false;
    String s = p.getString("ssid", "");
    String k = p.getString("pass", "");
    p.end();
    if (ssid && ssidSize) strlcpy(ssid, s.c_str(), ssidSize);
    if (pass && passSize) strlcpy(pass, k.c_str(), passSize);
    return s.length() > 0;
}

bool wifiStoreSave(const char* ssid, const char* pass) {
    Preferences p;
    if (!p.begin("wifi", false)) return false;
    bool ok = (p.putString("ssid", ssid ? ssid : "") > 0 || !ssid || !ssid[0]);
    p.putString("pass", pass ? pass : "");
    p.end();
    return ok;
}

void wifiStoreClear() {
    Preferences p;
    if (!p.begin("wifi", false)) return;
    // (2026-11-14 10:41) Antes p.clear() — habría borrado también otaPass/otaMode, que
    // comparten namespace. Ahora solo las credenciales WiFi.
    p.remove("ssid");
    p.remove("pass");
    p.end();
}

bool wifiStoreOtaPass(char* out, size_t size) {
    if (out && size) out[0] = '\0';
    Preferences p;
    if (!p.begin("wifi", false)) return false;   // RW por la misma razón que wifiStoreLoad()
    // (2026-11-14 11:09) isKey antes de leer: getString() de una clave inexistente registra
    // "[E] nvs_get_str len fail: otaPass NOT_FOUND" — ruido, no fallo (no hay otaPass por defecto).
    if (!p.isKey("otaPass")) { p.end(); return false; }
    String o = p.getString("otaPass", "");
    p.end();
    if (out && size) strlcpy(out, o.c_str(), size);
    return o.length() > 0;
}

void wifiStoreSetOtaMode(bool on) {
    Preferences p;
    if (!p.begin("wifi", false)) return;
    p.putBool("otaMode", on);
    p.end();
}

bool wifiStoreTakeOtaMode() {
    Preferences p;
    if (!p.begin("wifi", false)) return false;
    bool on = p.getBool("otaMode", false);
    if (on) p.remove("otaMode");   // borrado inmediato: nunca bucle OTA
    p.end();
    return on;
}
