#include "sensors.h"
#include <DHT.h>
#include <DallasTemperature.h>
#include <OneWire.h>

namespace {
DHT s_dht(PIN_DHT, DHT22);
OneWire s_wire(PIN_DS18B20);
DallasTemperature s_ds(&s_wire);
}  // namespace

namespace Sensors {

void begin() {
  analogReadResolution(12);
  analogSetAttenuation(ADC_11db);  // ~0..3.3V
  s_dht.begin();
  s_ds.begin();
}

int sueloAPct(int raw) {
  return constrain(map(raw, SUELO_AIRE, SUELO_AGUA, 0, 100), 0, 100);
}

void read(Estado& s) {
  const float h = s_dht.readHumidity();
  const float t = s_dht.readTemperature();
  if (!isnan(h) && !isnan(t)) {
    s.hDHT = h;
    s.tDHT = t;
  }

  s_ds.requestTemperatures();
  const float tds = s_ds.getTempCByIndex(0);
  if (tds != DEVICE_DISCONNECTED_C && tds > -50.0f && tds < 85.0f) s.tDS = tds;

  // Promedio rápido sin delay(): 8 lecturas consecutivas (~1ms total).
  long acc = 0;
  for (int i = 0; i < 8; i++) acc += analogRead(PIN_SUELO);
  s.sueloPct = sueloAPct(acc / 8);

  // Filtro EMA para no disparar histéresis con ruido.
  const float tRef = isnan(s.tDHT) ? s.tDS : s.tDHT;
  if (!isnan(tRef)) {
    if (isnan(s.tFilt))
      s.tFilt = tRef;
    else
      s.tFilt = 0.7f * s.tFilt + 0.3f * tRef;
  }
}

}  // namespace Sensors
