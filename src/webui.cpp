#include "webui.h"
#include <ESP8266WebServer.h>
#include <LittleFS.h>
#include <ArduinoJson.h>

extern ModbusMaster node;

static ESP8266WebServer server(80);
static GrowattData* _data = nullptr;
static Schedule* _chargeSchedule = nullptr;
static Schedule* _dischargeSchedule = nullptr;
static AppSettings* _settings = nullptr;

static void sendJSON(int code, JsonDocument& doc) {
  String out;
  serializeJson(doc, out);
  server.send(code, "application/json", out);
}

// ---- GET / ----
static void handleRoot() {
  File f = LittleFS.open("/index.html", "r");
  if (!f) { server.send(404, "text/plain", "Not found"); return; }
  server.sendHeader("Cache-Control", "no-cache, no-store, must-revalidate");
  server.sendHeader("Pragma", "no-cache");
  server.streamFile(f, "text/html");
  f.close();
}

// ---- GET /api/status ----
static void handleStatus() {
  if (!_data) { server.send(503, "application/json", "{}"); return; }
  JsonDocument doc;
  GrowattData& d = *_data;
  doc["valid"]                      = d.valid;
  doc["inverter_status"]            = d.inverterStatus;
  doc["pv1_voltage"]                = serialized(String(d.pv1Voltage, 1));
  doc["pv1_current"]                = serialized(String(d.pv1Current, 1));
  doc["pv1_power"]                  = serialized(String(d.pv1Power, 1));
  doc["pv2_voltage"]                = serialized(String(d.pv2Voltage, 1));
  doc["pv2_current"]                = serialized(String(d.pv2Current, 1));
  doc["pv2_power"]                  = serialized(String(d.pv2Power, 1));
  doc["pv_total_power"]             = serialized(String(d.pvTotalPower, 1));
  doc["grid_voltage"]               = serialized(String(d.gridVoltage, 1));
  doc["grid_frequency"]             = serialized(String(d.gridFrequency, 2));
  doc["output_power"]               = serialized(String(d.outputPower, 1));
  doc["load_power"]                 = serialized(String(d.loadPower, 1));
  doc["ac_to_grid"]                 = serialized(String(d.acPowerToGrid, 1));
  doc["ac_to_user"]                 = serialized(String(d.acPowerToUser, 1));
  doc["ac_charge_to_battery"]       = serialized(String(d.acChargeToBAtt, 1));
  doc["battery_voltage"]            = serialized(String(d.batteryVoltage, 1));
  doc["soc"]                        = d.soc;
  doc["charge_power"]               = serialized(String(d.chargePower, 1));
  doc["discharge_power"]            = serialized(String(d.dischargePower, 1));
  doc["battery_temperature"]        = serialized(String(d.batteryTemperature, 1));
  doc["battery_state"]              = d.batteryState;
  doc["inverter_temperature"]       = serialized(String(d.inverterTemp, 1));
  doc["ipm_temperature"]            = serialized(String(d.ipmTemp, 1));
  doc["boost_temperature"]          = serialized(String(d.boostTemp, 1));
  doc["pv_energy_today"]            = serialized(String(d.pvEnergyToday, 1));
  doc["charge_energy_today"]        = serialized(String(d.chargeEnergyToday, 1));
  doc["discharge_energy_today"]     = serialized(String(d.dischargeEnergyToday, 1));
  doc["energy_to_grid_today"]       = serialized(String(d.energyToGridToday, 1));
  doc["energy_to_user_today"]       = serialized(String(d.energyToUserToday, 1));
  doc["local_load_energy_today"]    = serialized(String(d.localLoadEnergyToday, 1));
  doc["ac_charge_energy_today"]     = serialized(String(d.acChargeEnergyToday, 1));
  doc["total_generate_energy"]      = serialized(String(d.totalGenerateEnergy, 1));
  doc["energy_to_grid_total"]       = serialized(String(d.energyToGridTotal, 1));
  doc["energy_to_user_total"]       = serialized(String(d.energyToUserTotal, 1));
  doc["local_load_energy_total"]    = serialized(String(d.localLoadEnergyTotal, 1));
  doc["charge_energy_total"]        = serialized(String(d.chargeEnergyTotal, 1));
  doc["discharge_energy_total"]     = serialized(String(d.dischargeEnergyTotal, 1));
  doc["fault_code"]                 = d.faultCode;
  doc["warning_code"]               = d.warningCode;
  // Inverter time
  if (d.timeValid) {
    char tbuf[20];
    snprintf(tbuf, sizeof(tbuf), "%04d-%02d-%02d %02d:%02d:%02d",
      d.timeYear, d.timeMonth, d.timeDay,
      d.timeHour, d.timeMinute, d.timeSecond);
    doc["inverter_time"] = tbuf;
  } else {
    doc["inverter_time"] = nullptr;
  }
  doc["work_mode"]                  = d.workMode;
  doc["ev_mode_active"]             = _settings ? _settings->evModeActive : false;
  doc["ac_charge_enabled"]          = d.acChargeEnabled;
  doc["battery_first_charge_power"] = d.batteryFirstChargePower;
  doc["battery_first_stop_soc"]     = d.batteryFirstStopSOC;
  doc["grid_first_charge_power"]    = d.gridFirstChargePower;
  doc["grid_first_stop_soc"]        = d.gridFirstStopSOC;
  sendJSON(200, doc);
}

