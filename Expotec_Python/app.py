import os
from datetime import timedelta
import streamlit as st
import plotly.graph_objects as go
from api_client import GreenhouseAPI

st.set_page_config(
    page_title="Invernadero ESP32",
    page_icon="🌱",
    layout="wide",
)

# ── Conexión ──────────────────────────────────────────────────

st.sidebar.title("Invernadero ESP32")
default_host = os.environ.get("ESP32_HOST", "192.168.1.50")
host = st.sidebar.text_input("IP del ESP32", value=default_host)
refresh = st.sidebar.slider("Auto-refresh (seg)", 1, 30, 3)
auto_refresh = st.sidebar.checkbox("Auto-refresh habilitado", value=True)

if "api" not in st.session_state or st.session_state.get("host") != host:
    st.session_state.api = GreenhouseAPI(host)
    st.session_state.host = host

api: GreenhouseAPI = st.session_state.api


def safe_get(fn):
    try:
        resp = fn()
        if resp.get("success"):
            return resp.get("data", {})
        st.error(resp.get("error", {}).get("message", "Error desconocido"))
        return None
    except Exception as e:
        st.error(f"Sin conexión: {e}")
        return None


# ── Tabs ──────────────────────────────────────────────────────

tab_dash, tab_control, tab_config, tab_errors = st.tabs(
    ["Dashboard", "Control", "Configuración", "Errores"]
)

# ── Dashboard (auto-refresh con st.fragment) ──────────────────

with tab_dash:
    @st.fragment(run_every=timedelta(seconds=refresh) if auto_refresh else None)
    def dashboard_view():
        st.header("Sensores en tiempo real")

        sensors = safe_get(api.get_sensors)
        if sensors:
            c1, c2, c3, c4 = st.columns(4)
            c1.metric("Temp LM35", f"{sensors.get('temperature_lm35', '--')} °C")
            c2.metric("Temp DHT11", f"{sensors.get('temperature_dht', '--')} °C")
            c3.metric("Humedad", f"{sensors.get('humidity', '--')} %")
            c4.metric("Humedad suelo", f"{sensors.get('soil_moisture', '--')} %")

            if not sensors.get("valid", True):
                st.warning("Algún sensor reportó lectura inválida")

        # Historial
        st.subheader("Historial reciente")
        history = safe_get(api.get_history)
        if history and history.get("readings"):
            readings = history["readings"]
            timestamps = [r["timestamp"] / 1000 for r in readings]

            fig = go.Figure()
            fig.add_trace(go.Scatter(
                x=timestamps,
                y=[r.get("temperature_lm35") for r in readings],
                name="Temp LM35 (°C)",
                mode="lines+markers",
            ))
            fig.add_trace(go.Scatter(
                x=timestamps,
                y=[r.get("temperature_dht") for r in readings],
                name="Temp DHT11 (°C)",
                mode="lines+markers",
            ))
            fig.add_trace(go.Scatter(
                x=timestamps,
                y=[r.get("humidity") for r in readings],
                name="Humedad (%)",
                mode="lines+markers",
            ))
            fig.add_trace(go.Scatter(
                x=timestamps,
                y=[r.get("soil_moisture") for r in readings],
                name="Humedad suelo (%)",
                mode="lines+markers",
            ))
            fig.update_layout(
                xaxis_title="Tiempo (s desde arranque)",
                yaxis_title="Valor",
                height=400,
            )
            st.plotly_chart(fig, use_container_width=True)

        # Estado del sistema
        st.subheader("Estado del sistema")
        status = safe_get(api.get_status)
        if status:
            s1, s2, s3, s4 = st.columns(4)
            uptime_m = status.get("uptime_s", 0) // 60
            s1.metric("Uptime", f"{uptime_m} min")
            s2.metric("Heap libre", f"{status.get('free_heap', 0) // 1024} KB")
            s3.metric("WiFi RSSI", f"{status.get('wifi_rssi', '--')} dBm")
            s4.metric("Modo", "Auto" if status.get("auto_mode") else "Manual")

            if status.get("ap_mode"):
                st.info("ESP32 en modo Access Point")

        # Actuadores
        st.subheader("Actuadores")
        actuators = safe_get(api.get_actuators)
        if actuators:
            a1, a2, a3 = st.columns(3)
            for col, name, label in [
                (a1, "pump", "Bomba"),
                (a2, "fan1", "Ventilador 1"),
                (a3, "fan2", "Ventilador 2"),
            ]:
                act = actuators.get(name, {})
                active = act.get("active", False)
                remaining = act.get("remaining_ms", 0) / 1000
                col.metric(label, "ENCENDIDO" if active else "apagado")
                if active:
                    col.caption(f"{remaining:.1f}s restantes")

    dashboard_view()

