# Invernadero ESP32 — Documentación API REST + WebSocket

**Base URL:** `http://<IP_ESP32>/`
**WebSocket:** `ws://<IP_ESP32>/ws`
**Content-Type:** `application/json`
**CORS:** Habilitado para todos los orígenes
**Dashboard:** Acceder a `http://<IP_ESP32>/` para el panel en vivo

## Formato de respuesta

Todas las respuestas siguen este formato:

```json
{
  "success": true | false,
  "data": { ... },
  "error": null | { "code": 12, "name": "Comando invalido", "message": "..." }
}
```

---

## Endpoints

### `GET /api/sensors`

Lectura actual de todos los sensores.

**Respuesta:**

```json
{
  "success": true,
  "data": {
    "temperature_lm35": 24.5,
    "temperature_dht": 23.0,
    "humidity": 65.2,
    "soil_moisture": 48.3,
    "timestamp": 123456,
    "valid": true
  }
}
```

| Campo | Tipo | Descripción |
|-------|------|-------------|
| `temperature_lm35` | `float\|null` | Temperatura en °C (sensor LM35). `null` si fallo de lectura |
| `temperature_dht` | `float\|null` | Temperatura en °C (sensor DHT11). `null` si fallo |
| `humidity` | `float\|null` | Humedad relativa en %. `null` si fallo |
| `soil_moisture` | `float\|null` | Humedad del suelo en %. `null` si fallo |
| `timestamp` | `uint32` | Milisegundos desde el arranque (millis()) |
| `valid` | `bool` | `false` si algún sensor falló en esta lectura |

---

### `GET /api/history`

Últimas 30 lecturas del buffer circular (≈15 segundos a 500ms).

**Respuesta:**

```json
{
  "success": true,
  "data": {
    "count": 30,
    "readings": [
      {
        "temperature_lm35": 24.1,
        "temperature_dht": 23.0,
        "humidity": 65.0,
        "soil_moisture": 48.0,
        "timestamp": 120000,
        "valid": true
      }
    ]
  }
}
```

| Campo | Tipo | Descripción |
|-------|------|-------------|
| `count` | `uint16` | Cantidad de lecturas devueltas |
| `readings` | `array` | Array de objetos con el mismo formato que `/api/sensors` |

---

### `GET /api/status`

Estado general del sistema.

**Respuesta:**

```json
{
  "success": true,
  "data": {
    "uptime_ms": 3600000,
    "uptime_s": 3600,
    "free_heap": 245000,
    "wifi_connected": true,
    "wifi_ip": "192.168.1.50",
    "wifi_ssid": "MiRed",
    "wifi_rssi": -45,
    "ap_mode": false,
    "auto_mode": false,
    "error_flags": 0
  }
}
```

| Campo | Tipo | Descripción |
|-------|------|-------------|
| `uptime_ms` | `uint32` | Tiempo desde arranque en milisegundos |
| `uptime_s` | `uint32` | Tiempo desde arranque en segundos |
| `free_heap` | `uint32` | Bytes libres de RAM |
| `wifi_connected` | `bool` | Conexión WiFi activa |
| `wifi_ip` | `string` | Dirección IP (STA o AP) |
| `wifi_ssid` | `string` | Nombre de la red conectada o AP |
| `wifi_rssi` | `int` | Fuerza de señal en dBm |
| `ap_mode` | `bool` | `true` si está en modo Access Point |
| `auto_mode` | `bool` | `true` si el control automático está activo |
| `error_flags` | `uint16` | Bitmask de errores activos |

---

### `GET /api/config`

Configuración actual del invernadero.

**Respuesta:**

```json
{
  "success": true,
  "data": {
    "sensor_interval_ms": 500,
    "actuator_duration_ms": 5000,
    "temp_high_threshold": 35.0,
    "temp_low_threshold": 10.0,
    "humidity_low_threshold": 40.0,
    "soil_moisture_threshold": 30.0,
    "auto_mode": false,
    "wifi_ssid": "MiRed"
  }
}
```

| Campo | Tipo | Descripción |
|-------|------|-------------|
| `sensor_interval_ms` | `uint32` | Intervalo de lectura de sensores en ms |
| `actuator_duration_ms` | `uint32` | Duración por defecto de actuadores en ms |
| `temp_high_threshold` | `float` | °C para activar ventiladores (modo auto) |
| `temp_low_threshold` | `float` | °C alerta temperatura baja |
| `humidity_low_threshold` | `float` | % alerta humedad baja |
| `soil_moisture_threshold` | `float` | % para activar bomba (modo auto) |
| `auto_mode` | `bool` | Control automático por umbrales |
| `wifi_ssid` | `string` | SSID WiFi configurado |

---

### `POST /api/config`

Actualizar configuración. Solo se modifican los campos enviados. Se persiste en NVS automáticamente.

**Body (todos los campos son opcionales):**

```json
{
  "sensor_interval_ms": 1000,
  "actuator_duration_ms": 10000,
  "temp_high_threshold": 32.0,
  "temp_low_threshold": 12.0,
  "humidity_low_threshold": 45.0,
  "soil_moisture_threshold": 25.0,
  "auto_mode": true
}
```

