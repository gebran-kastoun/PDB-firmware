# Host protocol, version 1

UART on J1003, 115200 baud, 8N1, 3.3 V. Plain text, one message per line.

## Commands (UI to board)

End each with a newline. Upper or lower case both work. Max 48 characters.

| Command | Does |
|---|---|
| `id` | Identifies the board and protocol version |
| `names` | Lists the monitor names, in telemetry order |
| `status` | Sends one telemetry line now |
| `stream 200` | Sends telemetry every 200 ms (50 to 60000). `stream 0` stops. |
| `ch 3 off` / `ch 3 on` | Switches a channel, 1 to 7 |
| `ch 1 off force` | CH1 and CH2 power the Pixhawk, so turning them off needs `force` |
| `clear` | Clears overcurrent warnings |

## Messages (board to UI)

Every line is `$...*XX`. XX is the XOR of all characters between `$` and `*`, as two hex digits
(same as GPS NMEA). Ignore lines where it doesn't match.

| Message | Meaning |
|---|---|
| `$OK*XX` | Command accepted |
| `$ERR,code*XX` | `bad-command`, `bad-channel`, `bad-interval`, `needs-force`, `too-long`, `unavailable` |
| `$ID,PDB_2P1_PEKKA,proto=1*XX` | Reply to `id` |
| `$NAMES,CH1_PIX1,...*XX` | Reply to `names` |
| `$T,...*XX` | Telemetry |

`$OK` only means the command was accepted. Check telemetry to see that the output really changed.

### Telemetry fields

`$T,uptime_ms,on,good,logic,warn,mV0,mA0,mV1,mA1,...,mV9,mA9*XX`

| Field | Meaning |
|---|---|
| `on` | 2 hex digits, bit 0 = CH1. Channels commanded on |
| `good` | 2 hex digits, bit 0 = CH1. Power good. For CH7 it only means "no eFuse fault" |
| `logic` | 1 if the 3V3 rail reports power good |
| `warn` | 4 hex digits, bit n = monitor n went over its warning limit. Stays set until `clear` |
| `mVn`, `mAn` | Millivolts and milliamps of monitor n. **Both empty if that monitor could not be read** |

Monitor order: CH1_PIX1, CH2_PIX2, CH3_AUX, CH4_SERVO, CH5_TILT, CH5_TILT_R, CH6_AIRDROP,
CH7_POE, LOGIC_3V3, VIN_24V. Use `names` instead of hard-coding it.
