#include "api_server.h"
#include "sensor_manager.h"
#include "actuator_manager.h"
#include "wifi_manager.h"
#include "storage_manager.h"
#include "error_codes.h"
#include "greenhouse_types.h"
#include <ESPAsyncWebServer.h>
#include <ArduinoJson.h>

// =============================================================
// Servidor API REST + WebSocket (ESPAsyncWebServer)
// =============================================================

static AsyncWebServer server(80);
static AsyncWebSocket ws("/ws");

extern GreenhouseConfig g_config;

// --- Helpers JSON ---

template <typename T>
static void setSensorField(T& obj, const char* key, float value) {
    if (isnan(value))
        obj[key] = nullptr;
    else
        obj[key] = value;
}

static String wrapSuccess(const JsonDocument& data) {
    JsonDocument doc;
    doc["success"] = true;
    doc["data"] = data;
    doc["error"] = nullptr;
    String out;
    serializeJson(doc, out);
    return out;
}

static String wrapError(ErrorCode errCode, const char* message) {
    JsonDocument doc;
    doc["success"] = false;
    doc["data"] = nullptr;
    JsonObject err = doc["error"].to<JsonObject>();
    err["code"] = errCode;
    err["name"] = ErrorManager::codeToString(errCode);
    err["message"] = message;
    String out;
    serializeJson(doc, out);
    return out;
}

