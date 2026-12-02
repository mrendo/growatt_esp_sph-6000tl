#include "growatt.h"

ModbusMaster node;

void modbusInit(uint8_t slaveId) {
  Serial.begin(115200);
  node.begin(slaveId, Serial);
}

static bool readInputRegs(uint16_t start, uint16_t count, uint16_t* buf) {
  uint16_t done = 0;
  while (done < count) {
    uint16_t n = min((uint16_t)60, (uint16_t)(count - done));
    uint8_t res = node.readInputRegisters(start + done, n);
    if (res != node.ku8MBSuccess) return false;
    for (int i = 0; i < n; i++) buf[done + i] = node.getResponseBuffer(i);
    done += n;
  }
  return true;
}

static bool readHoldingRegs(uint16_t start, uint16_t count, uint16_t* buf) {
  uint8_t res = node.readHoldingRegisters(start, count);
  if (res != node.ku8MBSuccess) return false;
  for (int i = 0; i < count; i++) buf[i] = node.getResponseBuffer(i);
  return true;
}

static float reg32(uint16_t hi, uint16_t lo) {
  return ((uint32_t)hi << 16 | lo) * 0.1f;
}

bool modbusReadData(GrowattData& d) {
  d.valid = false;

  // ---- Fragment 1: registers 0-49 (PV, grid, AC output) ----
  uint16_t f1[50];
  if (!readInputRegs(0, 50, f1)) return false;
  d.inverterStatus = f1[0];
  d.pvTotalPower   = reg32(f1[1], f1[2]);
  d.pv1Voltage     = f1[3]  * 0.1f;
  d.pv1Current     = f1[4]  * 0.1f;
  d.pv1Power       = reg32(f1[5], f1[6]);
  d.pv2Voltage     = f1[7]  * 0.1f;
  d.pv2Current     = f1[8]  * 0.1f;
  d.pv2Power       = reg32(f1[9], f1[10]);
  d.outputPower    = reg32(f1[35], f1[36]);
  d.gridFrequency  = f1[37] * 0.01f;
  d.gridVoltage    = f1[38] * 0.1f;
  d.gridCurrent    = f1[39] * 0.1f;

  // ---- Fragment 2: registers 53-108 (energy totals, temps, faults) ----
  uint16_t f2[56];
  if (!readInputRegs(53, 56, f2)) return false;
  d.pvEnergyToday       = reg32(f2[0],  f2[1]);   // 53+54
  d.totalGenerateEnergy = reg32(f2[2],  f2[3]);   // 55+56
  d.pv1EnergyToday      = reg32(f2[6],  f2[7]);   // 59+60
  d.pv1EnergyTotal      = reg32(f2[8],  f2[9]);   // 61+62
  d.pv2EnergyToday      = reg32(f2[10], f2[11]);  // 63+64
  d.pv2EnergyTotal      = reg32(f2[12], f2[13]);  // 65+66
  d.pvEnergyTotal       = reg32(f2[38], f2[39]);  // 91+92
  d.inverterTemp        = f2[40] * 0.1f;           // 93
  d.ipmTemp             = f2[41] * 0.1f;           // 94
  d.boostTemp           = f2[42] * 0.1f;           // 95
  d.faultCode           = ((uint32_t)f2[52] << 16) | f2[53]; // 105+106
  d.warningCode         = ((uint32_t)f2[54] << 16) | f2[55]; // 107+108

  // ---- Fragment 3: registers 1009-1063 (battery, grid, load, energy) ----
  // Confirmed register map from Growatt124.cpp source:
  uint16_t f3[55];
  if (!readInputRegs(1009, 55, f3)) return false;
  // offset = addr - 1009
  d.dischargePower       = reg32(f3[0],  f3[1]);  // 1009+1010 DischargePower
  d.chargePower          = reg32(f3[2],  f3[3]);  // 1011+1012 ChargePower
  d.batteryVoltage       = f3[4]  * 0.1f;          // 1013 BatteryVoltage
  d.soc                  = f3[5];                   // 1014 SOC
  d.acPowerToUser        = reg32(f3[6],  f3[7]);  // 1015+1016 ACPowerToUser (grid import)
  d.acPowerToGrid        = reg32(f3[14], f3[15]); // 1023+1024 ACPowerToGrid (grid export)
  d.loadPower            = reg32(f3[22], f3[23]); // 1031+1032 INVPowerToLocalLoad
  d.batteryTemperature   = f3[31] * 1.0f;          // 1040 BatteryTemperature
  d.batteryState         = f3[32];                  // 1041 BatteryState
  d.acChargeToBAtt       = f3[33] * 0.1f;           // 1042 AC charge power to battery
  d.energyToUserToday    = reg32(f3[35], f3[36]); // 1044+1045 EnergyToUserToday
  d.energyToUserTotal    = reg32(f3[37], f3[38]); // 1046+1047 EnergyToUserTotal
  d.energyToGridToday    = reg32(f3[39], f3[40]); // 1048+1049 EnergyToGridToday
  d.energyToGridTotal    = reg32(f3[41], f3[42]); // 1050+1051 EnergyToGridTotal
  d.dischargeEnergyToday = reg32(f3[43], f3[44]); // 1052+1053 DischargeEnergyToday
  d.dischargeEnergyTotal = reg32(f3[45], f3[46]); // 1054+1055 DischargeEnergyTotal
  d.chargeEnergyToday    = reg32(f3[47], f3[48]); // 1056+1057 ChargeEnergyToday
  d.chargeEnergyTotal    = reg32(f3[49], f3[50]); // 1058+1059 ChargeEnergyTotal
  d.localLoadEnergyToday = reg32(f3[51], f3[52]); // 1060+1061 LocalLoadEnergyToday
  d.localLoadEnergyTotal = reg32(f3[53], f3[54]); // 1062+1063 LocalLoadEnergyTotal

  // ---- Fragment 4: registers 1124-1127 (AC charge energy) ----
  uint16_t f4[4];
  if (readInputRegs(1124, 4, f4)) {
    d.acChargeEnergyToday = reg32(f4[0], f4[1]);
    d.acChargeEnergyTotal = reg32(f4[2], f4[3]);
  }

  // ---- Work mode from input register 3144 ----
  uint16_t wm[1];
  if (readInputRegs(3144, 1, wm)) d.workMode = wm[0];
  else d.workMode = 0;

  // ---- Holding registers: control settings (read-only, not written) ----
  uint16_t h[3];
  if (readHoldingRegs(1070, 2, h)) {
    d.gridFirstChargePower = h[0];
    d.gridFirstStopSOC     = h[1];
  }
  if (readHoldingRegs(1090, 3, h)) {
    d.batteryFirstChargePower = h[0];
    d.batteryFirstStopSOC     = h[1];
    d.acChargeEnabled         = h[2] == 1;
  }

  // ---- Inverter time from holding registers 45-50 (read every 12th poll ~1 min) ----
  static uint8_t timePollCount = 0;
  if (++timePollCount >= 12) {
    timePollCount = 0;
    uint16_t t[6];
    if (readHoldingRegs(45, 6, t)) {
      d.timeYear   = t[0] < 100 ? t[0] + 2000 : t[0];
      d.timeMonth  = t[1];
      d.timeDay    = t[2];
      d.timeHour   = t[3];
      d.timeMinute = t[4];
      d.timeSecond = t[5];
      d.timeValid  = true;
    }
  }
  // Keep previous time values if not refreshed this poll

  d.valid = true;
  return true;
}

