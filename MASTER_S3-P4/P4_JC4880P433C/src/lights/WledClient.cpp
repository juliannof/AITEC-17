// lights/WledClient.cpp — Cliente WLED por WiFi (AITEC 2026-10-12 13:50)
// FASE 1 (diagnóstico) + credenciales por pantalla. Sin dependencias externas:
// el JSON de WLED se lee con strstr() porque "on", "bri" y "ps" son los
// primeros campos de /json/state.
//
// Credenciales: primero NVS (introducidas desde la pantalla, UIWifiCfg); si no
// hay, src/secrets.h como respaldo. Si no hay ninguna la tarea espera, y en
// cuanto se guardan (wledCredentialsChanged()) conecta sin reiniciar.
#include "WledClient.h"
#include "../config.h"
#include "../nvs/WifiStore.h"
#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <string.h>
#include <stdlib.h>

#if __has_include("../secrets.h")
#include "../secrets.h"
#else
#define WIFI_SSID "TU_SSID"
#define WIFI_PASS "TU_PASSWORD"
#endif

static WledState      s_state[WLED_DEV_COUNT];
static const char* const kDevIp[WLED_DEV_COUNT]   = { WLED_IP_MAIN, WLED_IP_WS };
static const char* const kDevName[WLED_DEV_COUNT] = { "191 principal", "195 workstation" };

// Órdenes pendientes de brillo (2026-10-12 15:26): -1 = nada; 0 = apagar; 1..255 = encender a ese valor.
static volatile int16_t  s_cmdBri[WLED_DEV_COUNT] = { -1, -1 };
static uint32_t          s_cmdLast[WLED_DEV_COUNT] = { 0, 0 };

void wledSetBrightness(WledDev dev, uint8_t bri) {
    if (dev >= WLED_DEV_COUNT) return;
    wledWifiRequest();
    // UI optimista (2026-10-12 16:24): el estado en caché pasa al valor pedido YA, sin esperar a que el
    // POST llegue al WLED. Así la pantalla no vuelve al valor anterior mientras se envía
    // (WiFi conectando, 120 ms entre órdenes, latencia del 195...) y no se aprecia lag.
    WledState& st = s_state[dev];
    st.valid = true;
    st.on    = (bri > 0);
    if (bri > 0) st.bri = bri;
    s_cmdBri[dev] = (int16_t)bri;
}

// Presets (2026-10-12 16:04)
static WledPreset        s_pres[WLED_DEV_COUNT][WLED_PRESET_MAX];
static int               s_presCount[WLED_DEV_COUNT] = { 0, 0 };
static volatile uint32_t s_presSeq[WLED_DEV_COUNT]   = { 0, 0 };
static volatile bool     s_presReq[WLED_DEV_COUNT]   = { false, false };
static bool              s_presLoaded[WLED_DEV_COUNT] = { false, false };
static volatile int16_t  s_cmdPs[WLED_DEV_COUNT]     = { -1, -1 };
static SemaphoreHandle_t s_presMux = NULL;

void     wledPresetsRequest(WledDev dev) { if (dev < WLED_DEV_COUNT) { s_presReq[dev] = true; wledWifiRequest(); } }
uint32_t wledPresetsSeq(WledDev dev)     { return dev < WLED_DEV_COUNT ? s_presSeq[dev] : 0; }
void     wledApplyPreset(WledDev dev, uint8_t id) { if (dev < WLED_DEV_COUNT) { s_cmdPs[dev] = (int16_t)id; wledWifiRequest(); } }

int wledPresetsGet(WledDev dev, WledPreset* out, int maxN) {
    if (dev >= WLED_DEV_COUNT || !out || maxN <= 0) return 0;
    int n = 0;
    if (s_presMux && xSemaphoreTake(s_presMux, pdMS_TO_TICKS(100)) == pdTRUE) {
        n = (s_presCount[dev] < maxN) ? s_presCount[dev] : maxN;
        memcpy(out, s_pres[dev], sizeof(WledPreset) * (size_t)n);
        xSemaphoreGive(s_presMux);
    }
    return n;
}

