#pragma once

#include <Arduino.h>

// =============================================================
// Tipos y estructuras compartidas del invernadero
// =============================================================

// --- Datos de sensores ---
struct SensorData {
    float temperatureLM35;    // °C desde LM35
    float temperatureDHT;     // °C desde DHT11
    float humidity;           // % humedad relativa (DHT11)
    float soilMoisture;       // % humedad de tierra
    uint32_t timestamp;       // millis() de la lectura
    bool valid;               // true si la lectura fue exitosa
};

// --- Estado de actuadores ---
struct ActuatorState {
    bool pumpActive;
    bool fan1Active;
    bool fan2Active;
    uint32_t pumpEndTime;
    uint32_t fan1EndTime;
    uint32_t fan2EndTime;
};

// --- Comando para actuadores (enviado via queue) ---
struct ActuatorCommand {
    enum Target : uint8_t {
        PUMP = 0,
        FAN1,
        FAN2,
        ALL,
        STOP_ALL
    };
    Target   target;
    uint32_t durationMs;    // 0 = usar duración por defecto
};

// --- Configuración persistente ---
struct GreenhouseConfig {
    // WiFi
    char wifiSSID[33];
    char wifiPassword[65];

    // Intervalos
    uint32_t sensorReadIntervalMs;      // Intervalo lectura sensores
    uint32_t actuatorDefaultDurationMs;  // Duración por defecto actuadores

    // Umbrales para modo automático
    float tempHighThreshold;      // °C - activar ventiladores
    float tempLowThreshold;       // °C - alerta temperatura baja
    float humidityLowThreshold;   // % - alerta humedad baja
    float soilMoistureThreshold;  // % - activar bomba

    // Modos
    bool autoMode;  // Control automático por umbrales
};

// --- Historial circular de lecturas ---
#define SENSOR_HISTORY_SIZE 120  // ~1 minuto a 500ms

struct SensorHistory {
    SensorData buffer[SENSOR_HISTORY_SIZE];
    uint16_t head;
    uint16_t count;
};

// --- Valores por defecto ---
#define DEFAULT_SENSOR_INTERVAL_MS       500
#define DEFAULT_ACTUATOR_DURATION_MS     5000
#define DEFAULT_TEMP_HIGH                35.0f
#define DEFAULT_TEMP_LOW                 10.0f
#define DEFAULT_HUMIDITY_LOW             40.0f
#define DEFAULT_SOIL_THRESHOLD           30.0f
#define DEFAULT_AUTO_MODE                false

// --- FreeRTOS config ---
#define STACK_SENSOR        4096
#define STACK_ACTUATOR      3072
#define STACK_API           8192
#define STACK_WIFI          4096

#define PRIORITY_ACTUATOR   3
#define PRIORITY_SENSOR     2
#define PRIORITY_API        2
#define PRIORITY_WIFI       1

#define ACTUATOR_QUEUE_SIZE 10
#define MUTEX_TIMEOUT_MS    100

// --- Constantes de calibración ADC ESP32 ---
#define ADC_RESOLUTION      4095.0f
#define ADC_VREF            3.3f
#define LM35_MV_PER_C       10.0f   // 10mV por °C
