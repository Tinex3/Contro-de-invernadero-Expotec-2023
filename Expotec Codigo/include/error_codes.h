#pragma once

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

// =============================================================
// Sistema de códigos de error
// =============================================================

enum ErrorCode : uint8_t {
    ERR_NONE            = 0x00,
    ERR_DHT_READ        = 0x01,  // Fallo lectura DHT11
    ERR_LM35_RANGE      = 0x02,  // LM35 fuera de rango
    ERR_SOIL_READ       = 0x03,  // Fallo lectura humedad tierra
    ERR_WIFI_CONN       = 0x04,  // Sin conexión WiFi
    ERR_WIFI_LOST       = 0x05,  // Conexión WiFi perdida
    ERR_NVS_READ        = 0x06,  // Fallo lectura NVS
    ERR_NVS_WRITE       = 0x07,  // Fallo escritura NVS
    ERR_ACTUATOR_STUCK  = 0x08,  // Actuador no responde
    ERR_QUEUE_FULL      = 0x09,  // Cola de comandos llena
    ERR_MUTEX_TIMEOUT   = 0x0A,  // Timeout esperando mutex
    ERR_JSON_PARSE      = 0x0B,  // Error parseando JSON
    ERR_INVALID_CMD     = 0x0C,  // Comando inválido
    ERR_SENSOR_INIT     = 0x0D,  // Fallo inicialización sensor
    ERR_TASK_CREATE     = 0x0E,  // Fallo creación de tarea
    ERR_COUNT                    // Cantidad total de errores
};

#define MAX_ERROR_LOG 32

struct ErrorEntry {
    ErrorCode code;
    uint32_t  timestamp;     // millis() cuando ocurrió
    char      message[48];
};

class ErrorManager {
public:
    static void init();
    static void logError(ErrorCode code, const char* msg = nullptr);
    static void clearErrors();
    static uint16_t getActiveFlags();
    static const ErrorEntry* getLog(uint8_t& count);
    static const char* codeToString(ErrorCode code);
    static bool hasError(ErrorCode code);

private:
    static ErrorEntry  _log[MAX_ERROR_LOG];
    static uint8_t     _logHead;
    static uint8_t     _logCount;
    static uint16_t    _activeFlags;
    static SemaphoreHandle_t _mutex;
};