// WiFi bajo demanda (2026-10-12 16:13)
static volatile uint32_t s_lastNeeded = 0;
static volatile bool     s_hasDemand  = false;

void wledWifiRequest() {
    s_lastNeeded = millis();
    s_hasDemand  = true;
}

static bool wifiWanted() {
#if WLED_WIFI_ON_DEMAND
    return s_hasDemand && (millis() - s_lastNeeded) < WLED_WIFI_IDLE_MS;
#else
    return true;
#endif
}

// Reposo (2026-10-12 16:52)
static volatile bool s_sleepWanted  = false;   // lo que pide el ExPressif
static bool          s_sleepApplied = false;   // lo que ya se envió a las luces
static bool          s_savedOn[WLED_DEV_COUNT];
static uint8_t       s_savedBri[WLED_DEV_COUNT];

void wledLightsSleep(bool sleeping) {
    s_sleepWanted = sleeping;
    // Conecta solo si hay algo que hacer: apagar al dormir, o reponer lo que se apagó. Despertar sin
    // haber apagado nada (p. ej. reposo automático con WLED_SLEEP_LIGHTS_AUTO=0) NO levanta el WiFi.
    if (sleeping || s_sleepApplied) wledWifiRequest();
}

static volatile WledWifiState s_wifiState   = WLED_WIFI_NOCREDS;
static volatile bool          s_credsChanged = false;
static char                   s_ssid[WIFI_SSID_MAX + 1];
static char                   s_pass[WIFI_PASS_MAX + 1];

// Barrido de redes (2026-10-12 13:58)
static volatile bool     s_scanReq  = false;
static volatile bool     s_scanBusy = false;
static volatile uint32_t s_scanSeq  = 0;
static volatile int      s_scanErr  = 0;
static WledNet           s_nets[WLED_SCAN_MAX];
static int               s_netCount = 0;
static SemaphoreHandle_t s_netMux   = NULL;

void     wledScanRequest() { s_scanReq = true; wledWifiRequest(); }
bool     wledScanBusy()    { return s_scanBusy || s_scanReq; }
uint32_t wledScanSeq()     { return s_scanSeq; }
int      wledScanError()   { return s_scanErr; }

int wledScanGet(WledNet* out, int maxN) {
    if (!out || maxN <= 0) return 0;
    int n = 0;
    if (s_netMux && xSemaphoreTake(s_netMux, pdMS_TO_TICKS(100)) == pdTRUE) {
        n = (s_netCount < maxN) ? s_netCount : maxN;
        memcpy(out, s_nets, sizeof(WledNet) * (size_t)n);
        xSemaphoreGive(s_netMux);
    }
    return n;
}

bool wledWifiConnected() { return WiFi.status() == WL_CONNECTED; }
WledWifiState wledWifiState() { return s_wifiState; }
void wledCredentialsChanged() { s_credsChanged = true; }

void wledWifiIp(char* buf, unsigned size) {
    if (!buf || !size) return;
    buf[0] = '\0';
    if (WiFi.status() == WL_CONNECTED) strlcpy(buf, WiFi.localIP().toString().c_str(), size);
}

bool wledGetCached(WledDev dev, WledState& out) {
    if (dev >= WLED_DEV_COUNT) return false;
    out = s_state[dev];
    return out.valid;
}

// NVS primero; secrets.h como respaldo (descartando el placeholder).
static bool loadCreds() {
    if (wifiStoreLoad(s_ssid, sizeof(s_ssid), s_pass, sizeof(s_pass))) return true;
    if (strcmp(WIFI_SSID, "TU_SSID") != 0) {
        strlcpy(s_ssid, WIFI_SSID, sizeof(s_ssid));
        strlcpy(s_pass, WIFI_PASS, sizeof(s_pass));
        return true;
    }
    s_ssid[0] = s_pass[0] = '\0';
    return false;
}

