// =============================================================
// Control de Invernadero - ESP32 con FreeRTOS
// Comunicación TCP/IP via API REST
// =============================================================

#include <Arduino.h>
#include "pins.h"
#include "greenhouse_types.h"
#include "error_codes.h"
#include "storage_manager.h"
#include "sensor_manager.h"
#include "actuator_manager.h"
#include "wifi_manager.h"
#include "api_server.h"

// Configuración global (accesible desde todos los módulos)
GreenhouseConfig g_config;

// Handles de tareas FreeRTOS
static TaskHandle_t taskSensorHandle   = nullptr;
static TaskHandle_t taskActuatorHandle = nullptr;
static TaskHandle_t taskWiFiHandle     = nullptr;
static TaskHandle_t taskAPIHandle      = nullptr;

// LED de estado
static void statusLEDTask(void* param) {
    pinMode(PIN_LED_STATUS, OUTPUT);
    for (;;) {
        if (ErrorManager::getActiveFlags() != 0) {
            // Parpadeo rápido = hay errores
            digitalWrite(PIN_LED_STATUS, HIGH);
            vTaskDelay(pdMS_TO_TICKS(100));
            digitalWrite(PIN_LED_STATUS, LOW);
            vTaskDelay(pdMS_TO_TICKS(100));
        } else if (!WiFiManager::isConnected()) {
            // Parpadeo lento = sin WiFi
            digitalWrite(PIN_LED_STATUS, HIGH);
            vTaskDelay(pdMS_TO_TICKS(500));
            digitalWrite(PIN_LED_STATUS, LOW);
            vTaskDelay(pdMS_TO_TICKS(500));
        } else {
            // LED fijo = todo OK
            digitalWrite(PIN_LED_STATUS, HIGH);
            vTaskDelay(pdMS_TO_TICKS(1000));
        }
    }
}

void setup() {
    Serial.begin(115200);
    delay(1000);

    Serial.println("=========================================");
    Serial.println("  Invernadero ESP32 - v2.0.0");
    Serial.println("  FreeRTOS + API REST");
    Serial.println("=========================================");

    // 1. Inicializar sistema de errores
    ErrorManager::init();
    Serial.println("[MAIN] ErrorManager OK");

    // 2. Inicializar almacenamiento y cargar configuración
    StorageManager::init();
    StorageManager::loadConfig(g_config);
    Serial.printf("[MAIN] Config cargada - Sensor interval: %lu ms\n",
                  g_config.sensorReadIntervalMs);

    // 3. Inicializar módulos
    SensorManager::init();
    ActuatorManager::init();
    WiFiManager::init(g_config);

    // 4. Crear tareas FreeRTOS
    BaseType_t result;

    result = xTaskCreatePinnedToCore(
        SensorManager::taskFunction, "Sensors",
        STACK_SENSOR, nullptr, PRIORITY_SENSOR,
        &taskSensorHandle, 1  // Core 1
    );
    if (result != pdPASS) {
        ErrorManager::logError(ERR_TASK_CREATE, "Tarea Sensor fallida");
    }

    result = xTaskCreatePinnedToCore(
        ActuatorManager::taskFunction, "Actuators",
        STACK_ACTUATOR, nullptr, PRIORITY_ACTUATOR,
        &taskActuatorHandle, 1  // Core 1
    );
    if (result != pdPASS) {
        ErrorManager::logError(ERR_TASK_CREATE, "Tarea Actuator fallida");
    }

    result = xTaskCreatePinnedToCore(
        WiFiManager::taskFunction, "WiFi",
        STACK_WIFI, nullptr, PRIORITY_WIFI,
        &taskWiFiHandle, 0  // Core 0 (WiFi core)
    );
    if (result != pdPASS) {
        ErrorManager::logError(ERR_TASK_CREATE, "Tarea WiFi fallida");
    }

    // 5. Esperar conexión WiFi antes de iniciar API (max 20s)
    Serial.println("[MAIN] Esperando conexion WiFi...");
    uint32_t wifiStart = millis();
    while (!WiFiManager::isConnected() && !WiFiManager::isAPMode()
           && (millis() - wifiStart) < 20000) {
        delay(500);
    }

    // 6. Iniciar servidor API
    APIServer::init();
    result = xTaskCreatePinnedToCore(
        APIServer::taskFunction, "API",
        STACK_API, nullptr, PRIORITY_API,
        &taskAPIHandle, 0  // Core 0
    );
    if (result != pdPASS) {
        ErrorManager::logError(ERR_TASK_CREATE, "Tarea API fallida");
    }

    // 7. LED de estado
    xTaskCreate(statusLEDTask, "LED", 1024, nullptr, 0, nullptr);

    Serial.println("[MAIN] Sistema iniciado correctamente");
    Serial.printf("[MAIN] IP: %s\n", WiFiManager::getIP().c_str());
    Serial.printf("[MAIN] Free heap: %u bytes\n", ESP.getFreeHeap());
}

void loop() {
    // Todo se ejecuta en tareas FreeRTOS
    // loop() solo monitorea el sistema
    vTaskDelay(pdMS_TO_TICKS(10000));

    // Log periódico de estado
    SensorData data = SensorManager::getLatest();
    Serial.printf("[MAIN] T_LM35=%.1f°C T_DHT=%.1f°C H=%.1f%% Suelo=%.1f%% | Heap=%u | Errores=0x%04X\n",
                  data.temperatureLM35, data.temperatureDHT,
                  data.humidity, data.soilMoisture,
                  ESP.getFreeHeap(), ErrorManager::getActiveFlags());
}