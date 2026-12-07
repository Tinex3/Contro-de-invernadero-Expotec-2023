#pragma once
#include "app_config.h"

// Carga/guarda Config en NVS ("invernadero"). Llamar una vez en setup.
namespace Storage {
void begin();
void load(Config& c);
void save(const Config& c);
void saveWifi(const String& ssid, const String& pass);
String getSsid();
String getPass();
}  // namespace Storage
