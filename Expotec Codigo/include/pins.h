#pragma once

// =============================================================
// Definición de pines para ESP32
// IMPORTANTE: Sensores analógicos en ADC1 (GPIO 32-39)
//             ADC2 NO funciona cuando WiFi está activo
// =============================================================

// --- Sensores ---
#define PIN_DHT         4       // DHT11 - digital
#define PIN_LM35        34      // LM35 - ADC1_CH6
#define PIN_SOIL        35      // Humedad tierra - ADC1_CH7

// --- Actuadores ---
#define PIN_PUMP        16      // Relé bomba de agua
#define PIN_FAN1        17      // Relé ventilador 1
#define PIN_FAN2        18      // Relé ventilador 2

// --- Indicadores ---
#define PIN_LED_STATUS  2       // LED integrado ESP32

// --- Tipo de sensor DHT ---
#define DHT_TYPE        DHT11