bool modbusReadChargeSchedule(Schedule& s) {
  uint16_t buf[9];
  if (!readHoldingRegs(1100, 9, buf)) return false;
  for (int i = 0; i < 3; i++) {
    s.slots[i].startHour = buf[i*3] >> 8;
    s.slots[i].startMin  = buf[i*3] & 0xFF;
    s.slots[i].stopHour  = buf[i*3+1] >> 8;
    s.slots[i].stopMin   = buf[i*3+1] & 0xFF;
    s.slots[i].enabled   = buf[i*3+2] == 1;
  }
  return true;
}

bool modbusReadDischargeSchedule(Schedule& s) {
  uint16_t buf[9];
  if (!readHoldingRegs(1080, 9, buf)) return false;
  for (int i = 0; i < 3; i++) {
    s.slots[i].startHour = buf[i*3] >> 8;
    s.slots[i].startMin  = buf[i*3] & 0xFF;
    s.slots[i].stopHour  = buf[i*3+1] >> 8;
    s.slots[i].stopMin   = buf[i*3+1] & 0xFF;
    s.slots[i].enabled   = buf[i*3+2] == 1;
  }
  return true;
}

// ---- WRITE FUNCTIONS ----
// Single register writes to 1070-1092 confirmed safe via manual testing.
// Work mode and schedule writes still disabled pending further research.

bool modbusWriteStandby(bool standby) {
  return node.writeSingleRegister(0, standby ? 0 : 1) == node.ku8MBSuccess;
}

bool modbusWriteBatteryFirstStopSOC(uint8_t soc) {
  return node.writeSingleRegister(1091, soc) == node.ku8MBSuccess;
}

bool modbusWriteBatteryFirstChargePower(uint8_t power) {
  return node.writeSingleRegister(1090, power) == node.ku8MBSuccess;
}

bool modbusWriteGridFirstStopSOC(uint8_t soc) {
  return node.writeSingleRegister(1071, soc) == node.ku8MBSuccess;
}

bool modbusWriteGridFirstChargePower(uint8_t power) {
  return node.writeSingleRegister(1070, power) == node.ku8MBSuccess;
}

bool modbusWriteACChargeEnabled(bool enabled) {
  return node.writeSingleRegister(1092, enabled ? 1 : 0) == node.ku8MBSuccess;
}

