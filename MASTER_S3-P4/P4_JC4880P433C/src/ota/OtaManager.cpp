// ota/OtaManager.cpp — OTA por WiFi del ExPressif (AITEC 2026-11-14 10:41)
// Copia del comportamiento de S2/S2_V1/src/OTA/Otamanager.cpp. Diferencias impuestas
// por el hardware del P4 (todas listadas en docs/WIFI-OTA.md, sección ExPressif):
//   · credenciales en nvs/WifiStore (namespace "wifi"), no en "ptxx";
//   · sin bloque anti back-feed RS485 ni recuperación rs485.begin() (el P4 no lo tiene);
//   · pantalla en LVGL con labels rotados (patrón place_rot de UILights/UIWifiCfg);
//   · el bucle bloqueante avanza LVGL a mano (el reloj LVGL es manual, ver main.cpp::taskCore1);
//   · NO se imprime la clave WiFi ni otaPass en el log (solo el SSID).
#include "OtaManager.h"
#include "../config.h"
#include "../fw_info.h"
#include "../display/Display.h"
#include "../display/UIWifiCfg.h"
#include "../neotrellis/NeoTrellis.h"
#include "../nvs/WifiStore.h"
#include "lvgl.h"
#include <WiFi.h>
#include <WebServer.h>
#include <ElegantOTA.h>

LV_FONT_DECLARE(lv_font_dseg7_44);   // src/fonts/DSEG7_44.c — solo 0-9 . :

#define OTA_PH_H   480   // alto físico (landscape 800×480); LVGL es portrait 480×800 rotado 90°

OtaManager otaManager;

// ── Estado transitorio de la pantalla OTA (helpers file-scope, solo durante el bucle OTA) ──
static WebServer      server(80);
static unsigned long  ota_progress_millis = 0;
static lv_obj_t*      s_scr    = nullptr;   // contenedor negro a pantalla completa
static lv_obj_t*      s_lblSub = nullptr;   // subtítulo: "Esperando upload..." → "Subiendo... N%"
static uint32_t       s_lvLast = 0;         // último avance del reloj LVGL

// ── Helpers de geometría física (mismo mapeo que UILights.cpp) ────────────────────────────
// Rectángulo SIN rotar en coordenadas físicas: esquina (sx,sy), w×h.
static void put(lv_obj_t* o, int sx, int sy, int w, int h) {
    lv_obj_set_pos(o, OTA_PH_H - sy - h, sx);
    lv_obj_set_size(o, h, w);
}

// Label rotado 90°, caja de diseño landscape w×h centrada en el rectángulo físico.
static lv_obj_t* make_label(const char* text, const lv_font_t* font, uint32_t col,
                            int sx, int sy, int w, int h) {
    lv_obj_t* l = lv_label_create(s_scr);
    lv_label_set_text(l, text);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(col), 0);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    int cx = OTA_PH_H - sy - h / 2;
    int cy = sx + w / 2;
    lv_obj_set_size(l, w, h);
    lv_obj_set_pos(l, cx - w / 2, cy - h / 2);
    lv_obj_set_style_transform_rotation(l, 900, 0);
    lv_obj_set_style_transform_pivot_x(l, LV_PCT(50), 0);
    lv_obj_set_style_transform_pivot_y(l, LV_PCT(50), 0);
    return l;
}

static lv_obj_t* make_rect(int sx, int sy, int w, int h, uint32_t col) {
    lv_obj_t* r = lv_obj_create(s_scr);
    lv_obj_remove_style_all(r);   // ANTES de colocar/dimensionar (trampa 1, docs/WIFI_EXPRESSIF.md)
    put(r, sx, sy, w, h);
    lv_obj_set_style_bg_color(r, lv_color_hex(col), 0);
    lv_obj_set_style_bg_opa(r, LV_OPA_COVER, 0);
    return r;
}

// Avanza el reloj LVGL con tiempo real y dibuja. El reloj de LVGL es manual en este
// proyecto (lv_tick_inc en taskCore1); en OTA-only no hay tareas, así que lo hacemos aquí.
static void lvPump(bool force = false) {
    uint32_t now = millis();
    if (!force && (now - s_lvLast) < OTA_LV_TICK_MS) return;
    lv_tick_inc(now - s_lvLast);
    s_lvLast = now;
    lv_task_handler();
}

