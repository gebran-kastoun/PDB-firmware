# DroneCAN

Sends power data to the Pixhawk, which can forward it to the ground station.

| Setting | Value |
|---|---|
| Connector | J903: 1 = CANH, 2 = CANL, 3 = GND |
| Speed | 1 Mbit/s, classic CAN |
| Node ID | 42, fixed (`kDefaultNodeId`). Must be unique on the bus |
| Messages | NodeStatus at 1 Hz, one BatteryInfo per monitor at 1 Hz, GetNodeInfo replies |

**Termination:** the board's 120 ohm resistor R921 is not fitted. If the PDB is at the end of the
CAN cable, fit R921 or add a terminator there. The bus needs one at each end.

## Battery IDs

| battery_id | Monitor | battery_id | Monitor |
|---|---|---|---|
| 0 | VIN_24V | 5 | CH5_TILT |
| 1 | CH1_PIX1 | 6 | CH5_TILT_R |
| 2 | CH2_PIX2 | 7 | CH6_AIRDROP |
| 3 | CH3_AUX | 8 | CH7_POE |
| 4 | CH4_SERVO | 9 | LOGIC_3V3 |

The OVERLOAD flag is set while a monitor has an overcurrent warning. A monitor that can't be read
stops being published.

## Pixhawk setup (check against your firmware version; not tested yet)

For ArduPilot: `CAN_P1_DRIVER=1`, `CAN_D1_PROTOCOL=1`, `CAN_P1_BITRATE=1000000`. Then for each rail
you want, `BATTn_MONITOR=8` (DroneCAN-BatteryInfo) and `BATTn_SERIAL_NUM=<battery_id>`.
Don't use a rail as the battery that triggers failsafes: this board doesn't know the charge level.