// GET /json/state y extrae on/bri/ps. Una petición, timeout corto, sin reintentos.
static bool fetchState(WledDev dev) {
    char url[48];
    snprintf(url, sizeof(url), "http://%s/json/state", kDevIp[dev]);

    HTTPClient http;
    http.setConnectTimeout(WLED_HTTP_TIMEOUT_MS);
    http.setTimeout(WLED_HTTP_TIMEOUT_MS);
    if (!http.begin(url)) { log_w("[WLED] %s: begin() falló", kDevName[dev]); return false; }

    int code = http.GET();
    if (code != 200) {
        log_w("[WLED] %s: HTTP %d (%s)", kDevName[dev], code, HTTPClient::errorToString(code).c_str());
        http.end();
        return false;
    }
    String body = http.getString();
    http.end();

    const char* s = body.c_str();
    const char* pOn  = strstr(s, "\"on\":");
    const char* pBri = strstr(s, "\"bri\":");
    const char* pPs  = strstr(s, "\"ps\":");
    if (!pOn || !pBri) { log_w("[WLED] %s: JSON inesperado", kDevName[dev]); return false; }

    WledState& st = s_state[dev];
    st.on    = (pOn[5] == 't');
    st.bri   = (uint8_t)atoi(pBri + 6);
    st.ps    = pPs ? (int16_t)atoi(pPs + 5) : (int16_t)-1;
    st.valid = true;
    return true;
}

// POST /json/state con on/bri (2026-10-12 15:26). "tt":1 = transición de 100 ms para que el
// arrastre del slider se vea ágil. El S2 (195) tiene poca RAM: cuerpo mínimo.
static bool sendBrightness(WledDev dev, uint8_t bri, uint8_t tt = 1) {
    char url[48];
    char body[48];
    snprintf(url, sizeof(url), "http://%s/json/state", kDevIp[dev]);
    if (bri == 0) snprintf(body, sizeof(body), "{\"on\":false,\"tt\":%u}", (unsigned)tt);
    else          snprintf(body, sizeof(body), "{\"on\":true,\"bri\":%u,\"tt\":%u}", (unsigned)bri, (unsigned)tt);

    HTTPClient http;
    http.setConnectTimeout(WLED_HTTP_TIMEOUT_MS);
    http.setTimeout(WLED_HTTP_TIMEOUT_MS);
    if (!http.begin(url)) { log_w("[WLED] %s: begin() falló", kDevName[dev]); return false; }
    http.addHeader("Content-Type", "application/json");
    int code = http.POST((uint8_t*)body, strlen(body));
    http.end();
    if (code != 200) {
        log_w("[WLED] %s: POST brillo HTTP %d (%s)", kDevName[dev], code, HTTPClient::errorToString(code).c_str());
        return false;
    }
    WledState& st = s_state[dev];          // estado optimista, el próximo poll lo confirma
    st.valid = true;
    st.on    = (bri > 0);
    if (bri > 0) st.bri = bri;
    log_i("[WLED] %s brillo -> %u", kDevName[dev], (unsigned)bri);
    return true;
}