// ── Callbacks ElegantOTA ──────────────────────────────────────────────────────────────────
static void onOTAStart() {
    log_i("[OTA] Update started!");
    // (2026-11-14 11:09) Backlight a 0 durante la subida: cada escritura/borrado de flash suspende
    // la caché y el MIPI-DSI (framebuffers en PSRAM) hace underrun → flashes azules en el panel.
    // Es una limitación del core (SPI_FLASH_AUTO_SUSPEND desactivado en el sdkconfig precompilado),
    // no arreglable desde la app; se oculta. El progreso sigue en la página de ElegantOTA del navegador.
    displaySetBrightness(0);
}

static void onOTAProgress(size_t current, size_t final) {
    if (millis() - ota_progress_millis > OTA_PROGRESS_MS) {
        ota_progress_millis = millis();
        log_i("[OTA] Progress: %u / %u bytes", (unsigned)current, (unsigned)final);

        // upload.totalSize (pasado aquí como "final") es acumulativo, no el tamaño real
        // del archivo (bug de ElegantOTA en modo síncrono) — Content-Length real de la petición.
        int contentLength = server.clientContentLength();
        if (contentLength > 0 && s_lblSub) {
            uint8_t pct = (uint8_t)(((uint64_t)current * 100) / (uint32_t)contentLength);
            if (pct > 100) pct = 100;
            char buf[24];
            snprintf(buf, sizeof(buf), "Subiendo... %u%%", pct);
            lv_label_set_text(s_lblSub, buf);
            // handleClient() está BLOQUEADO durante la subida, así que el bucle principal no
            // llama a LVGL: hay que pintar aquí (el S2 dibuja directo con LovyanGFX).
            lvPump(true);
            lv_refr_now(NULL);
        }
    }
}

static void onOTAEnd(bool success) {
    if (success) {
        log_i("[OTA] Update finished successfully!");   // ElegantOTA reinicia solo: la pantalla vuelve en el arranque
    } else {
        log_e("[OTA] Error during update!");
        displaySetBrightness(BRIGHTNESS_OTA);           // subida fallida: no dejar la pantalla apagada (2026-11-14 11:09)
    }
}

// ─────────────────────────────────────────────────────────────────────────────────────────
void OtaManager::begin() {
    _otaActive = false;
}

void OtaManager::tick() {
    // Con ElegantOTA, server.handleClient() vive en el bucle bloqueante de enableForUpload().
}

