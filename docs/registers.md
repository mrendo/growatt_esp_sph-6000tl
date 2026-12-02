# Growatt SPH-6000TL — Confirmed Modbus Register Map

All registers confirmed via live testing on a SPH-6000TL with Growatt ARK batteries, protocol 124, connected via Wemos D1 Mini (CH340) on the inverter USB port.

## Holding Registers (Function 03 read / 06 write)

### General

| Address | Name | Values / Notes |
|---------|------|----------------|
| 0 | On/Standby | 1=On, 0=Standby ✅ |
| 45 | Year | Store as year-2000 (e.g. 26 for 2026) ✅ |
| 46 | Month | 1-12 ✅ |
| 47 | Day | 1-31 ✅ |
| 48 | Hour | 0-23 ✅ |
| 49 | Minute | 0-59 ✅ |
| 50 | Second | 0-59 ✅ |

### Grid First Settings

| Address | Name | Values / Notes |
|---------|------|----------------|
| 1070 | Charge Power Rate | 0-100 (%) ✅ |
| 1071 | Stop SOC (discharge until) | 0-100 (%) ✅ — set to 100 to prevent discharge |
| 1080 | Slot 1 Start Time | High byte=hour, low byte=min |
| 1081 | Slot 1 Stop Time | High byte=hour, low byte=min |
| 1082 | Slot 1 Enable | 1=enabled, 0=disabled ✅ — enabling activates Grid First mode |
| 1083 | Slot 2 Start Time | High byte=hour, low byte=min |
| 1084 | Slot 2 Stop Time | High byte=hour, low byte=min |
| 1085 | Slot 2 Enable | 1=enabled, 0=disabled |
| 1086 | Slot 3 Start Time | High byte=hour, low byte=min |
| 1087 | Slot 3 Stop Time | High byte=hour, low byte=min |
| 1088 | Slot 3 Enable | 1=enabled, 0=disabled |

### Battery First Settings

| Address | Name | Values / Notes |
|---------|------|----------------|
| 1090 | Charge Power Rate | 0-100 (%) ✅ |
| 1091 | Stop SOC (charge until) | 0-100 (%) ✅ |
| 1092 | AC Charge Enable | 1=enabled, 0=disabled ✅ |
| 1100 | Slot 1 Start Time | High byte=hour, low byte=min |
| 1101 | Slot 1 Stop Time | High byte=hour, low byte=min |
| 1102 | Slot 1 Enable | 1=enabled, 0=disabled ✅ — enabling activates Battery First mode |
| 1103 | Slot 2 Start Time | High byte=hour, low byte=min |
| 1104 | Slot 2 Stop Time | High byte=hour, low byte=min |
| 1105 | Slot 2 Enable | 1=enabled, 0=disabled |
| 1106 | Slot 3 Start Time | High byte=hour, low byte=min |
| 1107 | Slot 3 Stop Time | High byte=hour, low byte=min |
| 1108 | Slot 3 Enable | 1=enabled, 0=disabled |

## Input Registers (Function 04, read-only)

### Main Inverter (0-108)

| Address | Name | Scale | Notes |
|---------|------|-------|-------|
| 0 | Inverter Status | — | 0=Waiting, 1=Normal, 3=Fault, 5=PV Charging, 6=AC Charging, 10=Standby |
| 1+2 | PV Total Power | ×0.1 W | 32-bit ✅ |
| 3 | PV1 Voltage | ×0.1 V | ✅ |
| 4 | PV1 Current | ×0.1 A | ✅ |
| 5+6 | PV1 Power | ×0.1 W | 32-bit ✅ |
| 7 | PV2 Voltage | ×0.1 V | ✅ |
| 8 | PV2 Current | ×0.1 A | ✅ |
| 9+10 | PV2 Power | ×0.1 W | 32-bit ✅ |
| 35+36 | AC Output Power | ×0.1 W | 32-bit ✅ |
| 37 | Grid Frequency | ×0.01 Hz | ✅ |
| 38 | Grid Voltage (L1) | ×0.1 V | ✅ |
| 39 | Grid Current (L1) | ×0.1 A | |
| 53+54 | PV Energy Today | ×0.1 kWh | 32-bit ✅ |
| 55+56 | Total Generate Energy | ×0.1 kWh | 32-bit lifetime total ✅ |
| 59+60 | PV1 Energy Today | ×0.1 kWh | 32-bit ✅ |
| 61+62 | PV1 Energy Total | ×0.1 kWh | 32-bit ✅ |
| 63+64 | PV2 Energy Today | ×0.1 kWh | 32-bit ✅ |
| 65+66 | PV2 Energy Total | ×0.1 kWh | 32-bit ✅ |
| 91+92 | PV Energy Total | ×0.1 kWh | 32-bit ✅ |
| 93 | Inverter Temperature | ×0.1 °C | ✅ |
| 94 | IPM Temperature | ×0.1 °C | ✅ |
| 95 | Boost Temperature | ×0.1 °C | ✅ |
| 105+106 | Fault Code | — | 32-bit, 0=no fault ✅ |
| 107+108 | Warning Code | — | 32-bit, 0=no warning ✅ |

