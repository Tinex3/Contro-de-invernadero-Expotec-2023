#include "web.h"
#include <WebServer.h>
#include <WiFi.h>
#include "actuators.h"
#include "control.h"
#include "control_pid.h"
#include "log.h"
#include "storage.h"
#include "web_page.h"

namespace {
WebServer s_server(80);
Config* s_cfg = nullptr;
Estado* s_est = nullptr;

String jsonData() {
  const Config& c = *s_cfg;
  const Estado& s = *s_est;
  String o = "{";
  o += "\"tDHT\":" + (isnan(s.tDHT) ? String("null") : String(s.tDHT, 1)) + ",";
  o += "\"hDHT\":" + (isnan(s.hDHT) ? String("null") : String(s.hDHT, 1)) + ",";
  o += "\"tDS\":" + (isnan(s.tDS) ? String("null") : String(s.tDS, 1)) + ",";
  o += "\"tFilt\":" + (isnan(s.tFilt) ? String("null") : String(s.tFilt, 1)) + ",";
  o += "\"suelo\":" + String(s.sueloPct) + ",";
  o += "\"bomba\":" + String(s.bomba ? "true" : "false") + ",";
  o += "\"vent1\":" + String(s.vent1 ? "true" : "false") + ",";
  o += "\"vent2\":" + String(s.vent2 ? "true" : "false") + ",";
  o += "\"auto\":" + String(c.modoAuto ? "true" : "false") + ",";
  o += "\"tempOn\":" + String(c.tempOn, 1) + ",";
  o += "\"tempOff\":" + String(c.tempOff, 1) + ",";
  o += "\"hist\":" + String(c.histeresis, 1) + ",";
  o += "\"sSeco\":" + String(c.sueloSecoPct) + ",";
  o += "\"sHum\":" + String(c.sueloHumedoPct) + ",";
  o += "\"riego\":" + String(c.riegoSeg) + ",";
  o += "\"cool\":" + String(c.riegoCooldownMin) + ",";
  o += "\"cMode\":" + String(c.controlMode) + ",";
  o += "\"cName\":\"" + String(Control::currentName(c)) + "\",";
  o += "\"pidSp\":" + String(c.pidSetpoint, 1) + ",";
  o += "\"pidKp\":" + String(c.pidKp, 2) + ",";
  o += "\"pidKi\":" + String(c.pidKi, 3) + ",";
  o += "\"pidKd\":" + String(c.pidKd, 2) + ",";
  o += "\"pidN\":" + String(c.pidN, 1) + ",";
  o += "\"pidOut\":" + String(s.pidOut, 1) + ",";
  o += "\"pidP\":" + String(s.pidP, 1) + ",";
  o += "\"pidI\":" + String(s.pidI, 1) + ",";
  o += "\"pidD\":" + String(s.pidD, 1) + ",";
  o += "\"pidErr\":" + String(s.pidErr, 2) + ",";
  o += "\"Ts\":" + String(PidControl::TS, 1) + ",";
  o += "\"ip\":\"" + WiFi.localIP().toString() + "\",";
  o += "\"rssi\":" + String(WiFi.RSSI());
  return o + "}";
}

// Extracción mínima sin ArduinoJson: busca "clave":valor.
bool getBoolKey(const String& b, const char* key, bool& out) {
  const String k = String("\"") + key + "\"";
  const int i = b.indexOf(k);
  if (i < 0) return false;
  const int colon = b.indexOf(':', i);
  if (colon < 0) return false;
  out = b.substring(colon, colon + 8).indexOf("true") >= 0;
  return true;
}
bool getFloatKey(const String& b, const char* key, float& out) {
  const String k = String("\"") + key + "\"";
  const int i = b.indexOf(k);
  if (i < 0) return false;
  out = b.substring(b.indexOf(':', i) + 1).toFloat();
  return true;
}
bool getIntKey(const String& b, const char* key, int& out) {
  const String k = String("\"") + key + "\"";
  const int i = b.indexOf(k);
  if (i < 0) return false;
  out = b.substring(b.indexOf(':', i) + 1).toInt();
  return true;
}
}  // namespace

