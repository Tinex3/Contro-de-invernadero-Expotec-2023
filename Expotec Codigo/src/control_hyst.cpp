#include "control_hyst.h"
#include "actuators.h"

namespace {
// Histéresis pura: mantiene estado dentro de la banda [off, on].
inline bool hyst(bool estado, float val, float on, float off) {
  return estado ? (val > off) : (val >= on);
}
}  // namespace

void HysteresisControl::reset(Estado& s) {
  s.tVent1Cambio = s.tVent2Cambio = 0;
}

void HysteresisControl::update(const Config& c, Estado& s, unsigned long ahora) {
  if (isnan(s.tFilt) && s.sueloPct < 0) {
    Actuators::apply(s);
    return;
  }

  // ---- Ventilación 2 etapas + anti-ciclo ----
  const float on1 = c.tempOn - c.histeresis, off1 = c.tempOff;
  const float on2 = c.tempOn, off2 = c.tempOff + 0.5f;
  if (!isnan(s.tFilt)) {
    bool want1 = hyst(s.vent1, s.tFilt, on1, off1);
    bool want2 = hyst(s.vent2, s.tFilt, on2, off2);
    if (want2 && !s.vent1) want2 = false;  // escalonado anti-picos

    const unsigned long minOn = (unsigned long)c.ventMinOnSeg * 1000UL;
    const unsigned long minOff = (unsigned long)c.ventMinOffSeg * 1000UL;
    if (want1 != s.vent1 &&
        (s.tVent1Cambio == 0 || (ahora - s.tVent1Cambio >= (want1 ? minOff : minOn)))) {
      s.vent1 = want1;
      s.tVent1Cambio = ahora;
    }
    if (want2 != s.vent2 &&
        (s.tVent2Cambio == 0 || (ahora - s.tVent2Cambio >= (want2 ? minOff : minOn)))) {
      s.vent2 = want2;
      s.tVent2Cambio = ahora;
    }
  }

  // ---- Riego con histéresis + timeout + cooldown ----
  if (s.sueloPct >= 0) {
    if (!s.bomba) {
      const bool cooldownOk =
          (s.tUltimoRiegoFin == 0) ||
          (ahora - s.tUltimoRiegoFin >= (unsigned long)c.riegoCooldownMin * 60000UL);
      if (s.sueloPct <= c.sueloSecoPct && cooldownOk) {
        s.bomba = true;
        s.tBombaCambio = ahora;
        s.tBombaOff = ahora + (unsigned long)c.riegoSeg * 1000UL;
      }
    } else if (s.sueloPct >= c.sueloHumedoPct || ahora >= s.tBombaOff) {
      s.bomba = false;
      s.tUltimoRiegoFin = ahora;
    }
  }
  Actuators::apply(s);
}
