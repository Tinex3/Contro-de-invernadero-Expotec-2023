#pragma once
#include "app_config.h"

// Configura pines y deja todo apagado. Llamar una vez en setup.
namespace Actuators {
void begin(Estado& s);
void apply(const Estado& s);  // escribe GPIOs según s
void allOff(Estado& s);
}  // namespace Actuators
