#include "mqtt_client.h"
#include <PubSubClient.h>
#include <ESP8266WiFi.h>
#include <ArduinoJson.h>

static WiFiClient wifiClient;
static PubSubClient mqtt(wifiClient);
static AppSettings* _settings = nullptr;
static GrowattData* _latestData = nullptr;
static Schedule* _chargeSchedule = nullptr;
static Schedule* _dischargeSchedule = nullptr;

// Forward declarations
static void onMessage(char* topic, byte* payload, unsigned int length);
static void publishDiscoverySensor(const char* name, const char* id,
    const char* stateTopic, const char* valueTemplate,
    const char* unit, const char* deviceClass, const char* stateClass);
static void publishDiscoveryNumber(const char* name, const char* id,
    const char* stateTopic, const char* cmdTopic,
    const char* valueTemplate, int min, int max, const char* unit);
static void publishDiscoverySwitch(const char* name, const char* id,
    const char* stateTopic, const char* cmdTopic, const char* valueTemplate);
static void publishDiscoverySelect(const char* name, const char* id,
    const char* stateTopic, const char* cmdTopic, const char* valueTemplate);

static char statusTopic[80];
static char cmdTopic[80];
static char willTopic[80];

void mqttSetup(AppSettings& settings) {
  _settings = &settings;
  if (!settings.mqtt.enabled || strlen(settings.mqtt.broker) == 0) return;

  snprintf(statusTopic, sizeof(statusTopic), "%s/status", settings.mqtt.topicPrefix);
  snprintf(cmdTopic,    sizeof(cmdTopic),    "%s/cmd",    settings.mqtt.topicPrefix);
  snprintf(willTopic,   sizeof(willTopic),   "%s/online", settings.mqtt.topicPrefix);

  mqtt.setServer(settings.mqtt.broker, settings.mqtt.port);
  mqtt.setCallback(onMessage);
  mqtt.setBufferSize(1024);
}

bool mqttConnected() { return mqtt.connected(); }

static bool mqttReconnect() {
  if (!_settings || !_settings->mqtt.enabled) return false;
  char clientId[32];
  snprintf(clientId, sizeof(clientId), "growatt_%06X", ESP.getChipId());

  bool ok;
  if (strlen(_settings->mqtt.username) > 0) {
    ok = mqtt.connect(clientId,
      _settings->mqtt.username, _settings->mqtt.password,
      willTopic, 0, true, "offline");
  } else {
    ok = mqtt.connect(clientId, nullptr, nullptr, willTopic, 0, true, "offline");
  }

  if (ok) {
    mqtt.publish(willTopic, "online", true);
    // Subscribe to command topics
    char sub[80];
    snprintf(sub, sizeof(sub), "%s/cmd/#", _settings->mqtt.topicPrefix);
    mqtt.subscribe(sub);
    mqttPublishDiscovery(*_settings);
  }
  return ok;
}

void mqttLoop(GrowattData& data, Schedule& chargeSchedule, Schedule& dischargeSchedule) {
  if (!_settings || !_settings->mqtt.enabled) return;
  _latestData = &data;
  _chargeSchedule = &chargeSchedule;
  _dischargeSchedule = &dischargeSchedule;

  if (!mqtt.connected()) {
    static unsigned long lastRetry = 0;
    if (millis() - lastRetry > 10000) {
      lastRetry = millis();
      mqttReconnect();
    }
  }
  mqtt.loop();
}

void mqttPublish(GrowattData& data) {
  if (!_settings || !_settings->mqtt.enabled || !mqtt.connected()) return;

  JsonDocument doc;
  doc["status"]             = data.inverterStatus;
  doc["pv1_voltage"]        = data.pv1Voltage;
  doc["pv1_current"]        = data.pv1Current;
  doc["pv1_power"]          = data.pv1Power;
  doc["pv2_voltage"]        = data.pv2Voltage;
  doc["pv2_current"]        = data.pv2Current;
  doc["pv2_power"]          = data.pv2Power;
  doc["pv_total_power"]     = data.pvTotalPower;
  doc["grid_voltage"]       = data.gridVoltage;
  doc["grid_frequency"]     = data.gridFrequency;
  doc["output_power"]       = data.outputPower;
  doc["load_power"]         = data.loadPower;
  doc["ac_to_grid"]         = data.acPowerToGrid;
  doc["ac_to_user"]         = data.acPowerToUser;
  doc["battery_voltage"]    = data.batteryVoltage;
  doc["soc"]                = data.soc;
  doc["charge_power"]       = data.chargePower;
  doc["discharge_power"]    = data.dischargePower;
  doc["battery_temp"]       = data.batteryTemperature;
  doc["battery_state"]      = data.batteryState;
  doc["inverter_temp"]      = data.inverterTemp;
  doc["ipm_temp"]           = data.ipmTemp;
  doc["boost_temp"]         = data.boostTemp;
  doc["pv_energy_today"]    = data.pvEnergyToday;
  doc["charge_today"]       = data.chargeEnergyToday;
  doc["discharge_today"]    = data.dischargeEnergyToday;
  doc["to_grid_today"]      = data.energyToGridToday;
  doc["to_user_today"]      = data.energyToUserToday;
  doc["load_today"]         = data.localLoadEnergyToday;
  doc["total_generate"]     = data.totalGenerateEnergy;
  doc["work_mode"]          = data.workMode;
  doc["ac_charge_enabled"]  = data.acChargeEnabled;
  doc["ev_mode_active"]     = (data.gridFirstStopSOC >= 100); // derive EV mode from stop SOC
  doc["batt_first_stop_soc"]= data.batteryFirstStopSOC;
  doc["grid_first_stop_soc"]= data.gridFirstStopSOC;

  char buf[1024];
  serializeJson(doc, buf, sizeof(buf));
  mqtt.publish(statusTopic, buf, true);
}

