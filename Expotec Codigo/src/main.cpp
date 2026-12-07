// Invernadero ESP32-S3 — orquestador delgado.
// Toda la lógica vive en módulos: sensors / control / actuators / net / web.
#include <Arduino.h>
#include "actuators.h"
#include "app_config.h"
#include "control.h"
#include "log.h"
#include "net.h"
#include "sensors.h"
#include "storage.h"
#include "web.h"

Config cfg;
Estado st;

void setup() {
  Serial.begin(BAUDIOS);
  Storage::load(cfg);
  Actuators::begin(st);
  Sensors::begin();
  Net::begin();
  Web::begin(cfg, st);
  LOGI("boot ok auto=%d tOn=%.1f tOff=%.1f", cfg.modoAuto, cfg.tempOn, cfg.tempOff);
}

void loop() {
  const unsigned long ahora = millis();
  Web::handle();

  if (ahora - st.ultimaLectura >= INTERVALO_LECTURA_MS) {
    st.ultimaLectura = ahora;
    Sensors::read(st);
    Control::updateAuto(cfg, st, ahora);
    // Seguridad manual: bomba máx 60s aunque el usuario la deje ON.
    if (!cfg.modoAuto && st.bomba && ahora >= st.tBombaOff) {
      st.bomba = false;
      Actuators::apply(st);
    }
  }
}