**Respuesta:**

```json
{
  "success": true,
  "data": { "message": "Configuracion actualizada" }
}
```

---

### `GET /api/actuators`

Estado actual de la bomba y los ventiladores.

**Respuesta:**

```json
{
  "success": true,
  "data": {
    "pump": { "active": true, "remaining_ms": 3200 },
    "fan1": { "active": false, "remaining_ms": 0 },
    "fan2": { "active": false, "remaining_ms": 0 }
  }
}
```

| Campo | Tipo | Descripción |
|-------|------|-------------|
| `active` | `bool` | Si el actuador está encendido |
| `remaining_ms` | `int32` | Milisegundos restantes antes de apagarse |

---

### `POST /api/control`

Enviar comando a un actuador.

**Body:**

```json
{
  "target": "pump",
  "duration_ms": 8000
}
```

| Campo | Tipo | Requerido | Descripción |
|-------|------|-----------|-------------|
| `target` | `string` | **Sí** | Actuador objetivo (ver tabla abajo) |
| `duration_ms` | `uint32` | No | Duración en ms. `0` o ausente = usar duración por defecto |

**Valores de `target`:**

| Valor | Acción |
|-------|--------|
| `pump` | Activa la bomba de agua |
| `fan1` | Activa ventilador 1 |
| `fan2` | Activa ventilador 2 |
| `all` | Activa bomba + ambos ventiladores |
| `stop` | Detiene todo inmediatamente |

**Respuesta exitosa:**

```json
{
  "success": true,
  "data": { "message": "Comando enviado", "target": "pump", "duration_ms": 8000 }
}
```

**Error (cola llena):**

```json
{
  "success": false,
  "data": null,
  "error": { "code": 9, "name": "Cola de comandos llena", "message": "No se pudo enviar comando" }
}
```

---

### `POST /api/wifi`

Cambiar credenciales WiFi. Se persisten en NVS y reconecta automáticamente.

**Body:**

```json
{
  "ssid": "NuevaRed",
  "password": ""
}
```

| Campo | Tipo | Requerido | Descripción |
|-------|------|-----------|-------------|
| `ssid` | `string` | **Sí** | Nombre de la red WiFi |
| `password` | `string` | No | Contraseña. Omitir o `""` para redes abiertas |

**Respuesta:**

```json
{
  "success": true,
  "data": { "message": "Credenciales WiFi actualizadas, reconectando...", "ssid": "NuevaRed" }
}
```

---

### `GET /api/errors`

Log de errores del sistema (buffer circular de 32 entradas).

**Respuesta:**

```json
{
  "success": true,
  "data": {
    "active_flags": 5,
    "log": [
      {
        "code": 1,
        "name": "Fallo lectura DHT11",
        "message": "Fallo lectura DHT11",
        "timestamp": 45000
      }
    ]
  }
}
```

| Campo | Tipo | Descripción |
|-------|------|-------------|
| `active_flags` | `uint16` | Bitmask de errores que han ocurrido |
| `log` | `array` | Entradas del log de errores |
| `log[].code` | `uint8` | Código numérico del error |
| `log[].name` | `string` | Nombre legible del error |
| `log[].message` | `string` | Mensaje detallado |
| `log[].timestamp` | `uint32` | millis() cuando ocurrió |

---

### `POST /api/errors/clear`

Limpia todos los errores activos y el log.

**Body:** Ninguno

**Respuesta:**

```json
{
  "success": true,
  "data": { "message": "Errores limpiados" }
}
```

---

## Códigos de error

| Código | Hex | Nombre |
|--------|-----|--------|
| 0 | `0x00` | Sin error |
| 1 | `0x01` | Fallo lectura DHT11 |
| 2 | `0x02` | LM35 fuera de rango |
| 3 | `0x03` | Fallo lectura humedad tierra |
| 4 | `0x04` | Sin conexión WiFi |
| 5 | `0x05` | Conexión WiFi perdida |
| 6 | `0x06` | Fallo lectura NVS |
| 7 | `0x07` | Fallo escritura NVS |
| 8 | `0x08` | Actuador no responde |
| 9 | `0x09` | Cola de comandos llena |
| 10 | `0x0A` | Timeout mutex |
| 11 | `0x0B` | Error parseando JSON |
| 12 | `0x0C` | Comando inválido |
| 13 | `0x0D` | Fallo inicialización sensor |
| 14 | `0x0E` | Fallo creación de tarea |

---

## Modo Access Point (Fallback)

Si no hay credenciales WiFi configuradas o la conexión falla, el ESP32 crea automáticamente un punto de acceso:

| Parámetro | Valor |
|-----------|-------|
| SSID | `Invernadero-ESP32` |
| Password | `invernadero123` |
| IP | `192.168.4.1` |

Conectarse al AP y usar `POST /api/wifi` para configurar la red WiFi deseada.

---

## LED de estado

| Patrón | Significado |
|--------|-------------|
| Fijo encendido | Sistema OK |
| Parpadeo lento (500ms) | Sin conexión WiFi |
| Parpadeo rápido (100ms) | Errores activos |