### Battery & Grid (1009-1127)

| Address | Name | Scale | Notes |
|---------|------|-------|-------|
| 1009+1010 | Battery Discharge Power | ×0.1 W | 32-bit ✅ |
| 1011+1012 | Battery Charge Power | ×0.1 W | 32-bit ✅ |
| 1013 | Battery Voltage | ×0.1 V | ✅ |
| 1014 | Battery SOC | % | No scaling ✅ |
| 1015+1016 | Grid Import Power (AC to User) | ×0.1 W | 32-bit ✅ confirmed via live test |
| 1023+1024 | Grid Export Power (AC to Grid) | ×0.1 W | 32-bit ✅ confirmed via live test |
| 1031+1032 | Load Power (INV to Local Load) | ×0.1 W | 32-bit ✅ confirmed via live test |
| 1040 | Battery Temperature | ×1.0 °C | ⚠️ SPH uses ×1.0 not ×0.1 |
| 1041 | Battery State | — | Mirrors inverter status codes |
| 1042 | AC Charge Power to Battery | ×0.1 W | Power from grid to battery specifically ✅ |
| 1044+1045 | Energy to User Today | ×0.1 kWh | Grid import today ✅ |
| 1046+1047 | Energy to User Total | ×0.1 kWh | Lifetime grid import ✅ |
| 1048+1049 | Energy to Grid Today | ×0.1 kWh | Export today ✅ |
| 1050+1051 | Energy to Grid Total | ×0.1 kWh | Lifetime export ✅ |
| 1052+1053 | Discharge Energy Today | ×0.1 kWh | ✅ |
| 1054+1055 | Discharge Energy Total | ×0.1 kWh | ✅ |
| 1056+1057 | Charge Energy Today | ×0.1 kWh | ✅ |
| 1058+1059 | Charge Energy Total | ×0.1 kWh | ✅ |
| 1060+1061 | Local Load Energy Today | ×0.1 kWh | ✅ |
| 1062+1063 | Local Load Energy Total | ×0.1 kWh | ✅ |
| 1124+1125 | AC Charge Energy Today | ×0.1 kWh | ✅ |
| 1126+1127 | AC Charge Energy Total | ×0.1 kWh | ✅ |
| 3144 | Work Mode / Priority | — | 0=Load First, 1=Battery First, 2=Grid First — **read only** |

## Time Encoding

Time values are encoded as a single 16-bit register:
- High byte = hours (0-23)
- Low byte = minutes (0-59)

Common values:
| Time | Hex | Decimal |
|------|-----|---------|
| 00:00 | 0x0000 | 0 |
| 05:30 | 0x051E | 1310 |
| 23:30 | 0x171E | 5918 |
| 23:59 | 0x173B | 5947 |

## Work Mode Notes

Work mode is **not** set by a single register. It is controlled entirely by time slot enables:

- **Load First**: all 6 slot enable registers (1082, 1085, 1088, 1102, 1105, 1108) = 0
- **Battery First**: one or more Battery First slot enables (1102/1105/1108) = 1
- **Grid First**: one or more Grid First slot enables (1082/1085/1088) = 1

Register 3144 is read-only and reflects the currently active mode.

## Time Slot Write Sequence

⚠️ Writing times to an enabled slot may be rejected or corrupt values.

Always follow this sequence:
1. Write enable register = 0 (disable slot)
2. Write start time register
3. Write stop time register
4. Write enable register = 1 (re-enable)
