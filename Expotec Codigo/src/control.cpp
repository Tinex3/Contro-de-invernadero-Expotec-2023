#include "control.h"
#include "actuators.h"
#include "control_hyst.h"
#include "control_pid.h"

namespace Control {
namespace {
HysteresisControl s_hyst;
PidControl s_pid;
}  // namespace

IControl* strategy(const Config& c) {
  return (c.controlMode == 1) ? static_cast<IControl*>(&s_pid)
                              : static_cast<IControl*>(&s_hyst);
}

const char* currentName(const Config& c) {
  return strategy(c)->name();
}

void resetAll(Estado& s) {
  s_hyst.reset(s);
  s_pid.reset(s);
}

void updateAuto(const Config& c, Estado& s, unsigned long ahora) {
  if (!c.modoAuto) return;
  if (isnan(s.tFilt) && s.sueloPct < 0) {
    Actuators::apply(s);
    return;
  }
  strategy(c)->update(c, s, ahora);
}

}  // namespace Control