static void sendJSON(AsyncWebServerRequest* req, int code, const String& json) {
    AsyncWebServerResponse* resp = req->beginResponse(code, "application/json", json);
    resp->addHeader("Access-Control-Allow-Origin", "*");
    resp->addHeader("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
    resp->addHeader("Access-Control-Allow-Headers", "Content-Type");
    req->send(resp);
}

// --- Builders de datos (reutilizados para HTTP y WS) ---

static String buildSensorsJSON() {
    SensorData data = SensorManager::getLatest();
    JsonDocument doc;
    setSensorField(doc, "temperature_lm35", data.temperatureLM35);
    setSensorField(doc, "temperature_dht", data.temperatureDHT);
    setSensorField(doc, "humidity", data.humidity);
    setSensorField(doc, "soil_moisture", data.soilMoisture);
    doc["timestamp"] = data.timestamp;
    doc["valid"] = data.valid;
    return wrapSuccess(doc);
}

static String buildStatusJSON() {
    JsonDocument doc;
    doc["uptime_ms"] = millis();
    doc["uptime_s"] = millis() / 1000;
    doc["free_heap"] = ESP.getFreeHeap();
    doc["wifi_connected"] = WiFiManager::isConnected();
    doc["wifi_ip"] = WiFiManager::getIP();
    doc["wifi_ssid"] = WiFiManager::getSSID();
    doc["wifi_rssi"] = WiFiManager::getRSSI();
    doc["ap_mode"] = WiFiManager::isAPMode();
    doc["auto_mode"] = g_config.autoMode;
    doc["error_flags"] = ErrorManager::getActiveFlags();
    doc["ws_clients"] = ws.count();
    return wrapSuccess(doc);
}

static String buildConfigJSON() {
    JsonDocument doc;
    doc["sensor_interval_ms"] = g_config.sensorReadIntervalMs;
    doc["actuator_duration_ms"] = g_config.actuatorDefaultDurationMs;
    doc["temp_high_threshold"] = g_config.tempHighThreshold;
    doc["temp_low_threshold"] = g_config.tempLowThreshold;
    doc["humidity_low_threshold"] = g_config.humidityLowThreshold;
    doc["soil_moisture_threshold"] = g_config.soilMoistureThreshold;
    doc["auto_mode"] = g_config.autoMode;
    doc["wifi_ssid"] = g_config.wifiSSID;
    return wrapSuccess(doc);
}

static String buildActuatorsJSON() {
    ActuatorState state = ActuatorManager::getState();
    uint32_t now = millis();
    JsonDocument doc;
    JsonObject pump = doc["pump"].to<JsonObject>();
    pump["active"] = state.pumpActive;
    pump["remaining_ms"] = state.pumpActive ? (int32_t)(state.pumpEndTime - now) : 0;
    JsonObject fan1 = doc["fan1"].to<JsonObject>();
    fan1["active"] = state.fan1Active;
    fan1["remaining_ms"] = state.fan1Active ? (int32_t)(state.fan1EndTime - now) : 0;
    JsonObject fan2 = doc["fan2"].to<JsonObject>();
    fan2["active"] = state.fan2Active;
    fan2["remaining_ms"] = state.fan2Active ? (int32_t)(state.fan2EndTime - now) : 0;
    return wrapSuccess(doc);
}

static String buildErrorsJSON() {
    uint8_t count;
    const ErrorEntry* log = ErrorManager::getLog(count);
    JsonDocument doc;
    doc["active_flags"] = ErrorManager::getActiveFlags();
    JsonArray arr = doc["log"].to<JsonArray>();
    for (uint8_t i = 0; i < count; i++) {
        JsonObject entry = arr.add<JsonObject>();
        entry["code"] = log[i].code;
        entry["name"] = ErrorManager::codeToString(log[i].code);
        entry["message"] = log[i].message;
        entry["timestamp"] = log[i].timestamp;
    }
    return wrapSuccess(doc);
}

static String buildHistoryJSON() {
    SensorData history[30];
    uint16_t count = SensorManager::getHistory(history, 30);
    JsonDocument doc;
    doc["count"] = count;
    JsonArray arr = doc["readings"].to<JsonArray>();
    for (uint16_t i = 0; i < count; i++) {
        JsonObject reading = arr.add<JsonObject>();
        setSensorField(reading, "temperature_lm35", history[i].temperatureLM35);
        setSensorField(reading, "temperature_dht", history[i].temperatureDHT);
        setSensorField(reading, "humidity", history[i].humidity);
        setSensorField(reading, "soil_moisture", history[i].soilMoisture);
        reading["timestamp"] = history[i].timestamp;
        reading["valid"] = history[i].valid;
    }
    return wrapSuccess(doc);
}

// --- Procesamiento de comandos (compartido HTTP + WS) ---

static String processControl(const JsonDocument& input) {
    if (!input.containsKey("target")) {
        return wrapError(ERR_INVALID_CMD, "Falta campo 'target'");
    }
    const char* target = input["target"].as<const char*>();
    uint32_t duration = input["duration_ms"] | 0;

    ActuatorCommand cmd;
    cmd.durationMs = duration;

    if (strcmp(target, "pump") == 0) cmd.target = ActuatorCommand::PUMP;
    else if (strcmp(target, "fan1") == 0) cmd.target = ActuatorCommand::FAN1;
    else if (strcmp(target, "fan2") == 0) cmd.target = ActuatorCommand::FAN2;
    else if (strcmp(target, "all") == 0) cmd.target = ActuatorCommand::ALL;
    else if (strcmp(target, "stop") == 0) cmd.target = ActuatorCommand::STOP_ALL;
    else return wrapError(ERR_INVALID_CMD, "Target invalido: pump, fan1, fan2, all, stop");

    if (!ActuatorManager::sendCommand(cmd)) {
        return wrapError(ERR_QUEUE_FULL, "No se pudo enviar comando");
    }

    JsonDocument doc;
    doc["message"] = "Comando enviado";
    doc["target"] = target;
    doc["duration_ms"] = duration > 0 ? duration : g_config.actuatorDefaultDurationMs;
    return wrapSuccess(doc);
}

static String processConfig(const JsonDocument& input) {
    if (input.containsKey("sensor_interval_ms"))
        g_config.sensorReadIntervalMs = input["sensor_interval_ms"].as<uint32_t>();
    if (input.containsKey("actuator_duration_ms"))
        g_config.actuatorDefaultDurationMs = input["actuator_duration_ms"].as<uint32_t>();
    if (input.containsKey("temp_high_threshold"))
        g_config.tempHighThreshold = input["temp_high_threshold"].as<float>();
    if (input.containsKey("temp_low_threshold"))
        g_config.tempLowThreshold = input["temp_low_threshold"].as<float>();
    if (input.containsKey("humidity_low_threshold"))
        g_config.humidityLowThreshold = input["humidity_low_threshold"].as<float>();
    if (input.containsKey("soil_moisture_threshold"))
        g_config.soilMoistureThreshold = input["soil_moisture_threshold"].as<float>();
    if (input.containsKey("auto_mode"))
        g_config.autoMode = input["auto_mode"].as<bool>();

    StorageManager::saveConfig(g_config);

    JsonDocument doc;
    doc["message"] = "Configuracion actualizada";
    return wrapSuccess(doc);
}

static String processWifi(const JsonDocument& input) {
    if (!input.containsKey("ssid")) {
        return wrapError(ERR_INVALID_CMD, "Falta campo 'ssid'");
    }
    const char* ssid = input["ssid"].as<const char*>();
    const char* password = input["password"] | "";

    strlcpy(g_config.wifiSSID, ssid, sizeof(g_config.wifiSSID));
    strlcpy(g_config.wifiPassword, password, sizeof(g_config.wifiPassword));
    StorageManager::saveWiFiCredentials(ssid, password);
    WiFiManager::setCredentials(ssid, password);

    JsonDocument doc;
    doc["message"] = "Credenciales WiFi actualizadas, reconectando...";
    doc["ssid"] = ssid;
    return wrapSuccess(doc);
}

// ============================================================
// WebSocket
// ============================================================

static void handleWSMessage(AsyncWebSocketClient* client, uint8_t* data, size_t len) {
    // Parsear mensaje JSON del cliente
    JsonDocument input;
    DeserializationError err = deserializeJson(input, data, len);
    if (err) {
        client->text(wrapError(ERR_JSON_PARSE, err.c_str()));
        return;
    }

    if (!input.containsKey("type")) {
        client->text(wrapError(ERR_INVALID_CMD, "Falta campo 'type'"));
        return;
    }

    const char* type = input["type"].as<const char*>();
    String response;

    // Construir respuesta con "type" incluido para que el cliente
    // identifique qué respuesta es
    JsonDocument wrapper;

    if (strcmp(type, "get_sensors") == 0) {
        wrapper["type"] = "sensors";
        response = buildSensorsJSON();
    } else if (strcmp(type, "get_status") == 0) {
        wrapper["type"] = "status";
        response = buildStatusJSON();
    } else if (strcmp(type, "get_config") == 0) {
        wrapper["type"] = "config";
        response = buildConfigJSON();
    } else if (strcmp(type, "get_actuators") == 0) {
        wrapper["type"] = "actuators";
        response = buildActuatorsJSON();
    } else if (strcmp(type, "get_errors") == 0) {
        wrapper["type"] = "errors";
        response = buildErrorsJSON();
    } else if (strcmp(type, "get_history") == 0) {
        wrapper["type"] = "history";
        response = buildHistoryJSON();
    } else if (strcmp(type, "control") == 0) {
        wrapper["type"] = "control_result";
        response = processControl(input);
    } else if (strcmp(type, "set_config") == 0) {
        wrapper["type"] = "config_result";
        response = processConfig(input);
    } else if (strcmp(type, "set_wifi") == 0) {
        wrapper["type"] = "wifi_result";
        response = processWifi(input);
    } else if (strcmp(type, "clear_errors") == 0) {
        ErrorManager::clearErrors();
        JsonDocument doc;
        doc["message"] = "Errores limpiados";
        wrapper["type"] = "errors_cleared";
        response = wrapSuccess(doc);
    } else if (strcmp(type, "ping") == 0) {
        wrapper["type"] = "pong";
        JsonDocument doc;
        doc["timestamp"] = millis();
        response = wrapSuccess(doc);
    } else {
        client->text(wrapError(ERR_INVALID_CMD, "Tipo desconocido"));
        return;
    }

    // Re-parsear la respuesta para agregar el campo "type"
    JsonDocument finalDoc;
    deserializeJson(finalDoc, response);
    finalDoc["type"] = wrapper["type"];
    String finalResponse;
    serializeJson(finalDoc, finalResponse);
    client->text(finalResponse);
}

static void onWSEvent(AsyncWebSocket* server, AsyncWebSocketClient* client,
                      AwsEventType type, void* arg, uint8_t* data, size_t len) {
    switch (type) {
        case WS_EVT_CONNECT:
            Serial.printf("[WS] Cliente #%u conectado desde %s\n",
                          client->id(), client->remoteIP().toString().c_str());
            break;
        case WS_EVT_DISCONNECT:
            Serial.printf("[WS] Cliente #%u desconectado\n", client->id());
            break;
        case WS_EVT_DATA: {
            AwsFrameInfo* info = (AwsFrameInfo*)arg;
            if (info->final && info->index == 0 && info->len == len && info->opcode == WS_TEXT) {
                handleWSMessage(client, data, len);
            }
            break;
        }
        case WS_EVT_PONG:
        case WS_EVT_ERROR:
            break;
    }
}

// ============================================================
// Broadcast (llamados desde la tarea principal)
// ============================================================

void APIServer::broadcastSensors() {
    if (ws.count() == 0) return;
    String json = buildSensorsJSON();
    // Inyectar type
    JsonDocument doc;
    deserializeJson(doc, json);
    doc["type"] = "sensors";
    String out;
    serializeJson(doc, out);
    ws.textAll(out);
}

void APIServer::broadcastActuators() {
    if (ws.count() == 0) return;
    String json = buildActuatorsJSON();
    JsonDocument doc;
    deserializeJson(doc, json);
    doc["type"] = "actuators";
    String out;
    serializeJson(doc, out);
    ws.textAll(out);
}

void APIServer::broadcastError(uint8_t code, const char* message) {
    if (ws.count() == 0) return;
    JsonDocument doc;
    doc["type"] = "error_event";
    doc["success"] = true;
    JsonObject data = doc["data"].to<JsonObject>();
    data["code"] = code;
    data["name"] = ErrorManager::codeToString((ErrorCode)code);
    data["message"] = message;
    data["timestamp"] = millis();
    String out;
    serializeJson(doc, out);
    ws.textAll(out);
}

uint8_t APIServer::getClientCount() {
    return ws.count();
}

// ============================================================
// HTTP Handlers (siguen disponibles como fallback/REST)
// ============================================================

static void handleRoot(AsyncWebServerRequest* req) {
    String html = R"rawliteral(
<!DOCTYPE html>
<html><head><meta charset="UTF-8"><title>Invernadero ESP32</title>
<style>
*{box-sizing:border-box;margin:0;padding:0}
body{font-family:'Segoe UI',sans-serif;max-width:700px;margin:0 auto;padding:20px;background:#0f0f23;color:#e0e0e0;}
h1{color:#00d2ff;text-align:center;margin-bottom:20px}
h2{color:#e94560;margin:16px 0 8px}
.card{background:#1a1a3e;border-radius:10px;padding:16px;margin:10px 0;border:1px solid #2a2a5e}
.grid{display:grid;grid-template-columns:1fr 1fr;gap:10px}
.val{font-size:1.5em;color:#00d2ff;font-weight:bold}
.label{color:#888;font-size:0.85em}
.btn{background:#e94560;color:#fff;border:none;padding:10px 20px;border-radius:6px;cursor:pointer;margin:4px;font-size:0.9em}
.btn:hover{background:#ff6b81}
.btn.stop{background:#666}
.btn.stop:hover{background:#888}
.status{display:inline-block;width:10px;height:10px;border-radius:50%;margin-right:6px}
.on{background:#0f0}.off{background:#f00}
#log{background:#111;border-radius:6px;padding:10px;max-height:150px;overflow-y:auto;font-family:monospace;font-size:0.8em;color:#0f0}
</style></head><body>
<h1>🌱 Invernadero ESP32</h1>

<div class="card"><h2>Sensores</h2>
<div class="grid">
  <div><div class="label">Temp LM35</div><div class="val" id="t1">--°C</div></div>
  <div><div class="label">Temp DHT</div><div class="val" id="t2">--°C</div></div>
  <div><div class="label">Humedad</div><div class="val" id="h">--%</div></div>
  <div><div class="label">Suelo</div><div class="val" id="s">--%</div></div>
</div></div>

<div class="card"><h2>Actuadores</h2>
<div>
  <span class="status off" id="ps"></span>Bomba <span id="pt"></span>
  <span class="status off" id="f1s"></span>Fan1 <span id="f1t"></span>
  <span class="status off" id="f2s"></span>Fan2 <span id="f2t"></span>
</div>
<div style="margin-top:10px">
  <button class="btn" onclick="cmd('pump')">Bomba</button>
  <button class="btn" onclick="cmd('fan1')">Fan1</button>
  <button class="btn" onclick="cmd('fan2')">Fan2</button>
  <button class="btn" onclick="cmd('all')">Todo</button>
  <button class="btn stop" onclick="cmd('stop')">STOP</button>
</div></div>

<div class="card"><h2>Estado</h2>
<div id="st">Conectando...</div></div>

<div class="card"><h2>Log</h2><div id="log"></div></div>

<script>
let ws;
function connect(){
  ws=new WebSocket('ws://'+location.host+'/ws');
  ws.onopen=()=>{log('WS conectado');send({type:'get_sensors'});send({type:'get_actuators'})};
  ws.onclose=()=>{log('WS desconectado, reconectando...');setTimeout(connect,2000)};
  ws.onmessage=(e)=>{
    const m=JSON.parse(e.data);
    if(m.type==='sensors'&&m.data){
      const d=m.data;
      el('t1').textContent=(d.temperature_lm35!==null?d.temperature_lm35.toFixed(1):'--')+'°C';
      el('t2').textContent=(d.temperature_dht!==null?d.temperature_dht.toFixed(1):'--')+'°C';
      el('h').textContent=(d.humidity!==null?d.humidity.toFixed(1):'--')+'%';
      el('s').textContent=(d.soil_moisture!==null?d.soil_moisture.toFixed(1):'--')+'%';
    }
    if(m.type==='actuators'&&m.data){
      const d=m.data;
      setAct('ps','pt',d.pump);setAct('f1s','f1t',d.fan1);setAct('f2s','f2t',d.fan2);
    }
    if(m.type==='error_event')log('ERROR: '+m.data.message);
    if(m.type==='control_result'&&m.data)log('CMD: '+m.data.message);
  };
}
function el(id){return document.getElementById(id)}
function send(obj){ws&&ws.readyState===1&&ws.send(JSON.stringify(obj))}
function cmd(t){send({type:'control',target:t})}
function setAct(sid,tid,d){
  el(sid).className='status '+(d.active?'on':'off');
  el(tid).textContent=d.active?(d.remaining_ms/1000).toFixed(1)+'s':'';
}
function log(t){const l=el('log');l.innerHTML+='['+new Date().toLocaleTimeString()+'] '+t+'<br>';l.scrollTop=l.scrollHeight}
connect();
</script></body></html>
)rawliteral";
    req->send(200, "text/html", html);
}

static void handleCORS(AsyncWebServerRequest* req) {
    AsyncWebServerResponse* resp = req->beginResponse(204);
    resp->addHeader("Access-Control-Allow-Origin", "*");
    resp->addHeader("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
    resp->addHeader("Access-Control-Allow-Headers", "Content-Type");
    req->send(resp);
}

// ============================================================
// Inicialización y tarea
// ============================================================

void APIServer::init() {
    // WebSocket
    ws.onEvent(onWSEvent);
    server.addHandler(&ws);

    // Página principal con dashboard en vivo
    server.on("/", HTTP_GET, handleRoot);

    // --- REST endpoints (GET) ---
    server.on("/api/sensors", HTTP_GET, [](AsyncWebServerRequest* req) {
        sendJSON(req, 200, buildSensorsJSON());
    });
    server.on("/api/status", HTTP_GET, [](AsyncWebServerRequest* req) {
        sendJSON(req, 200, buildStatusJSON());
    });
    server.on("/api/config", HTTP_GET, [](AsyncWebServerRequest* req) {
        sendJSON(req, 200, buildConfigJSON());
    });
    server.on("/api/actuators", HTTP_GET, [](AsyncWebServerRequest* req) {
        sendJSON(req, 200, buildActuatorsJSON());
    });
    server.on("/api/errors", HTTP_GET, [](AsyncWebServerRequest* req) {
        sendJSON(req, 200, buildErrorsJSON());
    });
    server.on("/api/history", HTTP_GET, [](AsyncWebServerRequest* req) {
        sendJSON(req, 200, buildHistoryJSON());
    });

    // --- REST endpoints (POST con body) ---
    server.on("/api/control", HTTP_POST,
        [](AsyncWebServerRequest* req) {},  // handler vacío (body en onBody)
        nullptr,
        [](AsyncWebServerRequest* req, uint8_t* data, size_t len, size_t index, size_t total) {
            JsonDocument input;
            if (deserializeJson(input, data, len)) {
                sendJSON(req, 400, wrapError(ERR_JSON_PARSE, "JSON invalido"));
                return;
            }
            sendJSON(req, 200, processControl(input));
        });

    server.on("/api/config", HTTP_POST,
        [](AsyncWebServerRequest* req) {},
        nullptr,
        [](AsyncWebServerRequest* req, uint8_t* data, size_t len, size_t index, size_t total) {
            JsonDocument input;
            if (deserializeJson(input, data, len)) {
                sendJSON(req, 400, wrapError(ERR_JSON_PARSE, "JSON invalido"));
                return;
            }
            sendJSON(req, 200, processConfig(input));
        });

    server.on("/api/wifi", HTTP_POST,
        [](AsyncWebServerRequest* req) {},
        nullptr,
        [](AsyncWebServerRequest* req, uint8_t* data, size_t len, size_t index, size_t total) {
            JsonDocument input;
            if (deserializeJson(input, data, len)) {
                sendJSON(req, 400, wrapError(ERR_JSON_PARSE, "JSON invalido"));
                return;
            }
            sendJSON(req, 200, processWifi(input));
        });

    server.on("/api/errors/clear", HTTP_POST, [](AsyncWebServerRequest* req) {
        ErrorManager::clearErrors();
        JsonDocument doc;
        doc["message"] = "Errores limpiados";
        sendJSON(req, 200, wrapSuccess(doc));
    });

    // CORS preflight
    server.on("/api/sensors",      HTTP_OPTIONS, handleCORS);
    server.on("/api/status",       HTTP_OPTIONS, handleCORS);
    server.on("/api/config",       HTTP_OPTIONS, handleCORS);
    server.on("/api/actuators",    HTTP_OPTIONS, handleCORS);
    server.on("/api/errors",       HTTP_OPTIONS, handleCORS);
    server.on("/api/history",      HTTP_OPTIONS, handleCORS);
    server.on("/api/control",      HTTP_OPTIONS, handleCORS);
    server.on("/api/wifi",         HTTP_OPTIONS, handleCORS);
    server.on("/api/errors/clear", HTTP_OPTIONS, handleCORS);

    // 404
    server.onNotFound([](AsyncWebServerRequest* req) {
        sendJSON(req, 404, wrapError(ERR_INVALID_CMD, "Endpoint no encontrado"));
    });

    server.begin();
    Serial.println("[API] Servidor HTTP + WebSocket iniciado en puerto 80");
}

void APIServer::taskFunction(void* param) {
    for (;;) {
        // Limpiar clientes WS desconectados
        ws.cleanupClients();

        // Broadcast automático de sensores a todos los clientes WS
        if (ws.count() > 0) {
            broadcastSensors();
            broadcastActuators();
        }

        // Broadcast cada intervalo de lectura de sensores
        vTaskDelay(pdMS_TO_TICKS(g_config.sensorReadIntervalMs));
    }
}

void APIServer::stop() {
    ws.closeAll();
    server.end();
    Serial.println("[API] Servidor detenido");
}
