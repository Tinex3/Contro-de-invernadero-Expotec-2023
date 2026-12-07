#pragma once

#include <Arduino.h>
#include "greenhouse_types.h"

// =============================================================
// Gestor de actuadores - Tarea FreeRTOS
// =============================================================

namespace ActuatorManager {
    void init();
    void taskFunction(void* param);

    // Enviar comando al actuador (thread-safe via queue)
    bool sendCommand(ActuatorCommand cmd);

    // Detener todo inmediatamente
    bool stopAll();

    // Obtener estado actual (thread-safe)
    ActuatorState getState();
}
