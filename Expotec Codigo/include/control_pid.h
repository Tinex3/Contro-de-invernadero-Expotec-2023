#pragma once
#include "control_strategy.h"

// PID discreto en dominio Z, Ts fijo = INTERVALO_LECTURA_MS.
// e[k] = pv - sp (positivo = calor -> más ventilación).
//   P[k] = Kp * e[k]
//   I[k] = I[k-1] + Ki*Ts/2 * (e[k]+e[k-1])            (Tustin/trapezoidal)
//   D[k] = a*D[k-1] + b*(e[k]-e[k-1]), a=Tf/(Tf+Ts), b=Kd/(Tf+Ts), Tf=Td/N
// u = P+I+D saturado a [0, outMax] con anti-windup por clamping.
//
// Hoy: s.pidOut 0..100 + degradado a relés (vent1 >15%, vent2 >60%).
// Mañana (sistema grande): usar s.pidOut directo a PWM/SSR/0-10V.
class PidControl : public IControl {
 public:
  // Ts fijo del lazo (debe coincidir con el periodo de llamada).
  static constexpr float TS = INTERVALO_LECTURA_MS / 1000.0f;

  const char* name() const override { return "pid-z"; }
  void update(const Config& c, Estado& s, unsigned long ahora) override;
  void reset(Estado& s) override;

  // ---- APIs de tuneo (usadas por web hoy, MQTT mañana) ----
  void setTunings(Config& c, float Kp, float Ki, float Kd, float N);
  void setSetpoint(Config& c, float sp);
  void setOutputMax(Config& c, float max);
  float lastOutput() const { return out_; }
  float lastP() const { return p_; }
  float lastI() const { return i_; }
  float lastD() const { return d_; }
  float lastErr() const { return err_; }

 private:
  float iState_ = 0.0f;   // I[k-1]
  float dState_ = 0.0f;   // D[k-1] filtrada
  float ePrev_ = 0.0f;    // e[k-1]
  bool init_ = false;
  unsigned long lastT_ = 0;
  float out_ = 0.0f, p_ = 0.0f, i_ = 0.0f, d_ = 0.0f, err_ = 0.0f;
};