// ---- GET /api/charge_schedule ----
static void handleChargeSchedule() {
  if (!_chargeSchedule) { server.send(503, "application/json", "[]"); return; }
  JsonDocument doc;
  JsonArray arr = doc.to<JsonArray>();
  for (int i = 0; i < 3; i++) {
    JsonObject s = arr.add<JsonObject>();
    char buf[8];
    snprintf(buf, sizeof(buf), "%02d:%02d", (int)_chargeSchedule->slots[i].startHour, (int)_chargeSchedule->slots[i].startMin);
    s["start"] = buf;
    snprintf(buf, sizeof(buf), "%02d:%02d", (int)_chargeSchedule->slots[i].stopHour, (int)_chargeSchedule->slots[i].stopMin);
    s["stop"] = buf;
    s["enabled"] = _chargeSchedule->slots[i].enabled;
  }
  sendJSON(200, doc);
}

// ---- GET /api/discharge_schedule ----
static void handleDischargeSchedule() {
  if (!_dischargeSchedule) { server.send(503, "application/json", "[]"); return; }
  JsonDocument doc;
  JsonArray arr = doc.to<JsonArray>();
  for (int i = 0; i < 3; i++) {
    JsonObject s = arr.add<JsonObject>();
    char buf[8];
    snprintf(buf, sizeof(buf), "%02d:%02d", (int)_dischargeSchedule->slots[i].startHour, (int)_dischargeSchedule->slots[i].startMin);
    s["start"] = buf;
    snprintf(buf, sizeof(buf), "%02d:%02d", (int)_dischargeSchedule->slots[i].stopHour, (int)_dischargeSchedule->slots[i].stopMin);
    s["stop"] = buf;
    s["enabled"] = _dischargeSchedule->slots[i].enabled;
  }
  sendJSON(200, doc);
}