bool modbusWriteWorkMode(uint8_t mode) {
  // Work mode is controlled by time slot enables:
  // Load First    = disable all 6 slot enables
  // Battery First = disable Grid First slots, write BF slot 3 = 00:00-23:59, enable
  // Grid First    = disable Battery First slots, write GF slot 1 = 00:00-23:59, enable
  bool ok = true;

  if (mode == 0) {
    // Load First: disable all slots
    ok &= node.writeSingleRegister(1082, 0) == node.ku8MBSuccess;
    ok &= node.writeSingleRegister(1085, 0) == node.ku8MBSuccess;
    ok &= node.writeSingleRegister(1088, 0) == node.ku8MBSuccess;
    ok &= node.writeSingleRegister(1102, 0) == node.ku8MBSuccess;
    ok &= node.writeSingleRegister(1105, 0) == node.ku8MBSuccess;
    ok &= node.writeSingleRegister(1108, 0) == node.ku8MBSuccess;

  } else if (mode == 1) {
    // Battery First: disable GF slots, write BF slot 3 = 00:00-23:59
    ok &= node.writeSingleRegister(1082, 0)      == node.ku8MBSuccess;
    ok &= node.writeSingleRegister(1085, 0)      == node.ku8MBSuccess;
    ok &= node.writeSingleRegister(1088, 0)      == node.ku8MBSuccess;
    ok &= node.writeSingleRegister(1108, 0)      == node.ku8MBSuccess; // disable first
    ok &= node.writeSingleRegister(1106, 0x0000) == node.ku8MBSuccess; // start 00:00
    ok &= node.writeSingleRegister(1107, 0x173B) == node.ku8MBSuccess; // stop  23:59
    ok &= node.writeSingleRegister(1108, 1)      == node.ku8MBSuccess; // enable

  } else if (mode == 2) {
    // Grid First: disable BF slots, write GF slot 1 = 00:00-23:59
    ok &= node.writeSingleRegister(1102, 0)      == node.ku8MBSuccess;
    ok &= node.writeSingleRegister(1105, 0)      == node.ku8MBSuccess;
    ok &= node.writeSingleRegister(1108, 0)      == node.ku8MBSuccess;
    ok &= node.writeSingleRegister(1082, 0)      == node.ku8MBSuccess; // disable first
    ok &= node.writeSingleRegister(1080, 0x0000) == node.ku8MBSuccess; // start 00:00
    ok &= node.writeSingleRegister(1081, 0x173B) == node.ku8MBSuccess; // stop  23:59
    ok &= node.writeSingleRegister(1082, 1)      == node.ku8MBSuccess; // enable
  }

  return ok;
}

bool modbusWriteChargeSlot(uint8_t slot, TimeSlot ts) {
  if (slot < 1 || slot > 3) return false;
  uint16_t base = 1100 + (slot - 1) * 3; // 1100, 1103, 1106
  uint16_t startVal = ((uint16_t)ts.startHour << 8) | ts.startMin;
  uint16_t stopVal  = ((uint16_t)ts.stopHour  << 8) | ts.stopMin;
  bool ok = true;
  ok &= node.writeSingleRegister(base + 2, 0)        == node.ku8MBSuccess; // disable first
  ok &= node.writeSingleRegister(base,     startVal) == node.ku8MBSuccess; // start time
  ok &= node.writeSingleRegister(base + 1, stopVal)  == node.ku8MBSuccess; // stop time
  ok &= node.writeSingleRegister(base + 2, ts.enabled ? 1 : 0) == node.ku8MBSuccess; // enable
  return ok;
}

bool modbusWriteDischargeSlot(uint8_t slot, TimeSlot ts) {
  if (slot < 1 || slot > 3) return false;
  uint16_t base = 1080 + (slot - 1) * 3; // 1080, 1083, 1086
  uint16_t startVal = ((uint16_t)ts.startHour << 8) | ts.startMin;
  uint16_t stopVal  = ((uint16_t)ts.stopHour  << 8) | ts.stopMin;
  bool ok = true;
  ok &= node.writeSingleRegister(base + 2, 0)        == node.ku8MBSuccess; // disable first
  ok &= node.writeSingleRegister(base,     startVal) == node.ku8MBSuccess; // start time
  ok &= node.writeSingleRegister(base + 1, stopVal)  == node.ku8MBSuccess; // stop time
  ok &= node.writeSingleRegister(base + 2, ts.enabled ? 1 : 0) == node.ku8MBSuccess; // enable
  return ok;
}

bool modbusWriteTime(uint16_t year, uint8_t month, uint8_t day,
                     uint8_t hour, uint8_t minute, uint8_t second) {
  uint16_t values[6] = {
    (uint16_t)(year > 2000 ? year - 2000 : year),
    month, day, hour, minute, second
  };
  node.setTransmitBuffer(0, values[0]);
  node.setTransmitBuffer(1, values[1]);
  node.setTransmitBuffer(2, values[2]);
  node.setTransmitBuffer(3, values[3]);
  node.setTransmitBuffer(4, values[4]);
  node.setTransmitBuffer(5, values[5]);
  return node.writeMultipleRegisters(45, 6) == node.ku8MBSuccess;
}
