# Sistema de Control de Invernadero — Expotec 2023

Proyecto presentado en la **Expotec** de la **Universidad Técnica Federico Santa María (UTFSM)**.

Sistema de monitoreo y control de invernadero basado en un ESP32, con sensores de temperatura, humedad ambiental y humedad de suelo, y actuadores (bomba de agua + ventiladores). Incluye una API REST/WebSocket embebida en el microcontrolador y un dashboard en Python (Streamlit).

## Estructura del proyecto

```
Expotec Codigo/     ← Firmware ESP32 (PlatformIO / C++)
Expotec_Python/     ← Dashboard Streamlit + Simulador ESP32
```

## Firmware ESP32 (`Expotec Codigo/`)

Firmware en C++ para ESP32 compilado con PlatformIO. Implementa:

- Lectura de sensores: **LM35** (temperatura), **DHT11** (temperatura + humedad), **sensor capacitivo de suelo**
- Control de actuadores: **bomba de agua**, **2 ventiladores** con duración temporizada
- **Modo automático**: activa actuadores según umbrales configurables
- **API REST** completa (`/api/sensors`, `/api/control`, `/api/config`, etc.)
- **WebSocket** con broadcast en tiempo real cada 500ms
- **Dashboard web** embebido accesible desde el navegador
- Almacenamiento persistente de configuración en **NVS**
- Modo **Access Point** de fallback si no hay WiFi

Documentación completa de la API en [`Expotec Codigo/doc.md`](Expotec%20Codigo/doc.md).

### Sensores

| Sensor | Medición | Pin |
|--------|----------|-----|
| LM35 | Temperatura (°C) | Analógico |
| DHT11 | Temperatura (°C) + Humedad (%) | Digital |
| Capacitivo | Humedad del suelo (%) | Analógico |

### Actuadores

| Actuador | Función |
|----------|---------|
| Bomba de agua | Riego |
| Ventilador 1 | Ventilación |
| Ventilador 2 | Ventilación |

## Dashboard Python (`Expotec_Python/`)

Aplicación Streamlit que se conecta al ESP32 (o al simulador) vía HTTP.

### Tabs

- **Dashboard** — Métricas de sensores en vivo, gráfica de historial (Plotly), estado del sistema y actuadores. Auto-refresh configurable.
- **Control** — Activar/desactivar bomba y ventiladores con duración personalizada.
- **Configuración** — Umbrales de temperatura/humedad, intervalos de lectura, modo automático, cambio de WiFi.
- **Errores** — Log de errores del sistema con opción de limpiar.

### Simulador ESP32

Servidor FastAPI que replica toda la API del ESP32 para desarrollo y pruebas sin hardware:

- Lecturas de sensores con variación sinusoidal + ruido realista
- Los actuadores afectan los sensores (bomba sube humedad suelo, ventiladores bajan temperatura)
- Modo automático funcional
- Fallos de lectura aleatorios (1%)
- WebSocket con broadcast automático

### Ejecución local

```bash
cd Expotec_Python

# Terminal 1: simulador
pip install -r requirements-simulator.txt
uvicorn simulator:app --host 0.0.0.0 --port 8080

# Terminal 2: dashboard
pip install -r requirements.txt
streamlit run app.py
# Poner localhost:8080 como IP en la barra lateral
```

### Ejecución con Docker

```bash
cd Expotec_Python

# Terminal 1: simulador (en el host)
uvicorn simulator:app --host 0.0.0.0 --port 8080

# Terminal 2: dashboard (Docker)
docker compose up --build
# Acceder a http://localhost:8501
# Se conecta al simulador vía host.docker.internal:8080
```

### Con ESP32 real

Conectar el ESP32 a la misma red WiFi y poner su IP en la barra lateral del dashboard.

## Tecnologías

| Componente | Tecnología |
|------------|------------|
| Microcontrolador | ESP32 |
| Firmware | C++ / PlatformIO / Arduino Framework |
| Servidor embebido | ESPAsyncWebServer |
| Dashboard | Python / Streamlit / Plotly |
| Simulador | Python / FastAPI / Uvicorn |
| Contenedores | Docker / Docker Compose |

## Requisitos

- **Firmware**: PlatformIO (VSCode)
- **Dashboard**: Python 3.10+, Docker (opcional)
- **Hardware**: ESP32, LM35, DHT11, sensor de humedad de suelo, bomba, ventiladores, relés

## Licencia

Este proyecto está bajo la [Licencia Apache 2.0](https://www.apache.org/licenses/LICENSE-2.0).

## Contacto y Soporte

Si tienes preguntas o necesitas asistencia, puedes contactarme en `b.riquelme.gomez@gmail.com`.

El simulador acepta la variable `EXPOTEC_SIM_WIFI_PASSWORD` para configurar su contraseña Wi-Fi.
