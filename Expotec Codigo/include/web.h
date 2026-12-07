#pragma once
#include "app_config.h"

// Servidor HTTP: / + /api/data + /api/control + /api/config + /api/wifi.
// Llamar begin() en setup y handle() en loop.
namespace Web {
void begin(Config& cfg, Estado& st);
void handle();
}  // namespace Web