# ── Control ───────────────────────────────────────────────────

with tab_control:
    st.header("Control de actuadores")

    col_left, col_right = st.columns(2)

    with col_left:
        st.subheader("Activar actuador")
        target = st.selectbox("Actuador", ["pump", "fan1", "fan2", "all"])
        duration = st.number_input("Duración (ms)", min_value=0, max_value=60000, value=5000, step=1000)

        if st.button("Activar", type="primary"):
            result = safe_get(lambda: api.control(target, duration))
            if result:
                st.success(result.get("message", "Comando enviado"))

    with col_right:
        st.subheader("Detener")
        if st.button("Detener todo", type="secondary"):
            result = safe_get(lambda: api.control("stop"))
            if result:
                st.success("Todo detenido")

# ── Configuración ─────────────────────────────────────────────

with tab_config:
    st.header("Configuración del invernadero")

    config = safe_get(api.get_config)
    if config:
        with st.form("config_form"):
            cfg1, cfg2 = st.columns(2)

            with cfg1:
                st.subheader("Umbrales")
                temp_high = st.number_input(
                    "Temp alta (°C) - activa ventiladores",
                    value=float(config.get("temp_high_threshold", 35)),
                    step=0.5,
                )
                temp_low = st.number_input(
                    "Temp baja (°C) - alerta",
                    value=float(config.get("temp_low_threshold", 10)),
                    step=0.5,
                )
                humidity_low = st.number_input(
                    "Humedad baja (%) - alerta",
                    value=float(config.get("humidity_low_threshold", 40)),
                    step=1.0,
                )
                soil_threshold = st.number_input(
                    "Humedad suelo (%) - activa bomba",
                    value=float(config.get("soil_moisture_threshold", 30)),
                    step=1.0,
                )

            with cfg2:
                st.subheader("Intervalos")
                sensor_interval = st.number_input(
                    "Intervalo sensores (ms)",
                    value=int(config.get("sensor_interval_ms", 500)),
                    min_value=100,
                    step=100,
                )
                actuator_duration = st.number_input(
                    "Duración actuadores (ms)",
                    value=int(config.get("actuator_duration_ms", 5000)),
                    min_value=1000,
                    step=1000,
                )
                auto_mode = st.checkbox(
                    "Modo automático",
                    value=config.get("auto_mode", False),
                )

            if st.form_submit_button("Guardar configuración", type="primary"):
                result = safe_get(lambda: api.set_config(
                    temp_high_threshold=temp_high,
                    temp_low_threshold=temp_low,
                    humidity_low_threshold=humidity_low,
                    soil_moisture_threshold=soil_threshold,
                    sensor_interval_ms=sensor_interval,
                    actuator_duration_ms=actuator_duration,
                    auto_mode=auto_mode,
                ))
                if result:
                    st.success("Configuración guardada")

        # WiFi
        st.divider()
        st.subheader("Configuración WiFi")
        with st.form("wifi_form"):
            ssid = st.text_input("SSID", value=config.get("wifi_ssid", ""))
            password = st.text_input("Contraseña", type="password")
            if st.form_submit_button("Actualizar WiFi"):
                result = safe_get(lambda: api.set_wifi(ssid, password))
                if result:
                    st.success(f"WiFi actualizado: {result.get('ssid', ssid)}")

# ── Errores ───────────────────────────────────────────────────

with tab_errors:
    st.header("Log de errores")

    err1, err2 = st.columns([3, 1])
    with err2:
        if st.button("Limpiar errores"):
            result = safe_get(api.clear_errors)
            if result:
                st.success("Errores limpiados")
                st.rerun()

    errors = safe_get(api.get_errors)
    if errors:
        flags = errors.get("active_flags", 0)
        if flags:
            st.warning(f"Flags de error activos: 0x{flags:04X}")
        else:
            st.success("Sin errores activos")

        log = errors.get("log", [])
        if log:
            for entry in reversed(log):
                ts = entry.get("timestamp", 0) / 1000
                st.error(
                    f"**[{ts:.1f}s]** {entry.get('name', 'Error')} — "
                    f"{entry.get('message', '')} (código {entry.get('code', '?')})"
                )
        else:
            st.info("Log vacío")
