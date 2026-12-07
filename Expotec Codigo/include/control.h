#pragma once
#include "app_config.h"
#include "control_strategy.h"

// Fachada: la app (web hoy, MQTT grande mañana) no conoce la estrategia.
// Mantiene updateAuto() para no romper main.cpp.
namespace Control {
void updateAuto(const Config& c, Estado& s, unsigned long ahora);
IControl* strategy(const Config& c);  // hyst o pid según c.controlMode
const char* currentName(const Config& c);
void resetAll(Estado& s);
}  // namespace Control
