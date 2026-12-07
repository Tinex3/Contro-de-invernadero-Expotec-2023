#include "actuators.h"

namespace Actuators {

void begin(Estado& s) {
  pinMode(PIN_VEXT, OUTPUT);
  digitalWrite(PIN_VEXT, LOW);  // alimenta sensores
  pinMode(PIN_BOMBA, OUTPUT);
  pinMode(PIN_VENT1, OUTPUT);
  pinMode(PIN_VENT2, OUTPUT);
  pinMode(PIN_LED, OUTPUT);
  allOff(s);
  apply(s);
}

void apply(const Estado& s) {
  digitalWrite(PIN_BOMBA, s.bomba ? HIGH : LOW);
  digitalWrite(PIN_VENT1, s.vent1 ? HIGH : LOW);
  digitalWrite(PIN_VENT2, s.vent2 ? HIGH : LOW);
  digitalWrite(PIN_LED, (s.bomba || s.vent1 || s.vent2) ? HIGH : LOW);
}

void allOff(Estado& s) {
  s.bomba = s.vent1 = s.vent2 = false;
}

}  // namespace Actuators