// ---- POST /api/control/* ----
static void handleControl() {
  if (_settings && _settings->controlLocked) {
    server.send(423, "application/json", "{\"error\":\"Controls are locked\",\"locked\":true}");
    return;
  }
  String body = server.arg("plain");
  JsonDocument req;
  if (deserializeJson(req, body)) {
    server.send(400, "application/json", "{\"error\":\"bad json\"}");
    return;
  }

  String uri = server.uri();
  bool ok = false;

  if (uri == "/api/control/standby") {
    ok = modbusWriteStandby(req["value"].as<bool>());

  } else if (uri == "/api/control/work_mode") {
    uint8_t mode = req["value"].as<uint8_t>();
    ok = modbusWriteWorkMode(mode);
    if (ok) { _settings->workMode = mode; settingsSave(*_settings); }

  } else if (uri == "/api/control/ev_mode") {
    bool enable = req["value"].as<bool>();
    if (enable) {
      uint8_t res = node.readHoldingRegisters(1071, 1);
      _settings->evModeOriginalSOC = (res == node.ku8MBSuccess)
        ? (uint8_t)node.getResponseBuffer(0) : 10;
      _settings->evModeActive = true;
      settingsSave(*_settings);
      ok = modbusWriteGridFirstStopSOC(100);
    } else {
      _settings->evModeActive = false;
      settingsSave(*_settings);
      ok = modbusWriteGridFirstStopSOC(_settings->evModeOriginalSOC);
    }

  } else if (uri == "/api/control/ac_charge") {
    ok = modbusWriteACChargeEnabled(req["value"].as<bool>());

  } else if (uri == "/api/control/batt_first_stop_soc") {
    ok = modbusWriteBatteryFirstStopSOC(req["value"].as<uint8_t>());

  } else if (uri == "/api/control/batt_first_charge_power") {
    ok = modbusWriteBatteryFirstChargePower(req["value"].as<uint8_t>());

  } else if (uri == "/api/control/grid_first_stop_soc") {
    ok = modbusWriteGridFirstStopSOC(req["value"].as<uint8_t>());

  } else if (uri == "/api/control/grid_first_charge_power") {
    ok = modbusWriteGridFirstChargePower(req["value"].as<uint8_t>());

  } else if (uri == "/api/control/charge_slot") {
    uint8_t slot = req["slot"] | 0;
    String start = req["start"].as<String>();
    String stop  = req["stop"].as<String>();
    TimeSlot ts;
    sscanf(start.c_str(), "%hhu:%hhu", &ts.startHour, &ts.startMin);
    sscanf(stop.c_str(),  "%hhu:%hhu", &ts.stopHour,  &ts.stopMin);
    ts.enabled = req["enabled"].as<bool>();
    ok = modbusWriteChargeSlot(slot, ts);

  } else if (uri == "/api/control/discharge_slot") {
    uint8_t slot = req["slot"] | 0;
    String start = req["start"].as<String>();
    String stop  = req["stop"].as<String>();
    TimeSlot ts;
    sscanf(start.c_str(), "%hhu:%hhu", &ts.startHour, &ts.startMin);
    sscanf(stop.c_str(),  "%hhu:%hhu", &ts.stopHour,  &ts.stopMin);
    ts.enabled = req["enabled"].as<bool>();
    ok = modbusWriteDischargeSlot(slot, ts);
  }

  JsonDocument res;
  res["ok"] = ok;
  sendJSON(ok ? 200 : 500, res);
}

// ---- GET /api/verify ----
static void handleVerify() {
  JsonDocument doc;

  uint8_t res = node.readInputRegisters(3144, 1);
  doc["work_mode"] = (res == node.ku8MBSuccess) ? (int)node.getResponseBuffer(0) : -1;

  res = node.readHoldingRegisters(1070, 2);
  if (res == node.ku8MBSuccess) {
    doc["grid_first_charge_power"] = (int)node.getResponseBuffer(0);
    doc["grid_first_stop_soc"]     = (int)node.getResponseBuffer(1);
  }

  res = node.readHoldingRegisters(1090, 3);
  if (res == node.ku8MBSuccess) {
    doc["battery_first_charge_power"] = (int)node.getResponseBuffer(0);
    doc["battery_first_stop_soc"]     = (int)node.getResponseBuffer(1);
    doc["ac_charge_enabled"]          = node.getResponseBuffer(2) == 1;
  }

  sendJSON(200, doc);
}

// ---- GET /api/register/read?addr=N&count=N&type=input|holding ----
static void handleRegisterRead() {
  uint16_t addr  = server.arg("addr").toInt();
  uint16_t count = constrain((int)server.arg("count").toInt(), 1, 40);
  String type    = server.arg("type");

  JsonDocument doc;
  uint8_t res = (type == "holding")
    ? node.readHoldingRegisters(addr, count)
    : node.readInputRegisters(addr, count);

  if (res == node.ku8MBSuccess) {
    doc["ok"] = true;
    JsonArray regs = doc["registers"].to<JsonArray>();
    for (int i = 0; i < count; i++) {
      JsonObject r = regs.add<JsonObject>();
      uint16_t val = node.getResponseBuffer(i);
      r["addr"]   = addr + i;
      r["raw"]    = val;
      r["div10"]  = serialized(String(val / 10.0f, 1));
      r["div100"] = serialized(String(val / 100.0f, 2));
      r["hex"]    = String(val, HEX);
      r["signed"] = (int16_t)val;
    }
  } else {
    doc["ok"]    = false;
    doc["error"] = String("Modbus error 0x") + String(res, HEX);
  }
  sendJSON(200, doc);
}