// Pantalla OTA — copia de enableForUpload() del S2 escalada a 800×480 (S2: 320 px de alto → ×1.5).
void OtaManager::_buildScreen(const char* octet, const char* fullIp) {
    s_scr = lv_obj_create(displayGetRoot());
    lv_obj_remove_style_all(s_scr);
    lv_obj_set_size(s_scr, LV_PCT(100), LV_PCT(100));
    lv_obj_set_pos(s_scr, 0, 0);
    lv_obj_set_style_bg_color(s_scr, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(s_scr, LV_OPA_COVER, 0);
    lv_obj_clear_flag(s_scr, LV_OBJ_FLAG_SCROLLABLE);

    // Cabecera roja a todo el ancho + "WiFi OTA" en blanco
    make_rect(0, 0, 800, 57, COL_OTA);
    make_label("WiFi OTA", &lv_font_montserrat_24, 0xFFFFFF, 0, 14, 800, 28);

    // Subtítulo (se sustituye por "Subiendo... N%" durante la subida)
    s_lblSub = make_label("Esperando upload...", &lv_font_montserrat_16, 0xFFFFFF, 0, 70, 800, 22);

    // Separador rojo, margen 30 px (S2: 20 px × 1.5)
    make_rect(30, 102, 740, 2, COL_OTA);

    // Último octeto de la IP — grande, rojo, centrado
    make_label(octet, &lv_font_dseg7_44, COL_OTA, 0, 209, 800, 46);

    // IP completa — pequeña, gris, referencia
    make_label(fullIp, &lv_font_montserrat_16, COL_TEXT_DIM, 0, 361, 800, 22);

    // Versión del firmware EN EJECUCIÓN (2026-11-14 10:59): tras subir, confirma que arrancó el nuevo
    char fw[64];
    snprintf(fw, sizeof(fw), "FW %s   %s", FW_VERSION, FW_BUILD_ID);
    make_label(fw, &lv_font_montserrat_16, COL_TEXT_DIM, 0, 395, 800, 22);
}

// ─────────────────────────────────────────────────────────────────────────────────────────
void OtaManager::enableForUpload(bool otaOnlyMode) {
    (void)otaOnlyMode;   // igual que el S2: el parámetro existe pero no cambia el flujo

    char ssid[64]            = {};
    char pass[WIFI_PASS_MAX + 1] = {};
    char otaPass[33]         = {};

    // 1. Credenciales
    if (!_loadCredentials(ssid, sizeof(ssid), pass, sizeof(pass), otaPass, sizeof(otaPass))) {
        log_e("[OTA] ERROR: Sin credenciales");
        _status("Sin credenciales. Config WiFi primero.");
        return;
    }

    // 2. WiFi (STA) — la radio es el C6 por esp-hosted; WiFi.mode() lo inicializa.
    if (!WiFi.mode(WIFI_STA)) {
        log_e("[OTA] WiFi.mode(STA) falló: el C6 no responde");
        _status("WiFi: el C6 no responde.");
        return;
    }
    log_i("[OTA] Conectando a %s...", ssid);   // solo SSID: nunca clave WiFi ni otaPass en el log
    WiFi.begin(ssid, pass);

    uint32_t t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < OTA_WIFI_TIMEOUT_MS) {
        delay(500);
        Serial.print(".");
    }
    Serial.println("");

    if (WiFi.status() != WL_CONNECTED) {
        log_e("[OTA] WiFi failed after %d s", OTA_WIFI_TIMEOUT_MS / 1000);
        _status("WiFi: no conectado.");
        return;
    }

    log_i("[OTA] Connected to %s", ssid);
    log_i("[OTA] IP address: %s", WiFi.localIP().toString().c_str());

    // 3. Servidor + ElegantOTA (síncrono, literal al ejemplo, como el S2)
    server.on("/", []() {
        server.sendHeader("Location", "/update");
        server.send(302);
    });

    ElegantOTA.begin(&server, otaPass[0] ? "ota" : "", otaPass);   // Basic Auth solo si hay otaPass en NVS
    ElegantOTA.onStart(onOTAStart);
    ElegantOTA.onProgress(onOTAProgress);
    ElegantOTA.onEnd(onOTAEnd);

    server.begin();
    log_i("[OTA] HTTP server started%s", otaPass[0] ? " (con Basic Auth)" : " (SIN autenticación)");
    _otaActive = true;

    // 4. Pantalla OTA
    uint8_t lastOctet = WiFi.localIP()[3];
    char octetStr[4];
    snprintf(octetStr, sizeof(octetStr), "%u", lastOctet);
    _buildScreen(octetStr, WiFi.localIP().toString().c_str());
    s_lvLast = millis();
    lvPump(true);

    // 5. Bucle bloqueante (S2: handleClient + ElegantOTA.loop). Aquí además LVGL.
    //    delay(1): cede la CPU al idle task (sin él el WDT de Core1 podría saltar).
    while (true) {
        server.handleClient();
        ElegantOTA.loop();
        lvPump();
        delay(1);
    }
}

// ─────────────────────────────────────────────────────────────────────────────────────────
void OtaManager::disable() {
    log_i("[OTA] disable() — desconectando WiFi");
    _otaActive = false;
    WiFi.disconnect(true);
    if (_cbStatus) _cbStatus("WiFi apagado.");
}

bool OtaManager::isConnected() const {
    return WiFi.status() == WL_CONNECTED;
}

bool OtaManager::hasCredentials() const {
    char ssid[8];
    return wifiStoreLoad(ssid, sizeof(ssid), nullptr, 0);
}

bool OtaManager::_loadCredentials(char* ssid, size_t ssidSize, char* pass, size_t passSize,
                                  char* otaPass, size_t otaPassSize) {
    bool ok = wifiStoreLoad(ssid, ssidSize, pass, passSize);
    wifiStoreOtaPass(otaPass, otaPassSize);   // opcional: sin clave → sin autenticación
    return ok;
}

void OtaManager::_status(const char* msg) {
    log_i("[OTA] %s", msg);
    if (_cbStatus) _cbStatus(msg);
}

// ─────────────────────────────────────────────────────────────────────────────────────────
// Equivalente a _satWiFiOta() del S2 (main.cpp L57-75): cerrar UI → pantalla a 0 →
// LEDs fuera → flag NVS → log → reinicio. Sin confirmación.
void otaRequestReboot() {
    uiWifiCfgHide();               // el S2 hacía satMenu->close()
    displaySetBrightness(0);
    neotrellisAllOff();            // el seesaw conserva el color tras reiniciar el ESP
    wifiStoreSetOtaMode(true);
    Serial.println("[OTA] Guardado otaMode=1, reiniciando en OTA-only...");
    Serial.flush();
    delay(100);
    ESP.restart();
}
