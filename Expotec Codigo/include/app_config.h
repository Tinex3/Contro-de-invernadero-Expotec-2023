#pragma once
#include <Arduino.h>

// ============ Placa: Heltec Wireless Stick Lite V3 (ESP32-S3) ============
// Pines seguros: evitan LoRa 8/9/10/11/12/13/14, strapping y USB 19/20.
// Fuente: espboards.dev Heltec Stick Lite V3

// --- Sensores ---
constexpr uint8_t PIN_DHT = 4;      // DHT22, pull-up 4k7 a 3V3
constexpr uint8_t PIN_DS18B20 = 5;  // OneWire, pull-up 4k7 a 3V3
constexpr uint8_t PIN_SUELO = 6;    // ADC1_CH5 (ADC1 convive con WiFi)

// --- Actuadores (relés HIGH trigger, fuente externa) ---
constexpr uint8_t PIN_BOMBA = 33;
constexpr uint8_t PIN_VENT1 = 34;
constexpr uint8_t PIN_VENT2 = 38;
constexpr uint8_t PIN_LED = 35;   // LED blanco onboard
constexpr uint8_t PIN_VEXT = 36;  // LOW = alimenta rail Vext

// --- Tiempos ---
constexpr unsigned long INTERVALO_LECTURA_MS = 2000UL;
constexpr unsigned long BAUDIOS = 115200;
constexpr unsigned long BOMBA_TIMEOUT_MANUAL_MS = 60000UL;

// --- Calibración suelo (crudo ADC 12b). Ajustar con lecturas reales. ---
constexpr int SUELO_AIRE = 3300;
constexpr int SUELO_AGUA = 1100;

// --- WiFi AP de respaldo ---
constexpr const char* AP_SSID = "Invernadero-ESP32";
constexpr const char* AP_PASS = EXPOTEC_AP_PASSWORD;

// --- Config persistente (NVS) ---
// controlMode: 0 = histeresis (defecto, compatible reles), 1 = PID (requiere actuador proporcional)
struct Config {
  float tempOn = 28.0f;      // vent2 ON (histeresis) / no usado en PID
  float tempOff = 25.0f;     // todo OFF (histeresis)
  float histeresis = 1.0f;   // vent1 ON en tempOn - histeresis
  int sueloSecoPct = 30;     // riega bajo esto
  int sueloHumedoPct = 55;   // corta sobre esto
  int riegoSeg = 10;         // duración máx bomba AUTO (1..120)
  int riegoCooldownMin = 15; // espera entre riegos (1..120)
  int ventMinOnSeg = 120;    // anti-ciclo ON
  int ventMinOffSeg = 60;    // anti-ciclo OFF
  bool modoAuto = true;
  int controlMode = 0;       // 0 hyst, 1 pid
  float pidSetpoint = 26.0f; // consigna PID °C
  float pidKp = 2.0f, pidKi = 0.1f, pidKd = 0.5f;
  float pidN = 10.0f;        // filtro derivada 1..20 (alto = menos filtrado)
  float pidOutMax = 100.0f;  // escala salida 0..100%

  void validate() {
    histeresis = constrain(histeresis, 0.5f, 5.0f);
    if (tempOff >= tempOn) tempOff = tempOn - 2.0f;
    if (sueloHumedoPct <= sueloSecoPct) sueloHumedoPct = sueloSecoPct + 10;
    riegoSeg = constrain(riegoSeg, 1, 120);
    riegoCooldownMin = constrain(riegoCooldownMin, 1, 120);
    ventMinOnSeg = constrain(ventMinOnSeg, 0, 1800);
    ventMinOffSeg = constrain(ventMinOffSeg, 0, 1800);
    if (controlMode != 0 && controlMode != 1) controlMode = 0;
    pidSetpoint = constrain(pidSetpoint, 10.0f, 40.0f);
    pidKp = constrain(pidKp, 0.0f, 50.0f);
    pidKi = constrain(pidKi, 0.0f, 10.0f);
    pidKd = constrain(pidKd, 0.0f, 10.0f);
    pidN = constrain(pidN, 1.0f, 20.0f);
  }
};

// --- Estado runtime (no persiste, salvo cfg) ---
struct Estado {
  float tDHT = NAN, hDHT = NAN, tDS = NAN, tFilt = NAN;
  int sueloPct = -1;
  bool bomba = false, vent1 = false, vent2 = false;
  float pidOut = 0.0f;  // 0..100, solo modo PID (listo para PWM/SSR del sistema grande)
  float pidP = 0.0f, pidI = 0.0f, pidD = 0.0f;  // componentes para tuneo
  float pidErr = 0.0f;
  unsigned long tBombaOff = 0;
  unsigned long tVent1Cambio = 0, tVent2Cambio = 0, tBombaCambio = 0;
  unsigned long tUltimoRiegoFin = 0;
  unsigned long ultimaLectura = 0;
};

// Instancias globales (definidas en main.cpp, compartidas con extern).
extern Config cfg;
extern Estado st;