static void onMessage(char* topic, byte* payload, unsigned int length) {
  char msg[64];
  if (length >= sizeof(msg)) return;
  memcpy(msg, payload, length);
  msg[length] = '\0';

  String t = String(topic);
  String prefix = String(_settings->mqtt.topicPrefix) + "/cmd/";

  if (t == prefix + "work_mode") {
    uint8_t mode = atoi(msg);
    if (mode <= 2) modbusWriteWorkMode(mode);
  } else if (t == prefix + "ac_charge") {
    modbusWriteACChargeEnabled(String(msg) == "ON");
  } else if (t == prefix + "ev_mode") {
    bool enable = (String(msg) == "ON");
    if (enable) {
      modbusWriteGridFirstStopSOC(100);
    } else {
      modbusWriteGridFirstStopSOC(10);
    }
  } else if (t == prefix + "batt_first_stop_soc") {
    uint8_t v = atoi(msg);
    if (v <= 100) modbusWriteBatteryFirstStopSOC(v);
  } else if (t == prefix + "batt_first_charge_power") {
    uint8_t v = atoi(msg);
    if (v <= 100) modbusWriteBatteryFirstChargePower(v);
  } else if (t == prefix + "grid_first_stop_soc") {
    uint8_t v = atoi(msg);
    if (v <= 100) modbusWriteGridFirstStopSOC(v);
  } else if (t == prefix + "grid_first_charge_power") {
    uint8_t v = atoi(msg);
    if (v <= 100) modbusWriteGridFirstChargePower(v);
  }
  // Timeslot commands: cmd/charge_slot_1 etc. handled via JSON
  else if (t.startsWith(prefix + "charge_slot_")) {
    uint8_t slot = t.charAt(prefix.length() + 12) - '0';
    JsonDocument doc;
    if (!deserializeJson(doc, msg) && slot >= 1 && slot <= 3) {
      TimeSlot ts;
      ts.startHour = doc["start_hour"] | 0;
      ts.startMin  = doc["start_min"]  | 0;
      ts.stopHour  = doc["stop_hour"]  | 0;
      ts.stopMin   = doc["stop_min"]   | 0;
      ts.enabled   = doc["enabled"]    | false;
      modbusWriteChargeSlot(slot, ts);
    }
  } else if (t.startsWith(prefix + "discharge_slot_")) {
    uint8_t slot = t.charAt(prefix.length() + 15) - '0';
    JsonDocument doc;
    if (!deserializeJson(doc, msg) && slot >= 1 && slot <= 3) {
      TimeSlot ts;
      ts.startHour = doc["start_hour"] | 0;
      ts.startMin  = doc["start_min"]  | 0;
      ts.stopHour  = doc["stop_hour"]  | 0;
      ts.stopMin   = doc["stop_min"]   | 0;
      ts.enabled   = doc["enabled"]    | false;
      modbusWriteDischargeSlot(slot, ts);
    }
  }
}

// ---- Home Assistant discovery helpers ----
static void haDeviceJson(JsonObject& device, AppSettings& s) {
  device["name"]         = s.mqtt.deviceName;
  device["manufacturer"] = "Growatt";
  device["model"]        = "SPH-6000TL";
  char uid[32];
  snprintf(uid, sizeof(uid), "growatt_%06X", ESP.getChipId());
  device["identifiers"][0] = uid;
}