// ---- POST /api/register/write ----
static void handleRegisterWrite() {
  if (_settings && _settings->controlLocked) {
    server.send(423, "application/json", "{\"error\":\"Controls are locked\",\"locked\":true}");
    return;
  }
  String body = server.arg("plain");
  JsonDocument req;
  if (deserializeJson(req, body)) { server.send(400); return; }

  uint16_t addr  = req["addr"]  | 0;
  uint16_t value = req["value"] | 0;
  uint8_t res    = node.writeSingleRegister(addr, value);

  JsonDocument doc;
  doc["ok"]    = (res == node.ku8MBSuccess);
  doc["addr"]  = addr;
  doc["value"] = value;
  if (res != node.ku8MBSuccess)
    doc["error"] = String("Modbus error 0x") + String(res, HEX);
  sendJSON(res == node.ku8MBSuccess ? 200 : 500, doc);
}

// ---- GET /api/config ----
static void handleGetConfig() {
  if (!_settings) { server.send(503); return; }
  JsonDocument doc;
  doc["hostname"]               = _settings->network.hostname;
  doc["slave_id"]               = _settings->inverter.slaveId;
  doc["poll_interval"]          = _settings->inverter.pollInterval;
  doc["prometheus_enabled"]     = _settings->prometheusEnabled;
  doc["control_locked"]         = _settings->controlLocked;
  doc["control_pin"]            = _settings->controlPin;
  JsonObject mqtt = doc["mqtt"].to<JsonObject>();
  mqtt["enabled"]               = _settings->mqtt.enabled;
  mqtt["broker"]                = _settings->mqtt.broker;
  mqtt["port"]                  = _settings->mqtt.port;
  mqtt["username"]              = _settings->mqtt.username;
  mqtt["device_name"]           = _settings->mqtt.deviceName;
  mqtt["topic_prefix"]          = _settings->mqtt.topicPrefix;
  mqtt["discovery_prefix"]      = _settings->mqtt.discoveryPrefix;
  mqtt["publish_interval"]      = _settings->mqtt.publishInterval;
  sendJSON(200, doc);
}

// ---- POST /api/config ----
static void handleSaveConfig() {
  if (!_settings) { server.send(503); return; }
  String body = server.arg("plain");
  JsonDocument doc;
  if (deserializeJson(doc, body)) { server.send(400); return; }

  if (doc["hostname"].is<const char*>())           strlcpy(_settings->network.hostname, doc["hostname"], 32);
  if (doc["slave_id"].is<int>())                   _settings->inverter.slaveId = doc["slave_id"];
  if (doc["poll_interval"].is<int>())              _settings->inverter.pollInterval = doc["poll_interval"];
  if (doc["prometheus_enabled"].is<bool>())        _settings->prometheusEnabled = doc["prometheus_enabled"];
  if (doc["control_locked"].is<bool>())            _settings->controlLocked = doc["control_locked"];
  if (doc["control_pin"].is<const char*>())        strlcpy(_settings->controlPin, doc["control_pin"], sizeof(_settings->controlPin));

  JsonObject mqtt = doc["mqtt"];
  if (!mqtt.isNull()) {
    if (mqtt["enabled"].is<bool>())            _settings->mqtt.enabled = mqtt["enabled"];
    if (mqtt["broker"].is<const char*>())      strlcpy(_settings->mqtt.broker, mqtt["broker"], 64);
    if (mqtt["port"].is<int>())                _settings->mqtt.port = mqtt["port"];
    if (mqtt["username"].is<const char*>())    strlcpy(_settings->mqtt.username, mqtt["username"], 32);
    if (mqtt["password"].is<const char*>())    strlcpy(_settings->mqtt.password, mqtt["password"], 32);
    if (mqtt["device_name"].is<const char*>()) strlcpy(_settings->mqtt.deviceName, mqtt["device_name"], 32);
    if (mqtt["topic_prefix"].is<const char*>())strlcpy(_settings->mqtt.topicPrefix, mqtt["topic_prefix"], 32);
    if (mqtt["discovery_prefix"].is<const char*>()) strlcpy(_settings->mqtt.discoveryPrefix, mqtt["discovery_prefix"], 32);
    if (mqtt["publish_interval"].is<int>())    _settings->mqtt.publishInterval = mqtt["publish_interval"];
  }

  settingsSave(*_settings);
  JsonDocument res; res["ok"] = true;
  sendJSON(200, res);
}

