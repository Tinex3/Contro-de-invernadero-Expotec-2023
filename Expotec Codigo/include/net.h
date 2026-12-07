#pragma once
#include <Arduino.h>

// AP siempre activo + intenta STA si hay credenciales guardadas.
namespace Net {
void begin();
}  // namespace Net
