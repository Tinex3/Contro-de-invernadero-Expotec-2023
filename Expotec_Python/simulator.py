"""Simulador ESP32 — Servidor FastAPI que replica toda la API del invernadero."""

import asyncio
import json
import math
import os
import random
import time
from collections import deque
from contextlib import asynccontextmanager

from fastapi import FastAPI, WebSocket, WebSocketDisconnect
from fastapi.middleware.cors import CORSMiddleware
from pydantic import BaseModel


# ── Estado simulado ───────────────────────────────────────────

class SimState:
    def __init__(self):
        self.start_time = time.time()
        self.config = {
            "sensor_interval_ms": 500,
            "actuator_duration_ms": 5000,
            "temp_high_threshold": 35.0,
            "temp_low_threshold": 10.0,
            "humidity_low_threshold": 40.0,
            "soil_moisture_threshold": 30.0,
            "auto_mode": False,
            "wifi_ssid": "SimulatedNetwork",
        }
        self.actuators = {
            "pump": {"active": False, "remaining_ms": 0, "end_time": 0},
            "fan1": {"active": False, "remaining_ms": 0, "end_time": 0},
            "fan2": {"active": False, "remaining_ms": 0, "end_time": 0},
        }
        self.error_log: deque[dict] = deque(maxlen=32)
        self.error_flags = 0
        self.history: deque[dict] = deque(maxlen=30)
        self.wifi_ssid = "SimulatedNetwork"
        self.wifi_password = os.environ.get("EXPOTEC_SIM_WIFI_PASSWORD", "")
        self._base_temp = 24.0
        self._base_humidity = 60.0
        self._base_soil = 45.0

    def uptime_ms(self) -> int:
        return int((time.time() - self.start_time) * 1000)

    def _simulate_sensor_drift(self) -> dict:
        """Genera lecturas realistas con variación sinusoidal + ruido."""
        t = time.time()
        cycle = math.sin(t / 30)  # ciclo de ~1 min
        noise = lambda: random.gauss(0, 0.3)

        # Si la bomba está activa, la humedad del suelo sube
        soil_boost = 5.0 if self.actuators["pump"]["active"] else 0
        # Si los ventiladores están activos, la temperatura baja
        fan_active = self.actuators["fan1"]["active"] or self.actuators["fan2"]["active"]
        temp_drop = -2.0 if fan_active else 0

        temp_lm35 = round(self._base_temp + cycle * 3 + temp_drop + noise(), 1)
        temp_dht = round(temp_lm35 + random.gauss(0, 0.5), 1)
        humidity = round(self._base_humidity + cycle * 5 + noise(), 1)
        soil = round(self._base_soil + cycle * 4 + soil_boost + noise(), 1)
        soil = max(0, min(100, soil))
        humidity = max(0, min(100, humidity))

        # Simular fallo aleatorio (1% probabilidad)
        valid = True
        if random.random() < 0.01:
            valid = False
            temp_dht = None
            self._add_error(1, "Fallo lectura DHT11", "Fallo lectura DHT11")

        return {
            "temperature_lm35": temp_lm35,
            "temperature_dht": temp_dht,
            "humidity": humidity,
            "soil_moisture": soil,
            "timestamp": self.uptime_ms(),
            "valid": valid,
        }

    def read_sensors(self) -> dict:
        reading = self._simulate_sensor_drift()
        self.history.append(reading)
        self._check_auto_mode(reading)
        return reading

    def _check_auto_mode(self, reading: dict):
        if not self.config["auto_mode"]:
            return
        # Auto: activar ventiladores si temp alta
        if reading["temperature_lm35"] and reading["temperature_lm35"] > self.config["temp_high_threshold"]:
            self._activate("fan1", self.config["actuator_duration_ms"])
            self._activate("fan2", self.config["actuator_duration_ms"])
        # Auto: activar bomba si suelo seco
        if reading["soil_moisture"] is not None and reading["soil_moisture"] < self.config["soil_moisture_threshold"]:
            self._activate("pump", self.config["actuator_duration_ms"])

    def _activate(self, name: str, duration_ms: int):
        now = time.time()
        self.actuators[name]["active"] = True
        self.actuators[name]["end_time"] = now + duration_ms / 1000
        self.actuators[name]["remaining_ms"] = duration_ms

    def _add_error(self, code: int, name: str, message: str):
        self.error_flags |= (1 << code)
        self.error_log.append({
            "code": code,
            "name": name,
            "message": message,
            "timestamp": self.uptime_ms(),
        })

    def update_actuators(self):
        now = time.time()
        for act in self.actuators.values():
            if act["active"]:
                remaining = act["end_time"] - now
                if remaining <= 0:
                    act["active"] = False
                    act["remaining_ms"] = 0
                else:
                    act["remaining_ms"] = int(remaining * 1000)

    def get_actuator_state(self) -> dict:
        self.update_actuators()
        return {
            name: {"active": a["active"], "remaining_ms": a["remaining_ms"]}
            for name, a in self.actuators.items()
        }

    def control(self, target: str, duration_ms: int) -> dict | None:
        if duration_ms <= 0:
            duration_ms = self.config["actuator_duration_ms"]

        if target == "stop":
            for act in self.actuators.values():
                act["active"] = False
                act["remaining_ms"] = 0
                act["end_time"] = 0
            return {"message": "Comando enviado", "target": "stop", "duration_ms": 0}

        targets = []
        if target == "all":
            targets = ["pump", "fan1", "fan2"]
        elif target in self.actuators:
            targets = [target]
        else:
            return None

        for t in targets:
            self._activate(t, duration_ms)

        return {"message": "Comando enviado", "target": target, "duration_ms": duration_ms}

    def get_status(self) -> dict:
        return {
            "uptime_ms": self.uptime_ms(),
            "uptime_s": self.uptime_ms() // 1000,
            "free_heap": random.randint(200000, 260000),
            "wifi_connected": True,
            "wifi_ip": "192.168.1.50",
            "wifi_ssid": self.wifi_ssid,
            "wifi_rssi": random.randint(-60, -30),
            "ap_mode": False,
            "auto_mode": self.config["auto_mode"],
            "error_flags": self.error_flags,
        }


