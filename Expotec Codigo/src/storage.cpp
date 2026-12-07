#include "storage.h"
#include <Preferences.h>
#include "log.h"

namespace {
Preferences s_prefs;
bool s_open = false;
}  // namespace

namespace Storage {

void begin() {
  if (!s_open) {
    s_open = s_prefs.begin("invernadero", false);
    if (!s_open) LOGE("NVS open failed");
  }
}

void load(Config& c) {
  begin();
  if (!s_open) return;
  c.tempOn = s_prefs.getFloat("tempOn", c.tempOn);
  c.tempOff = s_prefs.getFloat("tempOff", c.tempOff);
  c.histeresis = s_prefs.getFloat("hist", c.histeresis);
  c.sueloSecoPct = s_prefs.getInt("sSeco", c.sueloSecoPct);
  c.sueloHumedoPct = s_prefs.getInt("sHum", c.sueloHumedoPct);
  c.riegoSeg = s_prefs.getInt("riego", c.riegoSeg);
  c.riegoCooldownMin = s_prefs.getInt("cool", c.riegoCooldownMin);
  c.ventMinOnSeg = s_prefs.getInt("vOn", c.ventMinOnSeg);
  c.ventMinOffSeg = s_prefs.getInt("vOff", c.ventMinOffSeg);
  c.modoAuto = s_prefs.getBool("auto", c.modoAuto);
  c.controlMode = s_prefs.getInt("cMode", c.controlMode);
  c.pidSetpoint = s_prefs.getFloat("pidSp", c.pidSetpoint);
  c.pidKp = s_prefs.getFloat("pidKp", c.pidKp);
  c.pidKi = s_prefs.getFloat("pidKi", c.pidKi);
  c.pidKd = s_prefs.getFloat("pidKd", c.pidKd);
  c.pidN = s_prefs.getFloat("pidN", c.pidN);
  c.validate();
}

void save(const Config& c) {
  begin();
  if (!s_open) return;
  s_prefs.putFloat("tempOn", c.tempOn);
  s_prefs.putFloat("tempOff", c.tempOff);
  s_prefs.putFloat("hist", c.histeresis);
  s_prefs.putInt("sSeco", c.sueloSecoPct);
  s_prefs.putInt("sHum", c.sueloHumedoPct);
  s_prefs.putInt("riego", c.riegoSeg);
  s_prefs.putInt("cool", c.riegoCooldownMin);
  s_prefs.putInt("vOn", c.ventMinOnSeg);
  s_prefs.putInt("vOff", c.ventMinOffSeg);
  s_prefs.putBool("auto", c.modoAuto);
  s_prefs.putInt("cMode", c.controlMode);
  s_prefs.putFloat("pidSp", c.pidSetpoint);
  s_prefs.putFloat("pidKp", c.pidKp);
  s_prefs.putFloat("pidKi", c.pidKi);
  s_prefs.putFloat("pidKd", c.pidKd);
  s_prefs.putFloat("pidN", c.pidN);
}

void saveWifi(const String& ssid, const String& pass) {
  begin();
  if (!s_open) return;
  s_prefs.putString("ssid", ssid);
  s_prefs.putString("pass", pass);
}

String getSsid() {
  begin();
  return s_open ? s_prefs.getString("ssid", "") : String("");
}

String getPass() {
  begin();
  return s_open ? s_prefs.getString("pass", "") : String("");
}

}  // namespace Storage
