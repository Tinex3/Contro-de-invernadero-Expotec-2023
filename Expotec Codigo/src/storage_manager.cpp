#include "storage_manager.h"
#include "error_codes.h"
#include <Preferences.h>

// =============================================================
// Implementación del almacenamiento persistente (NVS)
// =============================================================

static Preferences prefs;
static const char* NVS_NAMESPACE = "greenhouse";

void StorageManager::init() {
    if (!prefs.begin(NVS_NAMESPACE, false)) {
        ErrorManager::logError(ERR_NVS_READ, "NVS init fallido");
    }
    Serial.println("[STORAGE] NVS inicializado");
}

void StorageManager::loadDefaults(GreenhouseConfig& config) {
    memset(&config, 0, sizeof(config));
    strlcpy(config.wifiSSID, "", sizeof(config.wifiSSID));
    strlcpy(config.wifiPassword, "", sizeof(config.wifiPassword));
    config.sensorReadIntervalMs     = DEFAULT_SENSOR_INTERVAL_MS;
    config.actuatorDefaultDurationMs = DEFAULT_ACTUATOR_DURATION_MS;
    config.tempHighThreshold        = DEFAULT_TEMP_HIGH;
    config.tempLowThreshold         = DEFAULT_TEMP_LOW;
    config.humidityLowThreshold     = DEFAULT_HUMIDITY_LOW;
    config.soilMoistureThreshold    = DEFAULT_SOIL_THRESHOLD;
    config.autoMode                 = DEFAULT_AUTO_MODE;
}

bool StorageManager::loadConfig(GreenhouseConfig& config) {
    loadDefaults(config);

    if (!prefs.isKey("configured")) {
        Serial.println("[STORAGE] Sin config guardada, usando defaults");
        return false;
    }

    prefs.getString("ssid", config.wifiSSID, sizeof(config.wifiSSID));
    prefs.getString("pass", config.wifiPassword, sizeof(config.wifiPassword));
    config.sensorReadIntervalMs      = prefs.getUInt("sensorInt", DEFAULT_SENSOR_INTERVAL_MS);
    config.actuatorDefaultDurationMs = prefs.getUInt("actDur", DEFAULT_ACTUATOR_DURATION_MS);
    config.tempHighThreshold         = prefs.getFloat("tempHigh", DEFAULT_TEMP_HIGH);
    config.tempLowThreshold          = prefs.getFloat("tempLow", DEFAULT_TEMP_LOW);
    config.humidityLowThreshold      = prefs.getFloat("humLow", DEFAULT_HUMIDITY_LOW);
    config.soilMoistureThreshold     = prefs.getFloat("soilTh", DEFAULT_SOIL_THRESHOLD);
    config.autoMode                  = prefs.getBool("autoMode", DEFAULT_AUTO_MODE);

    Serial.printf("[STORAGE] Config cargada - SSID: %s, AutoMode: %s\n",
                  config.wifiSSID, config.autoMode ? "ON" : "OFF");
    return true;
}

bool StorageManager::saveConfig(const GreenhouseConfig& config) {
    bool ok = true;
    ok &= prefs.putString("ssid", config.wifiSSID) > 0 || strlen(config.wifiSSID) == 0;
    ok &= prefs.putString("pass", config.wifiPassword) > 0 || strlen(config.wifiPassword) == 0;
    ok &= prefs.putUInt("sensorInt", config.sensorReadIntervalMs) > 0;
    ok &= prefs.putUInt("actDur", config.actuatorDefaultDurationMs) > 0;
    ok &= prefs.putFloat("tempHigh", config.tempHighThreshold) > 0;
    ok &= prefs.putFloat("tempLow", config.tempLowThreshold) > 0;
    ok &= prefs.putFloat("humLow", config.humidityLowThreshold) > 0;
    ok &= prefs.putFloat("soilTh", config.soilMoistureThreshold) > 0;
    ok &= prefs.putBool("autoMode", config.autoMode) > 0;
    ok &= prefs.putBool("configured", true) > 0;

    if (!ok) {
        ErrorManager::logError(ERR_NVS_WRITE, "Error guardando config");
    } else {
        Serial.println("[STORAGE] Config guardada OK");
    }
    return ok;
}

bool StorageManager::saveWiFiCredentials(const char* ssid, const char* password) {
    bool ok = true;
    ok &= prefs.putString("ssid", ssid) > 0;
    ok &= prefs.putString("pass", password) > 0;
    ok &= prefs.putBool("configured", true) > 0;
    if (!ok) ErrorManager::logError(ERR_NVS_WRITE, "Error guardando WiFi");
    return ok;
}

bool StorageManager::saveThresholds(const GreenhouseConfig& config) {
    bool ok = true;
    ok &= prefs.putFloat("tempHigh", config.tempHighThreshold) > 0;
    ok &= prefs.putFloat("tempLow", config.tempLowThreshold) > 0;
    ok &= prefs.putFloat("humLow", config.humidityLowThreshold) > 0;
    ok &= prefs.putFloat("soilTh", config.soilMoistureThreshold) > 0;
    if (!ok) ErrorManager::logError(ERR_NVS_WRITE, "Error guardando umbrales");
    return ok;
}

bool StorageManager::saveIntervals(const GreenhouseConfig& config) {
    bool ok = true;
    ok &= prefs.putUInt("sensorInt", config.sensorReadIntervalMs) > 0;
    ok &= prefs.putUInt("actDur", config.actuatorDefaultDurationMs) > 0;
    if (!ok) ErrorManager::logError(ERR_NVS_WRITE, "Error guardando intervalos");
    return ok;
}

bool StorageManager::saveAutoMode(bool enabled) {
    bool ok = prefs.putBool("autoMode", enabled) > 0;
    if (!ok) ErrorManager::logError(ERR_NVS_WRITE, "Error guardando autoMode");
    return ok;
}
