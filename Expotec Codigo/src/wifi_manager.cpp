#include "wifi_manager.h"
#include "error_codes.h"
#include <WiFi.h>

// =============================================================
// Implementación del gestor de WiFi
// =============================================================

#define WIFI_CONNECT_TIMEOUT_MS  15000
#define WIFI_RECONNECT_DELAY_MS  10000
#define AP_SSID                  "Invernadero-ESP32"
#define AP_PASSWORD              "invernadero123"

static char _ssid[33] = {0};
static char _password[65] = {0};
static bool _apMode = false;
static SemaphoreHandle_t _wifiMutex = nullptr;

void WiFiManager::init(const GreenhouseConfig& config) {
    _wifiMutex = xSemaphoreCreateMutex();
    strlcpy(_ssid, config.wifiSSID, sizeof(_ssid));
    strlcpy(_password, config.wifiPassword, sizeof(_password));

    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    Serial.println("[WIFI] Inicializado");
}

void WiFiManager::taskFunction(void* param) {
    for (;;) {
        if (strlen(_ssid) == 0) {
            // Sin credenciales → modo AP
            if (!_apMode) {
                Serial.println("[WIFI] Sin credenciales, iniciando AP...");
                WiFi.mode(WIFI_AP);
                WiFi.softAP(AP_SSID, AP_PASSWORD);
                _apMode = true;
                Serial.printf("[WIFI] AP activo: %s | IP: %s\n",
                              AP_SSID, WiFi.softAPIP().toString().c_str());
            }
            vTaskDelay(pdMS_TO_TICKS(5000));
            continue;
        }

        if (WiFi.status() != WL_CONNECTED) {
            if (_apMode) {
                WiFi.softAPdisconnect(true);
                WiFi.mode(WIFI_STA);
                _apMode = false;
            }

            Serial.printf("[WIFI] Conectando a '%s'...\n", _ssid);
            WiFi.begin(_ssid, _password);

            uint32_t start = millis();
            while (WiFi.status() != WL_CONNECTED &&
                   (millis() - start) < WIFI_CONNECT_TIMEOUT_MS) {
                vTaskDelay(pdMS_TO_TICKS(500));
                Serial.print(".");
            }
            Serial.println();

            if (WiFi.status() == WL_CONNECTED) {
                Serial.printf("[WIFI] Conectado! IP: %s | RSSI: %d dBm\n",
                              WiFi.localIP().toString().c_str(), WiFi.RSSI());
            } else {
                ErrorManager::logError(ERR_WIFI_CONN,
                    "No se pudo conectar, iniciando AP");

                // Fallback a AP mode
                WiFi.mode(WIFI_AP_STA);
                WiFi.softAP(AP_SSID, AP_PASSWORD);
                _apMode = true;
                Serial.printf("[WIFI] AP fallback activo: %s | IP: %s\n",
                              AP_SSID, WiFi.softAPIP().toString().c_str());
            }
        }

        // Monitorear conexión cada 5 segundos
        vTaskDelay(pdMS_TO_TICKS(5000));

        if (WiFi.status() != WL_CONNECTED && !_apMode && strlen(_ssid) > 0) {
            ErrorManager::logError(ERR_WIFI_LOST);
        }
    }
}

bool WiFiManager::isConnected() {
    return WiFi.status() == WL_CONNECTED;
}

String WiFiManager::getIP() {
    if (_apMode) return WiFi.softAPIP().toString();
    return WiFi.localIP().toString();
}

String WiFiManager::getSSID() {
    if (_apMode) return AP_SSID;
    return WiFi.SSID();
}

int WiFiManager::getRSSI() {
    return WiFi.RSSI();
}

bool WiFiManager::isAPMode() {
    return _apMode;
}

void WiFiManager::setCredentials(const char* ssid, const char* password) {
    if (_wifiMutex && xSemaphoreTake(_wifiMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        strlcpy(_ssid, ssid, sizeof(_ssid));
        strlcpy(_password, password, sizeof(_password));
        xSemaphoreGive(_wifiMutex);
    }
    // Forzar reconexión
    WiFi.disconnect();
    Serial.printf("[WIFI] Nuevas credenciales: '%s'\n", ssid);
}