namespace Web {

void begin(Config& cfg, Estado& st) {
  s_cfg = &cfg;
  s_est = &st;

  s_server.on("/", []() { s_server.send_P(200, "text/html", WEB_HTML); });
  s_server.on("/api/data", []() { s_server.send(200, "application/json", jsonData()); });

  s_server.on("/api/control", HTTP_POST, []() {
    const String b = s_server.arg("plain");
    bool v = false;
    getBoolKey(b, "v", v);
    if (b.indexOf("\"modo\"") >= 0) {
      s_cfg->modoAuto = v;
      Storage::save(*s_cfg);
    } else if (b.indexOf("\"all\"") >= 0) {
      Actuators::allOff(*s_est);
    } else if (b.indexOf("bomba") >= 0) {
      s_est->bomba = v;
      if (v) s_est->tBombaOff = millis() + BOMBA_TIMEOUT_MANUAL_MS;
    } else if (b.indexOf("vent1") >= 0) {
      s_est->vent1 = v;
    } else if (b.indexOf("vent2") >= 0) {
      s_est->vent2 = v;
    } else {
      s_server.send(400, "application/json", "{\"ok\":false}");
      return;
    }
    Actuators::apply(*s_est);
    s_server.send(200, "application/json", "{\"ok\":true}");
  });

  s_server.on("/api/config", HTTP_POST, []() {
    const String b = s_server.arg("plain");
    int newMode = s_cfg->controlMode;
    const bool modeChanged = getIntKey(b, "cMode", newMode);
    getFloatKey(b, "tempOn", s_cfg->tempOn);
    getFloatKey(b, "tempOff", s_cfg->tempOff);
    getFloatKey(b, "hist", s_cfg->histeresis);
    getIntKey(b, "sSeco", s_cfg->sueloSecoPct);
    getIntKey(b, "sHum", s_cfg->sueloHumedoPct);
    getIntKey(b, "riego", s_cfg->riegoSeg);
    getIntKey(b, "cool", s_cfg->riegoCooldownMin);
    getFloatKey(b, "pidSp", s_cfg->pidSetpoint);
    getFloatKey(b, "pidKp", s_cfg->pidKp);
    getFloatKey(b, "pidKi", s_cfg->pidKi);
    getFloatKey(b, "pidKd", s_cfg->pidKd);
    getFloatKey(b, "pidN", s_cfg->pidN);
    // API tuneo dedicada: /api/config acepta pidReset:true para bumpless reset
    bool doReset = false;
    getBoolKey(b, "pidReset", doReset);
    s_cfg->validate();
    if (doReset) Control::resetAll(*s_est);
    if (modeChanged && newMode != s_cfg->controlMode) {
      // cambio validado dentro de 0..1 por validate(); resetea integradores
      s_cfg->controlMode = newMode;
      s_cfg->validate();
      Control::resetAll(*s_est);
    }
    Storage::save(*s_cfg);
    s_server.send(200, "application/json", "{\"ok\":true}");
  });

  s_server.on("/api/wifi", HTTP_POST, []() {
    const String b = s_server.arg("plain");
    // {"ssid":"...","pass":"..."} parseo tolerante con comillas
    auto val = [&](const char* k) -> String {
      const int i = b.indexOf(String("\"") + k + "\"");
      if (i < 0) return "";
      const int c = b.indexOf(':', i);
      int a = b.indexOf('"', c) + 1;
      int e = b.indexOf('"', a);
      return b.substring(a, e);
    };
    const String ssid = val("ssid"), pass = val("pass");
    if (!ssid.length()) {
      s_server.send(400, "application/json", "{\"ok\":false}");
      return;
    }
    Storage::saveWifi(ssid, pass);
    s_server.send(200, "application/json", "{\"ok\":true,\"reboot\":true}");
    LOGI("WiFi guardado, reiniciando...");
    delay(400);
    ESP.restart();
  });

  s_server.begin();
  LOGI("HTTP :80 listo");
}

void handle() { s_server.handleClient(); }

}  // namespace Web