---

## WebSocket (`ws://<IP>/ws`)

Conexión bidireccional en tiempo real. El servidor envía **broadcast automático** de sensores y actuadores a todos los clientes conectados cada vez que se lee un sensor (por defecto cada 500ms).

### Conexión

```javascript
const ws = new WebSocket('ws://192.168.1.50/ws');

ws.onopen = () => console.log('Conectado');
ws.onclose = () => setTimeout(() => connect(), 2000); // Auto-reconexión
ws.onmessage = (e) => {
  const msg = JSON.parse(e.data);
  console.log(msg.type, msg.data);
};
```

### Mensajes del cliente → servidor

Enviar un JSON con campo `type` obligatorio:

```javascript
ws.send(JSON.stringify({ type: 'get_sensors' }));
```

| `type` | Descripción | Campos adicionales |
|--------|-------------|---------------------|
| `get_sensors` | Solicitar lectura actual de sensores | — |
| `get_status` | Estado del sistema | — |
| `get_config` | Configuración actual | — |
| `get_actuators` | Estado de actuadores | — |
| `get_errors` | Log de errores | — |
| `get_history` | Historial de lecturas | — |
| `control` | Controlar actuador | `target`, `duration_ms` (opcional) |
| `set_config` | Actualizar configuración | Campos de config (parcial) |
| `set_wifi` | Cambiar credenciales WiFi | `ssid`, `password` (opcional) |
| `clear_errors` | Limpiar errores | — |
| `ping` | Latencia/keepalive | — |

#### Ejemplos

```javascript
// Activar bomba por 8 segundos
ws.send(JSON.stringify({ type: 'control', target: 'pump', duration_ms: 8000 }));

// Detener todo
ws.send(JSON.stringify({ type: 'control', target: 'stop' }));

// Cambiar umbral de temperatura
ws.send(JSON.stringify({ type: 'set_config', temp_high_threshold: 32.0 }));

// Configurar WiFi
ws.send(JSON.stringify({ type: 'set_wifi', ssid: 'MiRed', password: '' }));

// Ping
ws.send(JSON.stringify({ type: 'ping' }));
```

### Mensajes del servidor → cliente

Todos los mensajes incluyen un campo `type` para identificarlos:

| `type` | Cuándo se envía | Descripción |
|--------|-----------------|-------------|
| `sensors` | Automático (broadcast) + bajo petición | Datos de sensores |
| `actuators` | Automático (broadcast) + bajo petición | Estado de actuadores |
| `status` | Bajo petición | Estado del sistema |
| `config` | Bajo petición | Configuración actual |
| `errors` | Bajo petición | Log de errores |
| `history` | Bajo petición | Historial de lecturas |
| `control_result` | Respuesta a `control` | Resultado del comando |
| `config_result` | Respuesta a `set_config` | Confirmación |
| `wifi_result` | Respuesta a `set_wifi` | Confirmación |
| `errors_cleared` | Respuesta a `clear_errors` | Confirmación |
| `error_event` | Automático | Error ocurrido en el sistema |
| `pong` | Respuesta a `ping` | Timestamp del servidor |

#### Ejemplo de mensaje broadcast recibido

```json
{
  "type": "sensors",
  "success": true,
  "data": {
    "temperature_lm35": 24.5,
    "temperature_dht": 23.0,
    "humidity": 65.2,
    "soil_moisture": 48.3,
    "timestamp": 123456,
    "valid": true
  },
  "error": null
}
```

#### Ejemplo de error_event recibido

```json
{
  "type": "error_event",
  "success": true,
  "data": {
    "code": 1,
    "name": "Fallo lectura DHT11",
    "message": "Fallo lectura DHT11",
    "timestamp": 45000
  }
}
```

### Dashboard integrado

Accediendo a `http://<IP>/` desde el navegador se obtiene un dashboard en vivo que:
- Muestra lecturas de sensores en tiempo real via WebSocket
- Muestra estado de actuadores con indicador LED
- Permite controlar bomba y ventiladores con botones
- Auto-reconecta si se pierde la conexión
- Muestra log de eventos y errores

---

## Ejemplos con cURL (REST)

```bash
# Leer sensores
curl http://192.168.1.50/api/sensors

# Activar bomba por 10 segundos
curl -X POST http://192.168.1.50/api/control \
  -H "Content-Type: application/json" \
  -d '{"target":"pump","duration_ms":10000}'

# Detener todo
curl -X POST http://192.168.1.50/api/control \
  -H "Content-Type: application/json" \
  -d '{"target":"stop"}'

# Activar modo automático
curl -X POST http://192.168.1.50/api/config \
  -H "Content-Type: application/json" \
  -d '{"auto_mode":true,"temp_high_threshold":33.0}'

# Configurar WiFi
curl -X POST http://192.168.4.1/api/wifi \
  -H "Content-Type: application/json" \
  -d '{"ssid":"MiRed","password":""}'

# Ver errores
curl http://192.168.1.50/api/errors

# Limpiar errores
curl -X POST http://192.168.1.50/api/errors/clear
```