state = SimState()
ws_clients: list[WebSocket] = []


# ── Broadcast task ────────────────────────────────────────────

async def broadcast_loop():
    while True:
        await asyncio.sleep(state.config["sensor_interval_ms"] / 1000)
        reading = state.read_sensors()
        sensor_msg = json.dumps({"type": "sensors", "success": True, "data": reading, "error": None})
        act_msg = json.dumps({"type": "actuators", "success": True, "data": state.get_actuator_state(), "error": None})
        for ws in list(ws_clients):
            try:
                await ws.send_text(sensor_msg)
                await ws.send_text(act_msg)
            except Exception:
                ws_clients.remove(ws)


@asynccontextmanager
async def lifespan(app: FastAPI):
    task = asyncio.create_task(broadcast_loop())
    yield
    task.cancel()


# ── FastAPI ───────────────────────────────────────────────────

app = FastAPI(title="ESP32 Invernadero Simulator", lifespan=lifespan)
app.add_middleware(CORSMiddleware, allow_origins=["*"], allow_methods=["*"], allow_headers=["*"])


def ok(data: dict) -> dict:
    return {"success": True, "data": data, "error": None}


def err(code: int, name: str, message: str) -> dict:
    return {"success": False, "data": None, "error": {"code": code, "name": name, "message": message}}


# ── REST Endpoints ────────────────────────────────────────────

@app.get("/api/sensors")
def api_sensors():
    return ok(state.read_sensors())


@app.get("/api/history")
def api_history():
    readings = list(state.history)
    return ok({"count": len(readings), "readings": readings})


@app.get("/api/status")
def api_status():
    return ok(state.get_status())


@app.get("/api/config")
def api_config():
    return ok(dict(state.config))


class ConfigUpdate(BaseModel):
    sensor_interval_ms: int | None = None
    actuator_duration_ms: int | None = None
    temp_high_threshold: float | None = None
    temp_low_threshold: float | None = None
    humidity_low_threshold: float | None = None
    soil_moisture_threshold: float | None = None
    auto_mode: bool | None = None


