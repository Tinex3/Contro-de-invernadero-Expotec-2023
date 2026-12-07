#pragma once

#include "greenhouse_types.h"

// =============================================================
// Gestor de almacenamiento persistente (NVS/Preferences)
// =============================================================

namespace StorageManager {
    void init();

    // Configuración
    bool saveConfig(const GreenhouseConfig& config);
    bool loadConfig(GreenhouseConfig& config);
    void loadDefaults(GreenhouseConfig& config);

    // Guardar/cargar campos individuales
    bool saveWiFiCredentials(const char* ssid, const char* password);
    bool saveThresholds(const GreenhouseConfig& config);
    bool saveIntervals(const GreenhouseConfig& config);
    bool saveAutoMode(bool enabled);
}