// ---- POST /api/reboot ----
static void handleReboot() {
  server.send(200, "application/json", "{\"ok\":true}");
  delay(500);
  ESP.restart();
}

// ---- GET /metrics ----
static void handleMetrics() {
  if (!_settings || !_settings->prometheusEnabled) { server.send(404, "text/plain", "disabled"); return; }
  if (!_data) { server.send(503, "text/plain", "no data"); return; }
  GrowattData& d = *_data;
  String out;
  out.reserve(3072);

  auto g = [&](const char* name, float val, const char* help) {
    out += "# HELP growatt_"; out += name; out += ' '; out += help; out += '\n';
    out += "# TYPE growatt_"; out += name; out += " gauge\n";
    out += "growatt_"; out += name; out += ' '; out += String(val, 2); out += '\n';
  };

  g("inverter_status",        d.inverterStatus,        "Inverter status code");
  g("pv1_voltage",            d.pv1Voltage,            "PV1 voltage V");
  g("pv1_current",            d.pv1Current,            "PV1 current A");
  g("pv1_power",              d.pv1Power,              "PV1 power W");
  g("pv2_voltage",            d.pv2Voltage,            "PV2 voltage V");
  g("pv2_current",            d.pv2Current,            "PV2 current A");
  g("pv2_power",              d.pv2Power,              "PV2 power W");
  g("pv_total_power",         d.pvTotalPower,          "Total PV power W");
  g("grid_voltage",           d.gridVoltage,           "Grid voltage V");
  g("grid_frequency",         d.gridFrequency,         "Grid frequency Hz");
  g("output_power",           d.outputPower,           "Inverter output power W");
  g("ac_power_to_grid",       d.acPowerToGrid,         "Real-time grid export power W (register 1023+1024)");
  g("ac_power_to_user",       d.acPowerToUser,         "Real-time grid import power W (register 1015+1016)");
  g("load_power",             d.loadPower,             "Real-time load power W (register 1031+1032)");
  g("ac_charge_to_battery",   d.acChargeToBAtt,        "AC charge power to battery W");
  g("battery_voltage",        d.batteryVoltage,        "Battery voltage V");
  g("battery_soc",            d.soc,                   "Battery state of charge percent");
  g("charge_power",           d.chargePower,           "Battery charge power W");
  g("discharge_power",        d.dischargePower,        "Battery discharge power W");
  g("battery_temperature",    d.batteryTemperature,    "Battery temperature C");
  g("inverter_temperature",   d.inverterTemp,          "Inverter temperature C");
  g("ipm_temperature",        d.ipmTemp,               "IPM temperature C");
  g("boost_temperature",      d.boostTemp,             "Boost temperature C");
  g("pv_energy_today",        d.pvEnergyToday,         "PV energy generated today kWh");
  g("charge_energy_today",    d.chargeEnergyToday,     "Battery charge energy today kWh");
  g("discharge_energy_today", d.dischargeEnergyToday,  "Battery discharge energy today kWh");
  g("energy_to_grid_today",   d.energyToGridToday,     "Energy exported to grid today kWh");
  g("energy_to_user_today",   d.energyToUserToday,     "Energy imported from grid today kWh");
  g("load_energy_today",      d.localLoadEnergyToday,  "Load energy today kWh");
  g("ac_charge_energy_today", d.acChargeEnergyToday,   "AC charge energy today kWh");
  g("total_generate_energy",  d.totalGenerateEnergy,   "Total lifetime generated energy kWh");
  g("charge_energy_total",    d.chargeEnergyTotal,     "Total lifetime charge energy kWh");
  g("discharge_energy_total", d.dischargeEnergyTotal,  "Total lifetime discharge energy kWh");
  g("energy_to_grid_total",   d.energyToGridTotal,     "Total lifetime export kWh");
  g("energy_to_user_total",   d.energyToUserTotal,     "Total lifetime import kWh");
  g("work_mode",              d.workMode,              "Work mode 0=LoadFirst 1=BattFirst 2=GridFirst");
  g("ac_charge_enabled",      d.acChargeEnabled ? 1:0, "AC charge from grid enabled");
  g("fault_code",             d.faultCode,             "Inverter fault code 0=no fault");
  g("warning_code",           d.warningCode,           "Inverter warning code 0=no warning");
  g("has_fault",              d.faultCode   != 0 ? 1:0,"1 if inverter has an active fault");
  g("has_warning",            d.warningCode != 0 ? 1:0,"1 if inverter has an active warning");

  server.send(200, "text/plain; version=0.0.4", out);
}

