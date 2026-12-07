#pragma once

#include <Arduino.h>

// =============================================================
// Servidor API REST + WebSocket - Tarea FreeRTOS
// =============================================================

namespace APIServer {
    void init();
    void taskFunction(void* param);
    void stop();

    // Broadcast a todos los clientes WebSocket conectados
    void broadcastSensors();
    void broadcastActuators();
    void broadcastError(uint8_t code, const char* message);
    uint8_t getClientCount();
}