static void publishDiscoverySensor(const char* name, const char* id,
    const char* stateTopic, const char* valueTemplate,
    const char* unit, const char* deviceClass, const char* stateClass) {
  JsonDocument doc;
  char uid[48];
  snprintf(uid, sizeof(uid), "growatt_%06X_%s", ESP.getChipId(), id);
  doc["unique_id"]       = uid;
  doc["name"]            = name;
  doc["state_topic"]     = stateTopic;
  doc["value_template"]  = valueTemplate;
  if (unit)        doc["unit_of_measurement"] = unit;
  if (deviceClass) doc["device_class"]        = deviceClass;
  if (stateClass)  doc["state_class"]         = stateClass;
  JsonObject device = doc["device"].to<JsonObject>();
  haDeviceJson(device, *_settings);

  char topic[100];
  snprintf(topic, sizeof(topic), "%s/sensor/%s/config",
    _settings->mqtt.discoveryPrefix, uid);
  char buf[512];
  serializeJson(doc, buf, sizeof(buf));
  mqtt.publish(topic, buf, true);
}

static void publishDiscoveryNumber(const char* name, const char* id,
    const char* stateTopic, const char* cmdTopic,
    const char* valueTemplate, int min, int max, const char* unit) {
  JsonDocument doc;
  char uid[48];
  snprintf(uid, sizeof(uid), "growatt_%06X_%s", ESP.getChipId(), id);
  doc["unique_id"]      = uid;
  doc["name"]           = name;
  doc["state_topic"]    = stateTopic;
  doc["command_topic"]  = cmdTopic;
  doc["value_template"] = valueTemplate;
  doc["min"]            = min;
  doc["max"]            = max;
  if (unit) doc["unit_of_measurement"] = unit;
  JsonObject device = doc["device"].to<JsonObject>();
  haDeviceJson(device, *_settings);

  char topic[100];
  snprintf(topic, sizeof(topic), "%s/number/%s/config",
    _settings->mqtt.discoveryPrefix, uid);
  char buf[512];
  serializeJson(doc, buf, sizeof(buf));
  mqtt.publish(topic, buf, true);
}

static void publishDiscoverySwitch(const char* name, const char* id,
    const char* stateTopic, const char* cmdTopic, const char* valueTemplate) {
  JsonDocument doc;
  char uid[48];
  snprintf(uid, sizeof(uid), "growatt_%06X_%s", ESP.getChipId(), id);
  doc["unique_id"]       = uid;
  doc["name"]            = name;
  doc["state_topic"]     = stateTopic;
  doc["command_topic"]   = cmdTopic;
  doc["value_template"]  = valueTemplate;
  doc["payload_on"]      = "ON";
  doc["payload_off"]     = "OFF";
  doc["state_on"]        = "true";
  doc["state_off"]       = "false";
  JsonObject device = doc["device"].to<JsonObject>();
  haDeviceJson(device, *_settings);

  char topic[100];
  snprintf(topic, sizeof(topic), "%s/switch/%s/config",
    _settings->mqtt.discoveryPrefix, uid);
  char buf[512];
  serializeJson(doc, buf, sizeof(buf));
  mqtt.publish(topic, buf, true);
}

static void publishDiscoverySelect(const char* name, const char* id,
    const char* stateTopic, const char* cmdTopic, const char* valueTemplate) {
  JsonDocument doc;
  char uid[48];
  snprintf(uid, sizeof(uid), "growatt_%06X_%s", ESP.getChipId(), id);
  doc["unique_id"]      = uid;
  doc["name"]           = name;
  doc["state_topic"]    = stateTopic;
  doc["command_topic"]  = cmdTopic;
  doc["value_template"] = valueTemplate;
  JsonArray opts = doc["options"].to<JsonArray>();
  opts.add("Load First");
  opts.add("Battery First");
  opts.add("Grid First");
  JsonObject device = doc["device"].to<JsonObject>();
  haDeviceJson(device, *_settings);

  char topic[100];
  snprintf(topic, sizeof(topic), "%s/select/%s/config",
    _settings->mqtt.discoveryPrefix, uid);
  char buf[512];
  serializeJson(doc, buf, sizeof(buf));
  mqtt.publish(topic, buf, true);
}

