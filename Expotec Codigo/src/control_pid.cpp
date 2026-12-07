#include "control_pid.h"
#include "actuators.h"

void PidControl::reset(Estado& s) {
  iState_ = dState_ = ePrev_ = 0.0f;
  out_ = p_ = i_ = d_ = err_ = 0.0f;
  init_ = false;
  lastT_ = 0;
  s.pidOut = s.pidP = s.pidI = s.pidD = s.pidErr = 0.0f;
}

void PidControl::setTunings(Config& c, float Kp, float Ki, float Kd, float N) {
  c.pidKp = Kp;
  c.pidKi = Ki;
  c.pidKd = Kd;
  c.pidN = N;
  c.validate();
}

void PidControl::setSetpoint(Config& c, float sp) {
  c.pidSetpoint = sp;
  c.validate();
}

void PidControl::setOutputMax(Config& c, float max) {
  c.pidOutMax = max;
  c.validate();
}

void PidControl::update(const Config& c, Estado& s, unsigned long ahora) {
  if (isnan(s.tFilt)) {  // failsafe sensor
    s.vent1 = s.vent2 = false;
    s.pidOut = 0.0f;
    Actuators::apply(s);
    return;
  }

  // Ts fijo: si nos llaman antes de Ts (jitter), mantiene salida anterior.
  // Esto es lo que lo hace un C(z) real y no un Euler con dt variable.
  if (init_ && (ahora - lastT_) < (INTERVALO_LECTURA_MS - 200UL)) return;
  const float Ts = TS;
  lastT_ = ahora;

  const float err = s.tFilt - c.pidSetpoint;
  const float Kp = c.pidKp, Ki = c.pidKi, Kd = c.pidKd;
  const float N = (c.pidN < 1.0f) ? 10.0f : c.pidN;

  // Término P
  const float P = Kp * err;

  // Término I por Tustin (trapezoidal)
  float iNew = iState_ + Ki * Ts * 0.5f * (err + ePrev_);

  // Término D filtrado: Tf = Td/N, Td = Kd/Kp (si Kp=0, Tf = Ts/N)
  const float Td = (Kp > 1e-6f) ? Kd / Kp : 0.0f;
  const float Tf = (Td > 1e-6f) ? Td / N : Ts / N;
  const float a = Tf / (Tf + Ts);
  const float b = Kd / (Tf + Ts);
  const float D = a * dState_ + b * (err - ePrev_);

  // Saturación + anti-windup por clamping (no integra saturado)
  float u = P + iNew + D;
  float sat = constrain(u, 0.0f, c.pidOutMax);
  if (u != sat) {
    // Congela integrador: recalcula con I anterior
    iNew = iState_;
    u = P + iNew + D;
    sat = constrain(u, 0.0f, c.pidOutMax);
  }

  // Commit estado Z
  iState_ = iNew;
  dState_ = D;
  ePrev_ = err;
  init_ = true;
  p_ = P;
  i_ = iNew;
  d_ = D;
  err_ = err;
  out_ = sat;
  s.pidP = P;
  s.pidI = iNew;
  s.pidD = D;
  s.pidErr = err;
  s.pidOut = sat;

  // Degradado a relés actuales (el sistema grande usa pidOut a PWM)
  const unsigned long minOn = (unsigned long)c.ventMinOnSeg * 1000UL;
  const unsigned long minOff = (unsigned long)c.ventMinOffSeg * 1000UL;
  const bool want1 = sat > 15.0f;
  const bool want2 = sat > 60.0f;
  if (want1 != s.vent1 &&
      (s.tVent1Cambio == 0 || (ahora - s.tVent1Cambio >= (want1 ? minOff : minOn)))) {
    s.vent1 = want1;
    s.tVent1Cambio = ahora;
  }
  const bool w2 = want2 && s.vent1;
  if (w2 != s.vent2 &&
      (s.tVent2Cambio == 0 || (ahora - s.tVent2Cambio >= (w2 ? minOff : minOn)))) {
    s.vent2 = w2;
    s.tVent2Cambio = ahora;
  }

  // Riego sigue ON-OFF (histeresis suelo)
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
