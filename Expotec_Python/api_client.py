import json
import threading
import time
import requests
import websocket


class GreenhouseAPI:
    """Cliente REST + WebSocket para el invernadero ESP32."""

    def __init__(self, host: str):
        self.host = host.rstrip("/")
        self.base_url = f"http://{self.host}"
        self.ws_url = f"ws://{self.host}/ws"
        self._ws: websocket.WebSocketApp | None = None
        self._ws_thread: threading.Thread | None = None
        self._callbacks: dict[str, list] = {}
        self._connected = False
        self._should_reconnect = True

    # ── REST API ──────────────────────────────────────────────

    def _get(self, endpoint: str) -> dict:
        resp = requests.get(f"{self.base_url}{endpoint}", timeout=2)
        resp.raise_for_status()
        return resp.json()

    def _post(self, endpoint: str, data: dict | None = None) -> dict:
        resp = requests.post(
            f"{self.base_url}{endpoint}",
            json=data,
            timeout=2,
        )
        resp.raise_for_status()
        return resp.json()

    def get_sensors(self) -> dict:
        return self._get("/api/sensors")

    def get_history(self) -> dict:
        return self._get("/api/history")

    def get_status(self) -> dict:
        return self._get("/api/status")

    def get_config(self) -> dict:
        return self._get("/api/config")

    def set_config(self, **kwargs) -> dict:
        return self._post("/api/config", kwargs)

    def get_actuators(self) -> dict:
        return self._get("/api/actuators")

    def control(self, target: str, duration_ms: int = 0) -> dict:
        payload = {"target": target}
        if duration_ms > 0:
            payload["duration_ms"] = duration_ms
        return self._post("/api/control", payload)

    def set_wifi(self, ssid: str, password: str = "") -> dict:
        payload = {"ssid": ssid}
        if password:
            payload["password"] = password
        return self._post("/api/wifi", payload)

    def get_errors(self) -> dict:
        return self._get("/api/errors")

    def clear_errors(self) -> dict:
        return self._post("/api/errors/clear")

    # ── WebSocket ─────────────────────────────────────────────

    def on(self, event_type: str, callback):
        """Registrar callback para un tipo de mensaje WS.

        Tipos: sensors, actuators, status, config, errors, history,
               control_result, config_result, wifi_result, errors_cleared,
               error_event, pong, connected, disconnected
        """
        self._callbacks.setdefault(event_type, []).append(callback)

    def _fire(self, event_type: str, data):
        for cb in self._callbacks.get(event_type, []):
            try:
                cb(data)
            except Exception:
                pass

    def _on_open(self, ws):
        self._connected = True
        self._fire("connected", None)

    def _on_close(self, ws, close_status_code, close_msg):
        self._connected = False
        self._fire("disconnected", None)
        if self._should_reconnect:
            time.sleep(2)
            self._start_ws()

    def _on_error(self, ws, error):
        pass

    def _on_message(self, ws, message):
        try:
            msg = json.loads(message)
        except json.JSONDecodeError:
            return
        msg_type = msg.get("type", "unknown")
        self._fire(msg_type, msg)

    def _start_ws(self):
        self._ws = websocket.WebSocketApp(
            self.ws_url,
            on_open=self._on_open,
            on_close=self._on_close,
            on_error=self._on_error,
            on_message=self._on_message,
        )
        self._ws_thread = threading.Thread(
            target=self._ws.run_forever,
            daemon=True,
        )
        self._ws_thread.start()

    def connect_ws(self):
        """Iniciar conexión WebSocket con auto-reconexión."""
        self._should_reconnect = True
        self._start_ws()

    def disconnect_ws(self):
        """Cerrar WebSocket y detener reconexión."""
        self._should_reconnect = False
        if self._ws:
            self._ws.close()

    def ws_send(self, msg_type: str, **kwargs):
        """Enviar mensaje por WebSocket."""
        if self._ws and self._connected:
            payload = {"type": msg_type, **kwargs}
            self._ws.send(json.dumps(payload))

    @property
    def is_connected(self) -> bool:
        return self._connected