void mqttPublishDiscovery(AppSettings& s) {
  if (!mqtt.connected()) return;
  char st[80], ct[80];
  snprintf(st, sizeof(st), "%s/status", s.mqtt.topicPrefix);

  // Sensors
  publishDiscoverySensor("PV1 Power",        "pv1_power",    st, "{{value_json.pv1_power}}",     "W",   "power",  "measurement");
  publishDiscoverySensor("PV2 Power",        "pv2_power",    st, "{{value_json.pv2_power}}",     "W",   "power",  "measurement");
  publishDiscoverySensor("PV Total Power",   "pv_total",     st, "{{value_json.pv_total_power}}","W",   "power",  "measurement");
  publishDiscoverySensor("PV1 Voltage",      "pv1_volt",     st, "{{value_json.pv1_voltage}}",   "V",   "voltage","measurement");
  publishDiscoverySensor("PV2 Voltage",      "pv2_volt",     st, "{{value_json.pv2_voltage}}",   "V",   "voltage","measurement");
  publishDiscoverySensor("Grid Voltage",     "grid_volt",    st, "{{value_json.grid_voltage}}",  "V",   "voltage","measurement");
  publishDiscoverySensor("Grid Frequency",   "grid_freq",    st, "{{value_json.grid_frequency}}","Hz",  "frequency","measurement");
  publishDiscoverySensor("Output Power",     "output_pwr",   st, "{{value_json.output_power}}",  "W",   "power",  "measurement");
  publishDiscoverySensor("Load Power",       "load_pwr",     st, "{{value_json.load_power}}",    "W",   "power",  "measurement");
  publishDiscoverySensor("AC to Grid",       "ac_grid",      st, "{{value_json.ac_to_grid}}",    "W",   "power",  "measurement");
  publishDiscoverySensor("AC to User",       "ac_user",      st, "{{value_json.ac_to_user}}",    "W",   "power",  "measurement");
  publishDiscoverySensor("Battery Voltage",  "batt_volt",    st, "{{value_json.battery_voltage}}","V",  "voltage","measurement");
  publishDiscoverySensor("Battery SOC",      "soc",          st, "{{value_json.soc}}",           "%",   "battery","measurement");
  publishDiscoverySensor("Charge Power",     "chg_pwr",      st, "{{value_json.charge_power}}",  "W",   "power",  "measurement");
  publishDiscoverySensor("Discharge Power",  "dischg_pwr",   st, "{{value_json.discharge_power}}","W",  "power",  "measurement");
  publishDiscoverySensor("Battery Temp",     "batt_temp",    st, "{{value_json.battery_temp}}",  "°C",  "temperature","measurement");
  publishDiscoverySensor("Inverter Temp",    "inv_temp",     st, "{{value_json.inverter_temp}}", "°C",  "temperature","measurement");
  publishDiscoverySensor("PV Energy Today",  "pv_today",     st, "{{value_json.pv_energy_today}}","kWh","energy", "total_increasing");
  publishDiscoverySensor("Total Generated",  "total_gen",    st, "{{value_json.total_generate}}","kWh", "energy", "total_increasing");
  publishDiscoverySensor("To Grid Today",    "grid_today",   st, "{{value_json.to_grid_today}}", "kWh", "energy", "total_increasing");
  publishDiscoverySensor("To User Today",    "user_today",   st, "{{value_json.to_user_today}}", "kWh", "energy", "total_increasing");
  publishDiscoverySensor("Charge Today",     "chg_today",    st, "{{value_json.charge_today}}",  "kWh", "energy", "total_increasing");
  publishDiscoverySensor("Discharge Today",  "dischg_today", st, "{{value_json.discharge_today}}","kWh","energy", "total_increasing");
  publishDiscoverySensor("Load Today",       "load_today",   st, "{{value_json.load_today}}",    "kWh", "energy", "total_increasing");

  // Controls
  snprintf(ct, sizeof(ct), "%s/cmd/ac_charge", s.mqtt.topicPrefix);
  publishDiscoverySwitch("AC Charge", "ac_charge_sw", st, ct, "{{value_json.ac_charge_enabled}}");

  snprintf(ct, sizeof(ct), "%s/cmd/ev_mode", s.mqtt.topicPrefix);
  publishDiscoverySwitch("EV Charging Mode", "ev_mode_sw", st, ct, "{{value_json.ev_mode_active}}");

  snprintf(ct, sizeof(ct), "%s/cmd/batt_first_stop_soc", s.mqtt.topicPrefix);
  publishDiscoveryNumber("Battery First Stop SOC", "batt_stop_soc", st, ct, "{{value_json.batt_first_stop_soc}}", 0, 100, "%");

  snprintf(ct, sizeof(ct), "%s/cmd/batt_first_charge_power", s.mqtt.topicPrefix);
  publishDiscoveryNumber("Battery First Charge Power", "batt_chg_pwr", st, ct, "{{value_json.batt_first_charge_power}}", 0, 100, "%");

  snprintf(ct, sizeof(ct), "%s/cmd/grid_first_stop_soc", s.mqtt.topicPrefix);
  publishDiscoveryNumber("Grid First Stop SOC", "grid_stop_soc", st, ct, "{{value_json.grid_first_stop_soc}}", 0, 100, "%");

  snprintf(ct, sizeof(ct), "%s/cmd/grid_first_charge_power", s.mqtt.topicPrefix);
  publishDiscoveryNumber("Grid First Charge Power", "grid_chg_pwr", st, ct, "{{value_json.grid_first_charge_power}}", 0, 100, "%");

  snprintf(ct, sizeof(ct), "%s/cmd/work_mode", s.mqtt.topicPrefix);
  publishDiscoverySelect("Work Mode", "work_mode", st, ct, "{{['Load First','Battery First','Grid First'][value_json.work_mode|int]}}");
}