// GET /presets.json con filtro de ArduinoJson (2026-10-12 16:04): solo se guarda el nombre
// ("n") y si es playlist; el fichero del 191 pesa ~37 KB y el 195 es un S2 con poca
// RAM, así que NO se carga entero. Ojo: "n" también aparece en los segmentos, el
// filtro solo conserva el "n" de primer nivel de cada preset.
static bool fetchPresets(WledDev dev) {
    char url[48];
    snprintf(url, sizeof(url), "http://%s/presets.json", kDevIp[dev]);

    HTTPClient http;
    http.setConnectTimeout(WLED_HTTP_TIMEOUT_MS);
    http.setTimeout(WLED_PRESETS_TIMEOUT_MS);
    if (!http.begin(url)) { log_w("[WLED] %s: presets begin() falló", kDevName[dev]); return false; }
    int code = http.GET();
    if (code != 200) {
        log_w("[WLED] %s: presets HTTP %d (%s)", kDevName[dev], code, HTTPClient::errorToString(code).c_str());
        http.end();
        return false;
    }

    JsonDocument filter;
    filter["*"]["n"] = true;
    filter["*"]["playlist"]["ps"] = true;
    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, http.getStream(), DeserializationOption::Filter(filter));
    http.end();
    if (err) {
        log_w("[WLED] %s: presets JSON inválido (%s)", kDevName[dev], err.c_str());
        return false;
    }

    WledPreset tmp[WLED_PRESET_MAX];
    int cnt = 0;
    for (JsonPair kv : doc.as<JsonObject>()) {
        int id = atoi(kv.key().c_str());
        if (id <= 0 || id > 250 || cnt >= WLED_PRESET_MAX) continue;   // el "0" es un hueco de WLED
        JsonObject o = kv.value().as<JsonObject>();
        WledPreset& p = tmp[cnt++];
        p.id       = (uint8_t)id;
        p.playlist = o["playlist"].is<JsonObject>();
        const char* n = o["n"] | "";
        if (n[0]) strlcpy(p.name, n, sizeof(p.name));
        else      snprintf(p.name, sizeof(p.name), "Preset %d", id);
    }
    for (int a = 1; a < cnt; a++) {                       // ordenar por id (inserción)
        WledPreset key = tmp[a];
        int b = a - 1;
        while (b >= 0 && tmp[b].id > key.id) { tmp[b + 1] = tmp[b]; b--; }
        tmp[b + 1] = key;
    }

    if (s_presMux && xSemaphoreTake(s_presMux, portMAX_DELAY) == pdTRUE) {
        memcpy(s_pres[dev], tmp, sizeof(WledPreset) * (size_t)cnt);
        s_presCount[dev] = cnt;
        xSemaphoreGive(s_presMux);
    }
    s_presSeq[dev]++;
    log_i("[WLED] %s: %d preset(s)", kDevName[dev], cnt);
    return true;
}

// POST {"ps":N} y relectura inmediata del estado (el preset trae su propio brillo).
static bool sendPreset(WledDev dev, uint8_t id) {
    char url[48];
    char body[24];
    snprintf(url, sizeof(url), "http://%s/json/state", kDevIp[dev]);
    snprintf(body, sizeof(body), "{\"ps\":%u}", (unsigned)id);

    HTTPClient http;
    http.setConnectTimeout(WLED_HTTP_TIMEOUT_MS);
    http.setTimeout(WLED_HTTP_TIMEOUT_MS);
    if (!http.begin(url)) { log_w("[WLED] %s: begin() falló", kDevName[dev]); return false; }
    http.addHeader("Content-Type", "application/json");
    int code = http.POST((uint8_t*)body, strlen(body));
    http.end();
    if (code != 200) {
        log_w("[WLED] %s: POST preset HTTP %d (%s)", kDevName[dev], code, HTTPClient::errorToString(code).c_str());
        return false;
    }
    log_i("[WLED] %s preset -> %u", kDevName[dev], (unsigned)id);
    fetchState(dev);                                       // refleja brillo/estado reales en el slider
    return true;
}

// Envía las órdenes pendientes (una por dispositivo, la más reciente).
static void flushCommands() {
    for (int d = 0; d < WLED_DEV_COUNT; d++) {
        if ((millis() - s_cmdLast[d]) < WLED_CMD_MIN_MS) continue;
        int16_t ps = s_cmdPs[d];                     // preset (2026-10-12 16:04): tiene prioridad sobre el brillo
        if (ps >= 0) {
            s_cmdLast[d] = millis();
            sendPreset((WledDev)d, (uint8_t)ps);
            if (s_cmdPs[d] == ps) s_cmdPs[d] = -1;
            continue;
        }
        int16_t v = s_cmdBri[d];
        if (v < 0) continue;
        s_cmdLast[d] = millis();
        sendBrightness((WledDev)d, (uint8_t)v);
        if (s_cmdBri[d] == v) s_cmdBri[d] = -1;   // si la UI escribió otro valor mientras tanto, se conserva
    }
}

