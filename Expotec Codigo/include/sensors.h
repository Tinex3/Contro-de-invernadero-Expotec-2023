#pragma once
#include "app_config.h"

// Inicializa DHT22 + DS18B20 + ADC. Llamar una vez en setup.
namespace Sensors {
void begin();
void read(Estado& s);  // no bloqueante (sin delay), actualiza s + filtro tFilt
int sueloAPct(int raw);
}  // namespace Sensors
