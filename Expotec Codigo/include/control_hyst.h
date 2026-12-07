#pragma once
#include "control_strategy.h"

// Histéresis 2 etapas + riego (compatible con relés). Estado actual.
class HysteresisControl : public IControl {
 public:
  const char* name() const override { return "hysteresis"; }
  void update(const Config& c, Estado& s, unsigned long ahora) override;
  void reset(Estado& s) override;
};
