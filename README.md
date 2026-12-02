# Growatt SPH-6000TL Monitor & Control

A custom ESP8266 firmware for monitoring and controlling the Growatt SPH-6000TL hybrid solar inverter via Modbus over the inverter's USB port. Built from scratch using confirmed register maps, featuring a dark-theme web UI, Prometheus metrics, Home Assistant MQTT auto-discovery, and full schedule/mode control.

> **Hardware confirmed working:** Wemos D1 Mini (ESP8266) with CH340 USB chip connected to the inverter's USB-A port.

> [!CAUTION]
> Changing inverter settings is entirely at your own risk. Incorrect values (for example battery charge/discharge limits, grid export settings or operating modes) can damage your inverter or batteries, void your warranty, or put your installation outside your grid connection agreement.
> This project is not affiliated with or endorsed by Growatt, and the authors accept no responsibility for any damage, loss or other consequences of using it.

---

## Screenshots

| Dashboard | Battery | Control |
|-----------|---------|---------|
| ![Dashboard](docs/screenshots/dashboard.png) | ![Battery](docs/screenshots/battery.png) | ![Control](docs/screenshots/control.png) |

| Schedule | Energy | Registers |
|----------|--------|-----------|
| ![Schedule](docs/screenshots/schedule.png) | ![Energy](docs/screenshots/energy.png) | ![Registers](docs/screenshots/registers.png) |

---

## Features

- **Live dashboard** — Solar PV (per string), battery SOC/power/voltage/temperature, grid import/export, load power, inverter temperatures
- **Power history chart** — 20-minute rolling chart with 6 series (solar, load, grid import, grid export, battery charge, battery discharge)
- **Battery page** — detailed battery stats, charge/discharge arrows, AC charge power, energy totals
- **Control page** — work mode (Load First / Battery First / Grid First), AC charge enable, Battery First/Grid First settings, EV charging mode, standby
- **Schedule page** — 3 charge slots (Battery First) and 3 discharge slots (Grid First) with time pickers
- **Energy page** — today and lifetime energy totals for all sources
- **Config page** — WiFi/hostname, poll interval, Prometheus enable, MQTT/Home Assistant settings, control lock with PIN, inverter time sync
- **Registers page** — read any input/holding register, write holding registers, full confirmed register reference table
- **Prometheus `/metrics`** — all live stats, energy totals, fault/warning alertable metrics
- **Home Assistant** — full MQTT auto-discovery (sensors, switches, number entities)
- **EV Charging Mode** — prevents battery discharge by setting Grid First stop SOC to 100%, restores original value on disable
- **Control Lock** — optional PIN-protected lock to prevent accidental writes

---

## Hardware

| Component | Details |
|-----------|---------|
| MCU | Wemos D1 Mini (ESP8266, CH340 USB chip) |
| Connection | Micro-USB (D1 Mini) → USB-A (inverter port) |
| Power | Powered by inverter USB port |

> ⚠️ The inverter's USB port only activates its Modbus serial bridge for specific USB-serial chips. **CH340 is confirmed working**. CP2102 is not.

---

## Software Stack

- **PlatformIO** with Arduino framework (ESP8266)
- **ModbusMaster** library — Modbus RTU over USB serial
- **ArduinoJson** — JSON for REST API and settings
- **PubSubClient** — MQTT client
- **WiFiManager** — captive portal WiFi setup

---

## Getting Started

### 1. Clone and open in PlatformIO

```bash
git clone https://github.com/mrendo/growatt_esp_sph-6000tl
cd growatt_esp_sph-6000tl
```

Open in VS Code with the PlatformIO extension installed.

### 2. Build and upload

```bash
# Upload filesystem (web UI)
pio run -e d1_mini -t uploadfs

# Upload firmware
pio run -e d1_mini -t upload
```

### 3. First boot

1. Connect your D1 Mini to your PC via USB
2. Flash as above
3. Disconnect from PC, plug into the inverter's USB-A port
4. A WiFi network called **`GrowattSetup`** will appear (password: `growsolar`)
5. Connect and browse to `192.168.4.1` to enter your home WiFi credentials
6. The device will reboot and join your network
7. Find the IP in your router's DHCP list, or browse to `http://growatt.local`

---

## Configuration

All settings are saved to LittleFS and persist across reboots. Access via the **Config** tab:

| Setting | Default | Notes |
|---------|---------|-------|
| Hostname | `growatt` | mDNS hostname |
| Modbus Slave ID | `1` | Default for Growatt |
| Poll Interval | `5s` | How often to read registers |
| Prometheus | Enabled | `/metrics` endpoint |
| MQTT | Disabled | Fill in broker details to enable |
| Control Lock | Disabled | Optional PIN to lock writes |

---

## Prometheus

Scrape the `/metrics` endpoint. Add to your `prometheus.yml`:

```yaml
scrape_configs:
  - job_name: 'growatt'
    scrape_interval: 10s
    static_configs:
      - targets: ['growatt.local:80']
    metrics_path: /metrics
```

