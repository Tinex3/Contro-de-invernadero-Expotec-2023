#include "sensor_manager.h"
#include "error_codes.h"
#include "pins.h"
#include <DHT.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

// =============================================================
// Implementación del gestor de sensores
// =============================================================

static DHT dht(PIN_DHT, DHT_TYPE);
static SensorData       _latestData;
static SensorHistory    _history;
static SemaphoreHandle_t _dataMutex = nullptr;

// Referencia externa a la config (definida en main.cpp)
extern GreenhouseConfig g_config;

// --- Funciones internas ---

static float readLM35() {
    int raw = analogRead(PIN_LM35);
    // ESP32 ADC 12-bit, atenuación 11dB → 0-3.3V
    float voltage = (raw / ADC_RESOLUTION) * ADC_VREF;
    float tempC = (voltage * 1000.0f) / LM35_MV_PER_C;

    // Validar rango razonable (-10°C a 80°C)
    if (tempC < -10.0f || tempC > 80.0f) {
        ErrorManager::logError(ERR_LM35_RANGE, "LM35 fuera de rango");
        return NAN;
    }
    return tempC;
}

static float readSoilMoisture() {
    int raw = analogRead(PIN_SOIL);

    if (raw < 0) {
        ErrorManager::logError(ERR_SOIL_READ);
        return NAN;
    }

    // Mapear: sensor capacitivo típico
    // Mojado ~1200, Seco ~3500 (ajustar según sensor)
    float moisture = 100.0f - ((raw / ADC_RESOLUTION) * 100.0f);
    moisture = constrain(moisture, 0.0f, 100.0f);
    return moisture;
}

static void pushHistory(const SensorData& data) {
    _history.buffer[_history.head] = data;
    _history.head = (_history.head + 1) % SENSOR_HISTORY_SIZE;
    if (_history.count < SENSOR_HISTORY_SIZE) _history.count++;
}

// --- API pública ---

void SensorManager::init() {
    _dataMutex = xSemaphoreCreateMutex();
    memset(&_latestData, 0, sizeof(_latestData));
    memset(&_history, 0, sizeof(_history));

    dht.begin();

    // Configurar ADC
    analogReadResolution(12);
    analogSetPinAttenuation(PIN_LM35, ADC_11db);
    analogSetPinAttenuation(PIN_SOIL, ADC_11db);

    Serial.println("[SENSOR] Inicializado");
}

void SensorManager::taskFunction(void* param) {
    TickType_t lastWake = xTaskGetTickCount();

    // Esperar 2s para estabilizar sensores
    vTaskDelay(pdMS_TO_TICKS(2000));

    for (;;) {
        SensorData data;
        data.timestamp = millis();
        data.valid = true;

        // Leer DHT11
        float h = dht.readHumidity();
        float t = dht.readTemperature();

        if (isnan(h) || isnan(t)) {
            ErrorManager::logError(ERR_DHT_READ);
            data.humidity = NAN;
            data.temperatureDHT = NAN;
            data.valid = false;
        } else {
            data.humidity = h;
            data.temperatureDHT = t;
        }

        // Leer LM35
        data.temperatureLM35 = readLM35();
        if (isnan(data.temperatureLM35)) {
            data.valid = false;
        }

        // Leer humedad de tierra
        data.soilMoisture = readSoilMoisture();
        if (isnan(data.soilMoisture)) {
            data.valid = false;
        }

        // Actualizar datos compartidos
        if (xSemaphoreTake(_dataMutex, pdMS_TO_TICKS(MUTEX_TIMEOUT_MS)) == pdTRUE) {
            _latestData = data;
            pushHistory(data);
            xSemaphoreGive(_dataMutex);
        } else {
            ErrorManager::logError(ERR_MUTEX_TIMEOUT, "Sensor mutex timeout");
        }

        // Esperar el intervalo configurado
        vTaskDelayUntil(&lastWake, pdMS_TO_TICKS(g_config.sensorReadIntervalMs));
    }
}

SensorData SensorManager::getLatest() {
    SensorData copy;
    memset(&copy, 0, sizeof(copy));
    if (_dataMutex && xSemaphoreTake(_dataMutex, pdMS_TO_TICKS(MUTEX_TIMEOUT_MS)) == pdTRUE) {
        copy = _latestData;
        xSemaphoreGive(_dataMutex);
    }
    return copy;
}

uint16_t SensorManager::getHistory(SensorData* dest, uint16_t maxCount) {
    uint16_t copied = 0;
    if (_dataMutex && xSemaphoreTake(_dataMutex, pdMS_TO_TICKS(MUTEX_TIMEOUT_MS)) == pdTRUE) {
        uint16_t toCopy = min(maxCount, _history.count);
        // Copiar desde el más antiguo al más reciente
        uint16_t start = (_history.head + SENSOR_HISTORY_SIZE - _history.count) % SENSOR_HISTORY_SIZE;
        for (uint16_t i = 0; i < toCopy; i++) {
            dest[i] = _history.buffer[(start + i) % SENSOR_HISTORY_SIZE];
        }
        copied = toCopy;
        xSemaphoreGive(_dataMutex);
    }
    return copied;
}
