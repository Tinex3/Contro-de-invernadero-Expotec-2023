#pragma once

#include <Arduino.h>
#include "greenhouse_types.h"

// =============================================================
// Gestor de WiFi - Conexión STA con fallback a AP
// =============================================================

namespace WiFiManager {
    void init(const GreenhouseConfig& config);
    void taskFunction(void* param);

    bool isConnected();
    String getIP();
    String getSSID();
    int getRSSI();
    bool isAPMode();

    // Reconectar con nuevas credenciales
    void setCredentials(const char* ssid, const char* password);
}
