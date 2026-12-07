#include "error_codes.h"

// =============================================================
// Implementación del sistema de errores
// =============================================================

ErrorEntry       ErrorManager::_log[MAX_ERROR_LOG];
uint8_t          ErrorManager::_logHead = 0;
uint8_t          ErrorManager::_logCount = 0;
uint16_t         ErrorManager::_activeFlags = 0;
SemaphoreHandle_t ErrorManager::_mutex = nullptr;

void ErrorManager::init() {
    _mutex = xSemaphoreCreateMutex();
    memset(_log, 0, sizeof(_log));
    _logHead = 0;
    _logCount = 0;
    _activeFlags = 0;
}

void ErrorManager::logError(ErrorCode code, const char* msg) {
    if (!_mutex) return;
    if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(50)) == pdTRUE) {
        ErrorEntry& entry = _log[_logHead];
        entry.code = code;
        entry.timestamp = millis();
        if (msg) {
            strncpy(entry.message, msg, sizeof(entry.message) - 1);
            entry.message[sizeof(entry.message) - 1] = '\0';
        } else {
            strncpy(entry.message, codeToString(code), sizeof(entry.message) - 1);
            entry.message[sizeof(entry.message) - 1] = '\0';
        }

        _logHead = (_logHead + 1) % MAX_ERROR_LOG;
        if (_logCount < MAX_ERROR_LOG) _logCount++;

        _activeFlags |= (1 << code);

        xSemaphoreGive(_mutex);

        Serial.printf("[ERROR 0x%02X] %s\n", code, entry.message);
    }
}

void ErrorManager::clearErrors() {
    if (!_mutex) return;
    if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(50)) == pdTRUE) {
        _activeFlags = 0;
        _logCount = 0;
        _logHead = 0;
        memset(_log, 0, sizeof(_log));
        xSemaphoreGive(_mutex);
    }
}

uint16_t ErrorManager::getActiveFlags() {
    uint16_t flags = 0;
    if (_mutex && xSemaphoreTake(_mutex, pdMS_TO_TICKS(50)) == pdTRUE) {
        flags = _activeFlags;
        xSemaphoreGive(_mutex);
    }
    return flags;
}

const ErrorEntry* ErrorManager::getLog(uint8_t& count) {
    count = _logCount;
    return _log;
}

bool ErrorManager::hasError(ErrorCode code) {
    return (_activeFlags & (1 << code)) != 0;
}

const char* ErrorManager::codeToString(ErrorCode code) {
    switch (code) {
        case ERR_NONE:           return "Sin error";
        case ERR_DHT_READ:       return "Fallo lectura DHT11";
        case ERR_LM35_RANGE:     return "LM35 fuera de rango";
        case ERR_SOIL_READ:      return "Fallo lectura humedad tierra";
        case ERR_WIFI_CONN:      return "Sin conexion WiFi";
        case ERR_WIFI_LOST:      return "Conexion WiFi perdida";
        case ERR_NVS_READ:       return "Fallo lectura NVS";
        case ERR_NVS_WRITE:      return "Fallo escritura NVS";
        case ERR_ACTUATOR_STUCK: return "Actuador no responde";
        case ERR_QUEUE_FULL:     return "Cola de comandos llena";
        case ERR_MUTEX_TIMEOUT:  return "Timeout mutex";
        case ERR_JSON_PARSE:     return "Error parseando JSON";
        case ERR_INVALID_CMD:    return "Comando invalido";
        case ERR_SENSOR_INIT:    return "Fallo init sensor";
        case ERR_TASK_CREATE:    return "Fallo creacion tarea";
        default:                 return "Error desconocido";
    }
}
