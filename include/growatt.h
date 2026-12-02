#pragma once
#include <Arduino.h>
#include <ModbusMaster.h>

struct GrowattData {
  bool valid;
  // Status
  uint8_t inverterStatus;
  // PV
  float pv1Voltage, pv1Current, pv1Power;
  float pv2Voltage, pv2Current, pv2Power;
  float pvTotalPower;
  // Grid / AC
  float gridVoltage, gridCurrent, gridFrequency;
  float outputPower;
  float acPowerToUser;
  float acPowerToGrid;
  // Load
  float loadPower;
  // Battery
  float batteryVoltage;
  float chargePower, dischargePower;
  float acChargeToBAtt;
  uint8_t soc;
  float batteryTemperature;
  uint8_t batteryState;
  // Temperatures
  float inverterTemp, ipmTemp, boostTemp;
  // Energy today
  float pvEnergyToday, pv1EnergyToday, pv2EnergyToday;
  float chargeEnergyToday, dischargeEnergyToday;
  float energyToGridToday, energyToUserToday;
  float localLoadEnergyToday, acChargeEnergyToday;
  // Energy total
  float pvEnergyTotal, pv1EnergyTotal, pv2EnergyTotal;
  float chargeEnergyTotal, dischargeEnergyTotal;
  float energyToGridTotal, energyToUserTotal;
  float localLoadEnergyTotal, acChargeEnergyTotal;
  float totalGenerateEnergy;
  // Control settings (read from holding registers, not written in safe mode)
  uint8_t workMode;
  uint8_t batteryFirstChargePower;
  uint8_t batteryFirstStopSOC;
  bool acChargeEnabled;
  uint8_t gridFirstChargePower;
  uint8_t gridFirstStopSOC;
  // Faults
  uint32_t faultCode;
  uint32_t warningCode;
  // Inverter time
  bool timeValid;
  uint16_t timeYear;
  uint8_t timeMonth, timeDay, timeHour, timeMinute, timeSecond;
};

struct TimeSlot {
  uint8_t startHour, startMin;
  uint8_t stopHour, stopMin;
  bool enabled;
};

struct Schedule {
  TimeSlot slots[3];
};

void modbusInit(uint8_t slaveId);
bool modbusReadData(GrowattData& data);
bool modbusReadChargeSchedule(Schedule& schedule);
bool modbusReadDischargeSchedule(Schedule& schedule);

// Safe writes
bool modbusWriteStandby(bool standby);
bool modbusWriteTime(uint16_t year, uint8_t month, uint8_t day,
                     uint8_t hour, uint8_t minute, uint8_t second);

// Disabled in safe mode - return false
bool modbusWriteWorkMode(uint8_t mode);
bool modbusWriteBatteryFirstStopSOC(uint8_t soc);
bool modbusWriteBatteryFirstChargePower(uint8_t power);
bool modbusWriteGridFirstStopSOC(uint8_t soc);
bool modbusWriteGridFirstChargePower(uint8_t power);
bool modbusWriteACChargeEnabled(bool enabled);
bool modbusWriteChargeSlot(uint8_t slot, TimeSlot ts);
bool modbusWriteDischargeSlot(uint8_t slot, TimeSlot ts);
