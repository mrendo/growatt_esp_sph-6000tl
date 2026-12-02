#pragma once
#include "growatt.h"
#include "settings.h"

void mqttSetup(AppSettings& settings);
void mqttLoop(GrowattData& data, Schedule& chargeSchedule, Schedule& dischargeSchedule);
void mqttPublish(GrowattData& data);
void mqttPublishDiscovery(AppSettings& settings);
bool mqttConnected();
