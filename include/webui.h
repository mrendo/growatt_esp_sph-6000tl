#pragma once
#include "growatt.h"
#include "settings.h"

void webSetup(AppSettings& settings);
void webLoop();
void webUpdateData(GrowattData& data, Schedule& chargeSchedule, Schedule& dischargeSchedule);