// Espera hasta ms, en pasos de 250 ms, abortando si cambian las credenciales.
static void waitInterruptible(uint32_t ms) {
    uint32_t t0 = millis();
    while ((millis() - t0) < ms && !s_credsChanged) vTaskDelay(pdMS_TO_TICKS(250));
}

// Barrido bloqueante (~2-5 s) dentro de la tarea WLED. Deduplica por SSID
// (se queda con la más fuerte), descarta redes ocultas y ordena por RSSI.
static void doScan(bool& wifiStarted) {
    s_scanBusy = true;
    s_scanErr  = 0;
    int n = 0;

    if (!wifiStarted) {
        // Inicializa esp-hosted (C6) también sin credenciales. Si falla, el
        // barrido es imposible y queremos saberlo (antes se tomaba por "0 redes").
        if (!WiFi.mode(WIFI_STA)) {
            log_e("[WLED] WiFi.mode(STA) falló: el C6 no responde (¿firmware esp-hosted? ¿pines SDIO?)");
            s_scanErr = -1;
            n = -1;
        } else {
            WiFi.setAutoReconnect(true);
            wifiStarted = true;
        }
    }

    if (s_scanErr == 0) {
        // (2026-10-12 14:56) Un barrido FALLA (esp_wifi_scan_start → ESP_ERR_WIFI_STATE, -2) si la
        // STA está asociando o reintentando (setAutoReconnect + clave errónea / red
        // fuera de alcance: el C6 reintenta en bucle). Se corta la conexión en curso
        // y el auto-reintento antes de barrer; la tarea reconecta al terminar.
        wl_status_t st = WiFi.status();
        log_i("[WLED] barriendo redes (estado WiFi=%d)...", (int)st);
        if (st != WL_CONNECTED) {
            WiFi.setAutoReconnect(false);
            WiFi.disconnect();
            vTaskDelay(pdMS_TO_TICKS(400));
        }

        // Asíncrono + espera propia: la librería bloqueante espera hasta 60 s.
        // Un reintento si el primer lanzamiento falla.
        for (int attempt = 0; attempt < 2; attempt++) {
            WiFi.scanDelete();
            n = WiFi.scanNetworks(true, false);
            uint32_t t0 = millis();
            while (n == WIFI_SCAN_RUNNING && (millis() - t0) < WLED_SCAN_TIMEOUT_MS) {
                vTaskDelay(pdMS_TO_TICKS(100));
                n = WiFi.scanComplete();
            }
            if (n != WIFI_SCAN_FAILED) break;
            log_w("[WLED] barrido: no se lanzó (intento %d), reintentando", attempt + 1);
            WiFi.disconnect();
            vTaskDelay(pdMS_TO_TICKS(500));
        }
        WiFi.setAutoReconnect(true);
        if (n == WIFI_SCAN_RUNNING) {
            log_e("[WLED] barrido: timeout a los %u ms (el C6 no devuelve el fin de barrido)", (unsigned)WLED_SCAN_TIMEOUT_MS);
            s_scanErr = -3;
        } else if (n < 0) {
            log_e("[WLED] barrido falló (código %d): el C6 no lanzó el escaneo", n);
            s_scanErr = -2;
        }
    }

    WledNet tmp[WLED_SCAN_MAX];
    int cnt = 0;
    for (int i = 0; i < n; i++) {
        String ss = WiFi.SSID(i);
        if (ss.length() == 0 || ss.length() > WIFI_SSID_MAX) continue;
        int8_t rssi = (int8_t)WiFi.RSSI(i);
        bool secure = (WiFi.encryptionType(i) != WIFI_AUTH_OPEN);
        int dup = -1;
        for (int k = 0; k < cnt; k++) if (ss.equals(tmp[k].ssid)) { dup = k; break; }
        if (dup >= 0) {
            if (rssi > tmp[dup].rssi) tmp[dup].rssi = rssi;
        } else if (cnt < WLED_SCAN_MAX) {
            strlcpy(tmp[cnt].ssid, ss.c_str(), sizeof(tmp[cnt].ssid));
            tmp[cnt].rssi   = rssi;
            tmp[cnt].secure = secure;
            cnt++;
        }
    }
    WiFi.scanDelete();
    for (int a2 = 1; a2 < cnt; a2++) {                // inserción: más fuerte primero
        WledNet key = tmp[a2];
        int b2 = a2 - 1;
        while (b2 >= 0 && tmp[b2].rssi < key.rssi) { tmp[b2 + 1] = tmp[b2]; b2--; }
        tmp[b2 + 1] = key;
    }

    if (s_netMux && xSemaphoreTake(s_netMux, portMAX_DELAY) == pdTRUE) {
        memcpy(s_nets, tmp, sizeof(WledNet) * (size_t)cnt);
        s_netCount = cnt;
        xSemaphoreGive(s_netMux);
    }
    log_i("[WLED] barrido: %d red(es) vistas por el C6, %d válidas (err=%d)", n < 0 ? 0 : n, cnt, (int)s_scanErr);
    s_scanSeq++;
    s_scanBusy = false;
}