@app.post("/api/config")
def api_config_update(body: ConfigUpdate):
    for field, value in body.model_dump(exclude_none=True).items():
        if field in state.config:
            state.config[field] = value
    return ok({"message": "Configuracion actualizada"})


@app.get("/api/actuators")
def api_actuators():
    return ok(state.get_actuator_state())


class ControlCommand(BaseModel):
    target: str
    duration_ms: int = 0


@app.post("/api/control")
def api_control(body: ControlCommand):
    result = state.control(body.target, body.duration_ms)
    if result is None:
        return err(12, "Comando invalido", f"Target '{body.target}' no reconocido")
    return ok(result)


class WifiUpdate(BaseModel):
    ssid: str
    password: str = ""


@app.post("/api/wifi")
def api_wifi(body: WifiUpdate):
    state.wifi_ssid = body.ssid
    state.wifi_password = body.password
    state.config["wifi_ssid"] = body.ssid
    return ok({"message": "Credenciales WiFi actualizadas, reconectando...", "ssid": body.ssid})


@app.get("/api/errors")
def api_errors():
    return ok({"active_flags": state.error_flags, "log": list(state.error_log)})


@app.post("/api/errors/clear")
def api_errors_clear():
    state.error_flags = 0
    state.error_log.clear()
    return ok({"message": "Errores limpiados"})


# ── WebSocket ─────────────────────────────────────────────────

@app.websocket("/ws")
async def websocket_endpoint(ws: WebSocket):
    await ws.accept()
    ws_clients.append(ws)
    try:
        while True:
            raw = await ws.receive_text()
            try:
                msg = json.loads(raw)
            except json.JSONDecodeError:
                await ws.send_text(json.dumps(err(11, "Error parseando JSON", "JSON invalido")))
                continue

            msg_type = msg.get("type", "")
            response = None

            if msg_type == "get_sensors":
                response = {"type": "sensors", **ok(state.read_sensors())}
            elif msg_type == "get_status":
                response = {"type": "status", **ok(state.get_status())}
            elif msg_type == "get_config":
                response = {"type": "config", **ok(dict(state.config))}
            elif msg_type == "get_actuators":
                response = {"type": "actuators", **ok(state.get_actuator_state())}
            elif msg_type == "get_errors":
                response = {"type": "errors", **ok({"active_flags": state.error_flags, "log": list(state.error_log)})}
            elif msg_type == "get_history":
                readings = list(state.history)
                response = {"type": "history", **ok({"count": len(readings), "readings": readings})}
            elif msg_type == "control":
                result = state.control(msg.get("target", ""), msg.get("duration_ms", 0))
                if result:
                    response = {"type": "control_result", **ok(result)}
                else:
                    response = {"type": "control_result", **err(12, "Comando invalido", "Target no reconocido")}
            elif msg_type == "set_config":
                for key in state.config:
                    if key in msg:
                        state.config[key] = msg[key]
                response = {"type": "config_result", **ok({"message": "Configuracion actualizada"})}
            elif msg_type == "set_wifi":
                state.wifi_ssid = msg.get("ssid", state.wifi_ssid)
                state.wifi_password = msg.get("password", "")
                state.config["wifi_ssid"] = state.wifi_ssid
                response = {"type": "wifi_result", **ok({"message": "Credenciales WiFi actualizadas", "ssid": state.wifi_ssid})}
            elif msg_type == "clear_errors":
                state.error_flags = 0
                state.error_log.clear()
                response = {"type": "errors_cleared", **ok({"message": "Errores limpiados"})}
            elif msg_type == "ping":
                response = {"type": "pong", "timestamp": state.uptime_ms()}
            else:
                response = {"type": "error_event", **err(12, "Comando invalido", f"Tipo '{msg_type}' no reconocido")}

            if response:
                await ws.send_text(json.dumps(response))

    except WebSocketDisconnect:
        pass
    finally:
        if ws in ws_clients:
            ws_clients.remove(ws)


if __name__ == "__main__":
    import uvicorn
    uvicorn.run(app, host="0.0.0.0", port=8080)