// ---- Setup ----
void webSetup(AppSettings& settings) {
  _settings = &settings;
  LittleFS.begin();

  server.on("/",                       HTTP_GET,  handleRoot);
  server.on("/api/status",             HTTP_GET,  handleStatus);
  server.on("/api/charge_schedule",    HTTP_GET,  handleChargeSchedule);
  server.on("/api/discharge_schedule", HTTP_GET,  handleDischargeSchedule);
  server.on("/api/config",             HTTP_GET,  handleGetConfig);
  server.on("/api/config",             HTTP_POST, handleSaveConfig);
  server.on("/api/reboot",             HTTP_POST, handleReboot);
  server.on("/api/verify",             HTTP_GET,  handleVerify);
  server.on("/api/register/read",      HTTP_GET,  handleRegisterRead);
  server.on("/api/register/write",     HTTP_POST, handleRegisterWrite);
  server.on("/metrics",                HTTP_GET,  handleMetrics);

  server.on("/api/time/sync", HTTP_POST, []() {
    if (_settings && _settings->controlLocked) {
      server.send(423, "application/json", "{\"error\":\"Controls are locked\"}");
      return;
    }
    String body = server.arg("plain");
    JsonDocument req;
    if (deserializeJson(req, body)) { server.send(400); return; }
    uint16_t year   = req["year"]   | 2024;
    uint8_t month   = req["month"]  | 1;
    uint8_t day     = req["day"]    | 1;
    uint8_t hour    = req["hour"]   | 0;
    uint8_t minute  = req["minute"] | 0;
    uint8_t second  = req["second"] | 0;
    bool ok = modbusWriteTime(year, month, day, hour, minute, second);
    JsonDocument res;
    res["ok"] = ok;
    String out; serializeJson(res, out);
    server.send(ok ? 200 : 500, "application/json", out);
  });

  server.on("/api/unlock", HTTP_POST, []() {
    String body = server.arg("plain");
    JsonDocument req;
    if (deserializeJson(req, body)) { server.send(400); return; }
    const char* pin = req["pin"] | "";
    if (strlen(_settings->controlPin) == 0 || strcmp(pin, _settings->controlPin) == 0) {
      _settings->controlLocked = false;
      settingsSave(*_settings);
      server.send(200, "application/json", "{\"ok\":true}");
    } else {
      server.send(403, "application/json", "{\"error\":\"Wrong PIN\"}");
    }
  });

  // All /api/control/* POST requests
  server.onNotFound([]() {
    if (server.method() == HTTP_POST && server.uri().startsWith("/api/control/"))
      handleControl();
    else
      server.send(404, "text/plain", "Not found");
  });

  server.begin();
}

void webLoop() { server.handleClient(); }

void webUpdateData(GrowattData& data, Schedule& cs, Schedule& ds) {
  _data = &data;
  _chargeSchedule = &cs;
  _dischargeSchedule = &ds;
}
