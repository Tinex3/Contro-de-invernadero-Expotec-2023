#pragma once

#include <Arduino.h>
#include "greenhouse_types.h"

// =============================================================
// Gestor de sensores - Tarea FreeRTOS
// =============================================================

namespace SensorManager {
    void init();
    void taskFunction(void* param);

    // Obtener última lectura (thread-safe)
    SensorData getLatest();

    // Obtener historial de lecturas (thread-safe, copia al buffer destino)
    uint16_t getHistory(SensorData* dest, uint16_t maxCount);
}
