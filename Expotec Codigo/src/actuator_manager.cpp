#include "actuator_manager.h"
#include "sensor_manager.h"
#include "error_codes.h"
#include "pins.h"
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/semphr.h>

// =============================================================
// Implementación del gestor de actuadores
// =============================================================

static QueueHandle_t     _cmdQueue = nullptr;
static SemaphoreHandle_t _stateMutex = nullptr;
static ActuatorState     _state;

// Referencia externa a la config
extern GreenhouseConfig g_config;

// --- Funciones internas ---

static void setActuator(uint8_t pin, bool on) {
    digitalWrite(pin, on ? HIGH : LOW);
}

static void updateTimers() {
    uint32_t now = millis();

    if (_state.pumpActive && now >= _state.pumpEndTime) {
        setActuator(PIN_PUMP, false);
        _state.pumpActive = false;
        Serial.println("[ACT] Bomba OFF (timeout)");
    }
    if (_state.fan1Active && now >= _state.fan1EndTime) {
        setActuator(PIN_FAN1, false);
        _state.fan1Active = false;
        Serial.println("[ACT] Ventilador1 OFF (timeout)");
    }
    if (_state.fan2Active && now >= _state.fan2EndTime) {
        setActuator(PIN_FAN2, false);
        _state.fan2Active = false;
        Serial.println("[ACT] Ventilador2 OFF (timeout)");
    }
}

static void activateActuator(uint8_t pin, bool& active, uint32_t& endTime, uint32_t duration, const char* name) {
    setActuator(pin, true);
    active = true;
    endTime = millis() + duration;
    Serial.printf("[ACT] %s ON por %lu ms\n", name, duration);
}

static void processCommand(const ActuatorCommand& cmd) {
    uint32_t dur = cmd.durationMs > 0 ? cmd.durationMs : g_config.actuatorDefaultDurationMs;

    if (xSemaphoreTake(_stateMutex, pdMS_TO_TICKS(MUTEX_TIMEOUT_MS)) != pdTRUE) {
        ErrorManager::logError(ERR_MUTEX_TIMEOUT, "Actuator mutex timeout");
        return;
    }

    switch (cmd.target) {
        case ActuatorCommand::PUMP:
            activateActuator(PIN_PUMP, _state.pumpActive, _state.pumpEndTime, dur, "Bomba");
            break;
        case ActuatorCommand::FAN1:
            activateActuator(PIN_FAN1, _state.fan1Active, _state.fan1EndTime, dur, "Ventilador1");
            break;
        case ActuatorCommand::FAN2:
            activateActuator(PIN_FAN2, _state.fan2Active, _state.fan2EndTime, dur, "Ventilador2");
            break;
        case ActuatorCommand::ALL:
            activateActuator(PIN_PUMP, _state.pumpActive, _state.pumpEndTime, dur, "Bomba");
            activateActuator(PIN_FAN1, _state.fan1Active, _state.fan1EndTime, dur, "Ventilador1");
            activateActuator(PIN_FAN2, _state.fan2Active, _state.fan2EndTime, dur, "Ventilador2");
            break;
        case ActuatorCommand::STOP_ALL:
            setActuator(PIN_PUMP, false);
            setActuator(PIN_FAN1, false);
            setActuator(PIN_FAN2, false);
            _state.pumpActive = false;
            _state.fan1Active = false;
            _state.fan2Active = false;
            Serial.println("[ACT] Todo DETENIDO");
            break;
    }

    xSemaphoreGive(_stateMutex);
}

static void checkAutoMode() {
    if (!g_config.autoMode) return;

    SensorData data = SensorManager::getLatest();
    if (!data.valid) return;

    // Temperatura alta → activar ventiladores
    if (!isnan(data.temperatureDHT) && data.temperatureDHT > g_config.tempHighThreshold) {
        if (!_state.fan1Active) {
            ActuatorCommand cmd = { ActuatorCommand::FAN1, g_config.actuatorDefaultDurationMs };
            processCommand(cmd);
        }
        if (!_state.fan2Active) {
            ActuatorCommand cmd = { ActuatorCommand::FAN2, g_config.actuatorDefaultDurationMs };
            processCommand(cmd);
        }
    }

    // Suelo seco → activar bomba
    if (!isnan(data.soilMoisture) && data.soilMoisture < g_config.soilMoistureThreshold) {
        if (!_state.pumpActive) {
            ActuatorCommand cmd = { ActuatorCommand::PUMP, g_config.actuatorDefaultDurationMs };
            processCommand(cmd);
        }
    }
}

// --- API pública ---

void ActuatorManager::init() {
    _cmdQueue = xQueueCreate(ACTUATOR_QUEUE_SIZE, sizeof(ActuatorCommand));
    _stateMutex = xSemaphoreCreateMutex();
    memset(&_state, 0, sizeof(_state));

    pinMode(PIN_PUMP, OUTPUT);
    pinMode(PIN_FAN1, OUTPUT);
    pinMode(PIN_FAN2, OUTPUT);

    // Asegurar todo apagado al inicio
    setActuator(PIN_PUMP, false);
    setActuator(PIN_FAN1, false);
    setActuator(PIN_FAN2, false);

    Serial.println("[ACT] Inicializado");
}

void ActuatorManager::taskFunction(void* param) {
    ActuatorCommand cmd;

    for (;;) {
        // Revisar cola de comandos (no bloqueante, 50ms timeout)
        if (xQueueReceive(_cmdQueue, &cmd, pdMS_TO_TICKS(50)) == pdTRUE) {
            processCommand(cmd);
        }

        // Actualizar timers
        if (xSemaphoreTake(_stateMutex, pdMS_TO_TICKS(MUTEX_TIMEOUT_MS)) == pdTRUE) {
            updateTimers();
            xSemaphoreGive(_stateMutex);
        }

        // Modo automático
        checkAutoMode();

        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

bool ActuatorManager::sendCommand(ActuatorCommand cmd) {
    if (!_cmdQueue) return false;
    if (xQueueSend(_cmdQueue, &cmd, pdMS_TO_TICKS(100)) != pdTRUE) {
        ErrorManager::logError(ERR_QUEUE_FULL, "Cola actuadores llena");
        return false;
    }
    return true;
}

bool ActuatorManager::stopAll() {
    ActuatorCommand cmd = { ActuatorCommand::STOP_ALL, 0 };
    return sendCommand(cmd);
}

ActuatorState ActuatorManager::getState() {
    ActuatorState copy;
    memset(&copy, 0, sizeof(copy));
    if (_stateMutex && xSemaphoreTake(_stateMutex, pdMS_TO_TICKS(MUTEX_TIMEOUT_MS)) == pdTRUE) {
        copy = _state;
        xSemaphoreGive(_stateMutex);
    }
    return copy;
}
