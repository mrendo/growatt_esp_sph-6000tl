#include "settings.h"
#include <LittleFS.h>
#include <ArduinoJson.h>

#define SETTINGS_FILE "/settings.json"

void settingsDefault(AppSettings& s) {
  strlcpy(s.network.hostname, "growatt", sizeof(s.network.hostname));
  s.inverter.slaveId = 1;
  s.inverter.pollInterval = 5;
  s.prometheusEnabled = true;
  s.controlLocked = false;
  strlcpy(s.controlPin, "", sizeof(s.controlPin));
  s.workMode = 0;
  s.evModeActive = false;
  s.evModeOriginalSOC = 10;
  s.mqtt.enabled = false;
  strlcpy(s.mqtt.broker, "", sizeof(s.mqtt.broker));
  s.mqtt.port = 1883;
  strlcpy(s.mqtt.username, "", sizeof(s.mqtt.username));
  strlcpy(s.mqtt.password, "", sizeof(s.mqtt.password));
  strlcpy(s.mqtt.deviceName, "Growatt SPH", sizeof(s.mqtt.deviceName));
  strlcpy(s.mqtt.topicPrefix, "growatt", sizeof(s.mqtt.topicPrefix));
  strlcpy(s.mqtt.discoveryPrefix, "homeassistant", sizeof(s.mqtt.discoveryPrefix));
  s.mqtt.publishInterval = 5;
}

void settingsLoad(AppSettings& s) {
  settingsDefault(s);
  if (!LittleFS.exists(SETTINGS_FILE)) return;
  File f = LittleFS.open(SETTINGS_FILE, "r");
  if (!f) return;
  JsonDocument doc;
  if (deserializeJson(doc, f)) { f.close(); return; }
  f.close();

  if (doc["hostname"].is<const char*>()) strlcpy(s.network.hostname, doc["hostname"], sizeof(s.network.hostname));
  if (doc["slaveId"].is<int>()) s.inverter.slaveId = doc["slaveId"];
  if (doc["pollInterval"].is<int>()) s.inverter.pollInterval = doc["pollInterval"];
  if (doc["prometheusEnabled"].is<bool>()) s.prometheusEnabled = doc["prometheusEnabled"];
  if (doc["controlLocked"].is<bool>()) s.controlLocked = doc["controlLocked"];
  if (doc["controlPin"].is<const char*>()) strlcpy(s.controlPin, doc["controlPin"], sizeof(s.controlPin));
  if (doc["workMode"].is<int>()) s.workMode = doc["workMode"];
  if (doc["evModeActive"].is<bool>()) s.evModeActive = doc["evModeActive"];
  if (doc["evModeOriginalSOC"].is<int>()) s.evModeOriginalSOC = doc["evModeOriginalSOC"];

  JsonObject mqtt = doc["mqtt"];
  if (!mqtt.isNull()) {
    if (mqtt["enabled"].is<bool>()) s.mqtt.enabled = mqtt["enabled"];
    if (mqtt["broker"].is<const char*>()) strlcpy(s.mqtt.broker, mqtt["broker"], sizeof(s.mqtt.broker));
    if (mqtt["port"].is<int>()) s.mqtt.port = mqtt["port"];
    if (mqtt["username"].is<const char*>()) strlcpy(s.mqtt.username, mqtt["username"], sizeof(s.mqtt.username));
    if (mqtt["password"].is<const char*>()) strlcpy(s.mqtt.password, mqtt["password"], sizeof(s.mqtt.password));
    if (mqtt["deviceName"].is<const char*>()) strlcpy(s.mqtt.deviceName, mqtt["deviceName"], sizeof(s.mqtt.deviceName));
    if (mqtt["topicPrefix"].is<const char*>()) strlcpy(s.mqtt.topicPrefix, mqtt["topicPrefix"], sizeof(s.mqtt.topicPrefix));
    if (mqtt["discoveryPrefix"].is<const char*>()) strlcpy(s.mqtt.discoveryPrefix, mqtt["discoveryPrefix"], sizeof(s.mqtt.discoveryPrefix));
    if (mqtt["publishInterval"].is<int>()) s.mqtt.publishInterval = mqtt["publishInterval"];
  }
}

void settingsSave(const AppSettings& s) {
  JsonDocument doc;
  doc["hostname"] = s.network.hostname;
  doc["slaveId"] = s.inverter.slaveId;
  doc["pollInterval"] = s.inverter.pollInterval;
  doc["prometheusEnabled"] = s.prometheusEnabled;
  doc["controlLocked"] = s.controlLocked;
  doc["controlPin"] = s.controlPin;
  doc["workMode"] = s.workMode;
  doc["evModeActive"] = s.evModeActive;
  doc["evModeOriginalSOC"] = s.evModeOriginalSOC;

  JsonObject mqtt = doc["mqtt"].to<JsonObject>();
  mqtt["enabled"] = s.mqtt.enabled;
  mqtt["broker"] = s.mqtt.broker;
  mqtt["port"] = s.mqtt.port;
  mqtt["username"] = s.mqtt.username;
  mqtt["password"] = s.mqtt.password;
  mqtt["deviceName"] = s.mqtt.deviceName;
  mqtt["topicPrefix"] = s.mqtt.topicPrefix;
  mqtt["discoveryPrefix"] = s.mqtt.discoveryPrefix;
  mqtt["publishInterval"] = s.mqtt.publishInterval;

  File f = LittleFS.open(SETTINGS_FILE, "w");
  if (!f) return;
  serializeJson(doc, f);
  f.close();
}
