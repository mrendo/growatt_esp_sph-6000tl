#pragma once
#include <Arduino.h>

struct MqttSettings {
  bool enabled;
  char broker[64];
  uint16_t port;
  char username[32];
  char password[32];
  char deviceName[32];
  char topicPrefix[32];
  char discoveryPrefix[32];
  uint16_t publishInterval;
};

struct InverterSettings {
  uint8_t slaveId;
  uint16_t pollInterval;
};

struct NetworkSettings {
  char hostname[32];
};

struct AppSettings {
  NetworkSettings network;
  InverterSettings inverter;
  MqttSettings mqtt;
  bool prometheusEnabled;
  bool controlLocked;
  char controlPin[8];
  uint8_t workMode;            // last set work mode 0=Load First 1=Batt First 2=Grid First
  bool evModeActive;           // whether EV mode is currently on
  uint8_t evModeOriginalSOC;   // Grid First stop SOC saved before EV mode enabled
};

void settingsLoad(AppSettings& settings);
void settingsSave(const AppSettings& settings);
void settingsDefault(AppSettings& settings);