See [`prometheus/prometheus_config.yml`](prometheus/prometheus_config.yml) for the full config snippet and [`prometheus/alerts.yml`](prometheus/alerts.yml) for alert rules covering:

- Inverter fault/warning/offline
- Battery low/critical
- Temperature warnings
- Grid voltage/frequency out of range
- No PV generation during daylight

---

## Grafana

Import [`grafana/dashboard.json`](grafana/dashboard.json) into Grafana:

1. Grafana → **Dashboards** → **Import**
2. Upload the JSON file or paste its contents
3. Select your Prometheus datasource
4. Click **Import**

The dashboard includes:
- Stat panels for SOC, solar, grid import/export, load, voltage, temperatures
- Power history time series (all 6 sources)
- PV generation per string
- Battery SOC & charge/discharge
- Today's energy totals
- Lifetime totals

---

## Home Assistant

Enable MQTT in the Config tab and fill in your broker details. On first connection the device publishes Home Assistant discovery messages — your inverter will appear as a device with:

**Sensors:** PV1/PV2 power, PV total, grid voltage/frequency, grid import/export, load, battery voltage/SOC/temp/charge/discharge, all energy totals, inverter temperature, fault/warning indicators

**Controls:** Work mode (select), AC charge (switch), EV Charging Mode (switch), Battery First stop SOC (number), Battery First charge power (number), Grid First stop SOC (number), Grid First charge power (number)

> ⚠️ **EV Charging Mode via HA** — when turned off via HA, the Grid First stop SOC restores to 10% (hardcoded default). The web UI is smarter and saves/restores the original value. If you use a different stop SOC, restore it manually after disabling EV mode via HA.

---

## Work Mode

The SPH-6000TL controls work mode via time slot enables, not a single mode register:

| Mode | How it works |
|------|-------------|
| **Load First** | All slot enables = 0 |
| **Battery First** | Battery First slot enabled (active during that time window) |
| **Grid First** | Grid First slot enabled (active during that time window) |

> Work mode register 3144 is read-only — reflects current active mode.

### Write sequence for time slots
Always use: **disable → set start time → set stop time → enable**  
Writing times to an enabled slot may be rejected or corrupt values.

---

## EV Charging Mode

When enabled, sets Grid First Stop SOC (register 1071) to 100%, preventing the battery from discharging. When disabled, restores the original value automatically.

This keeps you in Load First mode while ensuring the battery stays full for later use.

---

## Confirmed Register Map

See the **Registers** tab in the web UI for the full confirmed register reference, or the table in [`docs/registers.md`](docs/registers.md).

Key confirmed addresses:

| Register | Name | Notes |
|----------|------|-------|
| 0 (HR) | On/Standby | 1=On, 0=Standby |
| 45-50 (HR) | Inverter Clock | Year(-2000), Month, Day, Hour, Min, Sec |
| 1009+1010 (IR) | Battery Discharge Power | 32-bit ×0.1 W |
| 1011+1012 (IR) | Battery Charge Power | 32-bit ×0.1 W |
| 1013 (IR) | Battery Voltage | ×0.1 V |
| 1014 (IR) | Battery SOC | % |
| 1015+1016 (IR) | Grid Import Power | 32-bit ×0.1 W |
| 1023+1024 (IR) | Grid Export Power | 32-bit ×0.1 W |
| 1031+1032 (IR) | Load Power | 32-bit ×0.1 W |
| 1040 (IR) | Battery Temperature | ×1.0 °C (SPH specific) |
| 1071 (HR) | Grid First Stop SOC | 0-100% |
| 1090 (HR) | Battery First Charge Power | 0-100% |
| 1091 (HR) | Battery First Stop SOC | 0-100% |
| 1092 (HR) | AC Charge Enable | 1=on, 0=off |
| 3144 (IR) | Work Mode | 0=Load First, 1=Batt First, 2=Grid First |

HR = Holding Register, IR = Input Register

---

## Project Structure

```
├── src/
│   ├── main.cpp          # WiFi, main loop
│   ├── growatt.cpp       # Modbus register map & read/write
│   ├── webui.cpp         # Web server, REST API, Prometheus
│   ├── mqtt_client.cpp   # MQTT & HA auto-discovery
│   └── settings.cpp      # NVS settings persistence
├── include/
│   ├── growatt.h
│   ├── webui.h
│   ├── mqtt_client.h
│   └── settings.h
├── data/
│   └── index.html        # Single-page web UI
├── grafana/
│   └── dashboard.json    # Grafana dashboard
├── prometheus/
│   ├── alerts.yml        # Alert rules
│   └── prometheus_config.yml
├── docs/
│   └── screenshots/      # UI screenshots
└── platformio.ini
```

---

## Contributing

This project was built specifically for the Growatt SPH-6000TL with Growatt ARK batteries. Register maps for other SPH variants may differ. Pull requests with confirmed register maps for other models are welcome.

---

## Acknowledgements

- [OpenInverterGateway](https://github.com/OpenInverterGateway/OpenInverterGateway) — protocol research and register map reference
- Growatt Modbus RTU Protocol II documentation

---

## Licence

MIT