static void wledTask(void*) {
    vTaskDelay(pdMS_TO_TICKS(WLED_START_DELAY_MS));

    bool     wifiStarted = false;
    uint32_t lastPoll    = 0;
    bool     polledOnce  = false;
    bool     credsLoaded = false;   // credenciales en caché: el bucle va a 50 ms, no leer NVS en cada vuelta
    bool     haveCreds   = false;

    for (;;) {
        if (s_scanReq) {                            // barrido pedido desde la pantalla WiFi
            s_scanReq = false;
            doScan(wifiStarted);
        }
        if (s_credsChanged) {                       // credenciales nuevas: reconectar limpio
            s_credsChanged = false;
            if (wifiStarted) WiFi.disconnect();
            polledOnce = false;
            credsLoaded = false;
        }

        // WiFi bajo demanda (2026-10-12 16:13): sin nadie operando las luces, el radio queda
        // DESASOCIADO (sin tráfico ni reintentos). Se reasocia en cuanto hay demanda.
        if (!wifiWanted()) {
            if (wifiStarted && s_wifiState != WLED_WIFI_IDLE) {
                WiFi.setAutoReconnect(false);
                WiFi.disconnect();
                log_i("[WLED] WiFi en reposo (nadie opera las luces)");
            }
            s_wifiState = WLED_WIFI_IDLE;
            polledOnce  = false;
            vTaskDelay(pdMS_TO_TICKS(100));
            continue;
        }

        if (!credsLoaded || !haveCreds) {      // sin credenciales se reintenta cada 500 ms (ver más abajo)
            haveCreds   = loadCreds();
            credsLoaded = true;
        }
        if (!haveCreds) {
            s_wifiState = WLED_WIFI_NOCREDS;
            vTaskDelay(pdMS_TO_TICKS(500));         // espera a que el usuario las introduzca
            continue;
        }

        if (WiFi.status() != WL_CONNECTED) {
            s_wifiState = WLED_WIFI_CONNECTING;
            log_i("[WLED] conectando a '%s' (C6 esp-hosted)...", s_ssid);
            if (!wifiStarted) {
                WiFi.mode(WIFI_STA);                // dispara la inicialización de esp-hosted
                wifiStarted = true;
            }
            WiFi.setAutoReconnect(true);            // tras estar en reposo se había desactivado (2026-10-12 16:13)
            WiFi.begin(s_ssid, s_pass);

            uint32_t t0 = millis();
            while (WiFi.status() != WL_CONNECTED && (millis() - t0) < WLED_WIFI_TIMEOUT_MS && !s_credsChanged && !s_scanReq)
                vTaskDelay(pdMS_TO_TICKS(250));

            if (WiFi.status() != WL_CONNECTED) {
                if (s_scanReq) continue;          // barrido pedido: atenderlo antes de seguir reintentando
                if (!s_credsChanged) {
                    s_wifiState = WLED_WIFI_FAILED;
                    log_e("[WLED] no se pudo asociar a '%s' en %u ms (¿clave? ¿C6 sin firmware esp-hosted?)",
                          s_ssid, (unsigned)WLED_WIFI_TIMEOUT_MS);
                    waitInterruptible(10000);       // reintenta a los 10 s o antes si hay credenciales nuevas
                }
                continue;
            }
            s_wifiState = WLED_WIFI_CONNECTED;
            log_i("[WLED] WiFi conectado, IP=%s RSSI=%d", WiFi.localIP().toString().c_str(), WiFi.RSSI());
            polledOnce = false;
        }

        s_wifiState = WLED_WIFI_CONNECTED;
        for (int d = 0; d < WLED_DEV_COUNT; d++) {  // presets (2026-10-12 16:04): una vez al conectar y bajo demanda
            if (s_presReq[d] || !s_presLoaded[d]) {
                s_presReq[d] = false;
                fetchPresets((WledDev)d);
                s_presLoaded[d] = true;             // no reintentar en bucle si falla: la pantalla de presets pide refresco
                vTaskDelay(pdMS_TO_TICKS(100));
            }
        }
        if (s_sleepWanted != s_sleepApplied) {      // reposo (2026-10-12 16:52): apagar / reponer las luces
            bool want = s_sleepWanted;
            for (int d = 0; d < WLED_DEV_COUNT; d++) {
                if (WiFi.status() != WL_CONNECTED) break;
                if (want) {
                    // Estado REAL en este instante (la caché puede ser antigua: alguien pudo
                    // cambiar la luz desde otro sitio). Solo se repone lo que estaba encendido.
                    s_savedOn[d] = false;
                    if (fetchState((WledDev)d)) {
                        s_savedOn[d]  = s_state[d].on;
                        s_savedBri[d] = s_state[d].bri;
                    }
                    s_cmdBri[d] = -1;                  // órdenes pendientes obsoletas
                    s_cmdPs[d]  = -1;
                    if (s_savedOn[d]) sendBrightness((WledDev)d, 0, WLED_SLEEP_FADE_DS);
                } else if (s_savedOn[d]) {
                    sendBrightness((WledDev)d, s_savedBri[d] ? s_savedBri[d] : 255, WLED_WAKE_FADE_DS);
                    s_savedOn[d] = false;
                }
                vTaskDelay(pdMS_TO_TICKS(100));
            }
            if (WiFi.status() == WL_CONNECTED) {
                s_sleepApplied = want;
                log_i("[WLED] reposo: luces %s", want ? "apagadas" : "repuestas");
            }
        }
        flushCommands();                            // control de brillo (2026-10-12 15:26)
        if (!polledOnce || (millis() - lastPoll) >= WLED_POLL_MS) {
            for (int d = 0; d < WLED_DEV_COUNT; d++) {
                if (WiFi.status() != WL_CONNECTED) break;   // (2026-10-12 15:14) cayó a mitad del bucle: sin 'Host is unreachable'
                if (fetchState((WledDev)d)) {
                    const WledState& st = s_state[d];
                    log_i("[WLED] %s on=%d bri=%u ps=%d", kDevName[d], (int)st.on, (unsigned)st.bri, (int)st.ps);
                } else {
                    s_state[d].valid = false;
                }
                vTaskDelay(pdMS_TO_TICKS(100));     // una petición cada vez: el 195 (S2) tiene poca RAM
            }
            lastPoll   = millis();
            polledOnce = true;
        }
        vTaskDelay(pdMS_TO_TICKS(50));          // 50 ms: las órdenes de slider salen sin esperar 250 ms
    }
}

void wledInit() {
    if (!s_netMux)  s_netMux  = xSemaphoreCreateMutex();
    if (!s_presMux) s_presMux = xSemaphoreCreateMutex();
#if WLED_ENABLE
    xTaskCreatePinnedToCore(wledTask, "WLED", WLED_TASK_STACK, NULL, 1, NULL, 0);
#else
    log_i("[WLED] desactivado (WLED_ENABLE=0)");
#endif
}
