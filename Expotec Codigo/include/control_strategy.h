#pragma once
#include "app_config.h"

// Estrategia de control intercambiable (histeresis hoy, PID mañana).
// El transporte (web hoy, MQTT grande mañana) solo ve IControl.
class IControl {
 public:
  virtual ~IControl() = default;
  virtual const char* name() const = 0;
  virtual void update(const Config& c, Estado& s, unsigned long ahora) = 0;
  virtual void reset(Estado& s) = 0;
};
