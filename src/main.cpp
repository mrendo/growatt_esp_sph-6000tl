#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <WiFiManager.h>
#include <LittleFS.h>
#include "settings.h"
#include "growatt.h"
#include "webui.h"
#include "mqtt_client.h"

// D1 Mini onboard LED is on GPIO2 (active LOW)
#define LED_PIN 2

AppSettings settings;
GrowattData inverterData;
Schedule chargeSchedule, dischargeSchedule;

unsigned long lastPoll = 0;
unsigned long lastMqttPublish = 0;

void setup() {
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, HIGH); // off initially (active LOW)

  LittleFS.begin();
  settingsLoad(settings);

  // Blink while connecting
  WiFiManager wm;
  wm.setHostname(settings.network.hostname);
  wm.setConfigPortalTimeout(120);

  // Blink LED during WiFi connection
  wm.setAPCallback([](WiFiManager* wm) {
    // Fast blink in AP/config mode
    for (int i = 0; i < 6; i++) {
      digitalWrite(LED_PIN, LOW); delay(100);
      digitalWrite(LED_PIN, HIGH); delay(100);
    }
  });

  wm.autoConnect("GrowattSetup", "growsolar");

  // Solid on = WiFi connected
  digitalWrite(LED_PIN, LOW);

  WiFi.hostname(settings.network.hostname);

  modbusInit(settings.inverter.slaveId);
  webSetup(settings);
  mqttSetup(settings);

  // Initial reads
  modbusReadData(inverterData);
  modbusReadChargeSchedule(chargeSchedule);
  modbusReadDischargeSchedule(dischargeSchedule);
  webUpdateData(inverterData, chargeSchedule, dischargeSchedule);
}

void loop() {
  webLoop();

  // LED: solid on = connected, slow blink = WiFi dropped
  if (WiFi.status() != WL_CONNECTED) {
    static unsigned long lastBlink = 0;
    static bool ledState = false;
    if (millis() - lastBlink > 500) {
      lastBlink = millis();
      ledState = !ledState;
      digitalWrite(LED_PIN, ledState ? LOW : HIGH);
    }
  } else {
    digitalWrite(LED_PIN, LOW); // solid on
  }

  unsigned long now = millis();

  // Poll inverter
  if (now - lastPoll >= (unsigned long)settings.inverter.pollInterval * 1000UL) {
    lastPoll = now;
    modbusReadData(inverterData);
    modbusReadChargeSchedule(chargeSchedule);
    modbusReadDischargeSchedule(dischargeSchedule);
    webUpdateData(inverterData, chargeSchedule, dischargeSchedule);
  }

  // MQTT
  if (settings.mqtt.enabled) {
    mqttLoop(inverterData, chargeSchedule, dischargeSchedule);
    if (now - lastMqttPublish >= (unsigned long)settings.mqtt.publishInterval * 1000UL) {
      lastMqttPublish = now;
      mqttPublish(inverterData);
    }
  }
}
