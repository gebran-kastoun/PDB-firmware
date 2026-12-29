# Hardware reference

Everything the firmware and a bench tester need to know about PDB_2P1_PEKKA (PCB-00055), so you
don't need Altium open. Read from the compiled Altium netlist, variant `PDB_Default_On`, on
2026-12-29. **If the board changes, Altium is right and this page is out of date.**

[Power](#power) · [Channels](#channels) · [Monitors](#current-monitors) · [Connectors](#connectors) ·
[MCU pins](#mcu-pins) · [LEDs, buttons, test points](#leds-buttons-and-test-points) · [Interfaces](#interface-circuits)

## Power

```
24 V in (J1002 pads) --> R813 shunt --> +24V_BUS --+--> 7 buck regulators --> shunt --> CH1-CH6, 3V3
                                                   +--> CH7 eFuse ----------> shunt --> CH7 (24 V)
```

- **Use the J1002 pads for 24 V input.** The XT30 (J1001) stays empty on this build.
- **There is no reverse-polarity protection.** Check polarity with a meter before connecting.
- Intended input is 18 to 26 V. The input clamp D801 (TVS2700) is for short spikes, not a steady
  overvoltage.
- The regulators start once the input reaches roughly 13 to 15 V (calculated from the EN dividers).

## Channels

| Channel | Regulator | Set voltage | Rated | OFF pin | Status pin | Output connector |
|---|---|---|---|---|---|---|
| CH1_PIX1 | U101 LM61480 | 5.17 V | 8 A | PB9 | PC13 | J101 |
| CH2_PIX2 | U201 LM61480 | 5.17 V | 8 A | PA4 | PC15 | J201 |
| CH3_AUX | U301 LM61480 | 5.17 V | 8 A | PA0 | PB7 | J301, J302, J303 |
| CH4_SERVO | U401 LM61495 | 7.27 V | 10 A | PB5 | PC11 | J401, J405 |
| CH5_TILT | U501 LM61495 | **7.86 V** | 10 A | PB6 | PB4 | J501 (two separately measured outputs) |
| CH6_AIRDROP | U601 LM61480 | 11.98 V | 8 A | PC4 | PA1 | J601 |
| CH7_POE | U701 TPS26600 eFuse | input voltage | about 0.8 A trip | PA10 | PB11 | J701 |
| LOGIC_3V3 | U801 LM61480 | 3.32 V | 8 A | none, always on | PA6 | J801 |

"Set voltage" is calculated from the feedback resistors: 1.00 V x (1 + top / bottom). Allow about
3% either way. "Rated" is the regulator chip's rating, not a tested limit for the board or connector.

> **CH5 is named 8V3 but its resistors set 7.86 V** (24k over 3.3k + 200). Expect about 7.9 V on a
> meter. The firmware's `nominalMilliVolt` still says 8300, but only the tests and the demo apps
> with made-up readings use it.

| Rail | Top | Bottom |
|---|---|---|
| CH1, CH2, CH3 | 100k | 24k |
| CH4 | 47k | 7.5k |
| CH5 | 24k | 3.3k + 200 |
| CH6 | 56k | 5.1k |
| 3V3 | 51k | 22k |

### How switching works

**High on an OFF pin turns the channel off.** The pin drives a BSS138 transistor that pulls the
regulator's enable low. A 10k pull-down on every OFF line keeps the transistor off, so:

| Situation | CH1 to CH6 | CH7 |
|---|---|---|
| MCU in reset, blank or crashed at boot | On | On |
| 3.3 V rail dead | On | **Off** (its enable is pulled up to 3.3 V) |
| Firmware running | On until commanded off | On until commanded off |

### Status pins

- **CH1 to CH6 and 3V3:** the regulator's power-good output, high when good, 100k pull-up. It goes
  low when the channel is off or its voltage is out of range.
- **CH7:** the eFuse fault output, low on a fault, 10k pull-up. It stays high when CH7 is simply
  off, so "good" doesn't mean there is 24 V.
- The CH7 eFuse trips at about 0.8 A, retries by itself, and also cuts off above about 27 V in.

## Current monitors

Ten INA226 chips on one I2C bus. Voltage is measured on the load side of each shunt.

| # | Monitor | Chip | Address | A1 / A0 | Shunt | Largest readable | Alert pin |
|---|---|---|---|---|---|---|---|
| 0 | CH1_PIX1 | U102 | 0x40 | GND / GND | R112, 10 mOhm | 8.19 A | PB0 |
| 1 | CH2_PIX2 | U202 | 0x41 | GND / VS | R212, 10 mOhm | 8.19 A | PB1 |
| 2 | CH3_AUX | U302 | 0x42 | GND / SDA | R312, 2 mOhm | 40.96 A | PB0 |
| 3 | CH4_SERVO | U402 | 0x43 | GND / SCL | R412, 2 mOhm | 40.96 A | PB1 |
| 4 | CH5_TILT | U502 | 0x44 | VS / GND | R512, 2 mOhm | 40.96 A | PA5 |
| 5 | CH5_TILT_R | U503 | 0x49 | SDA / VS | R513, 2 mOhm | 40.96 A | PA5 |
| 6 | CH6_AIRDROP | U602 | 0x45 | VS / VS | R612, 10 mOhm | 8.19 A | PA7 |
| 7 | CH7_POE | U702 | 0x46 | VS / SDA | R712, 20 mOhm | 4.10 A | PB10 |
| 8 | LOGIC_3V3 | U802 | 0x47 | VS / SCL | R812, 20 mOhm | 4.10 A | PB2 |
| 9 | VIN_24V | U803 | 0x48 | SDA / GND | R813, 2 mOhm | 40.96 A | PC14 |

`#` is the monitor's index everywhere: `kMonitors`, telemetry, warning bits and the SD log.

**Shared alert lines:** CH3 joins CH1 through R914, CH4 joins CH2 through R915, and both CH5
monitors share one line. When a shared line goes low, the firmware asks each monitor on it.
Alerts are active low with 10k pull-ups.

## Connectors

Check pin 1 on the board before making a cable.

| Connector | Part | Pins |
|---|---|---|
| J1002 | Solder pads | 1 = +24 V in, 2 = GND |
| J1001 | XT30PW-M, **leave empty** | 1 = +24 V in, 2 = GND |
| J101, J201 | Molex 43650-0600 | 1, 2 = 5.2 V; 3, 4 = not connected; 5, 6 = GND |
| J301, J302, J303 | Molex 43650-0200 | 1 = CH3, 2 = GND |
| J401 | Molex 43045-0600 | 1, 2, 3 = CH4; 4, 5, 6 = GND |
| J405 | Molex 43650-0200 | 1 = CH4, 2 = GND |
| J501 | Molex 43045-0400 | 1, 2 = GND; 3 = CH5_TILT_R; 4 = CH5_TILT |
| J601 | Molex 43650-0200 | 1 = CH6, 2 = GND |
| J701 | Molex 43650-0200 | 1 = CH7, 2 = GND |
| J801 | Molex 43650-0200 | 1 = 3.3 V, 2 = GND |
| J901 (SWD) | Samtec FTSH-105, 10-pin 1.27 mm | 1 = 3.3 V, 2 = SWDIO, 4 = SWCLK, 6 = SWO, 8 = PA15, 10 = NRST; 3, 5, 9 = GND |
| J902 (SD) | Molex 503398-1892 microSD | see below |
| J903 (CAN) | Molex 43650-0300 | 1 = CANH, 2 = CANL, 3 = GND |
| J904 (I2C) | Molex 43650-0400 | 1 = 3.3 V, 2 = SDA, 3 = SCL, 4 = GND |
| J1003 (UART) | Molex 43650-0300 | 1 = GND, 2 = board TX, 3 = board RX |

> **J903 (CAN) and J1003 (UART) are the same connector.** Label both cables: plugged into the wrong
> one, nothing works, and GND lands on the wrong pin.

All the Molex connectors, and J1001, are fitted by hand. JLCPCB doesn't place them.

## MCU pins

U901, STM32G474CEU6, 48-pin QFN. Every pin, in package order. In code these live in
[`board.hpp`](../core/include/pdb/board.hpp), the only place pin numbers are written.

| Pin | Name | Net | Use |
|---|---|---|---|
| 1 | VBAT | +3V3 | Power |
| 2 | PC13 | CH1_PG | Input, high = power good |
| 3 | PC14-OSC32 IN | VIN_ALERT | Input, low = overcurrent alert |
| 4 | PC15-OSC32 OUT | CH2_PG | Input, high = power good |
| 5 | PF0-OSC IN | OSC_IN | 20 MHz crystal X902 |
| 6 | PF1-OSC OUT | OSC_OUT | 20 MHz crystal X902 |
| 7 | PG10-NRST | Reset | Reset, SW902 and J901 |
| 8 | PA0 | CH3_OFF | Output, high = channel off |
| 9 | PA1 | CH6_PG | Input, high = power good |
| 10 | PA2 | DBG_TX | USART2 TX, AF7, through R1001 (1k) to J1003 |
| 11 | PA3 | DBG_RX | USART2 RX, AF7, through R1002 (1k) from J1003 |
| 12 | PA4 | CH2_OFF | Output, high = channel off |
| 13 | PA5 | CH5_ALERT | Input, low = overcurrent alert |
| 14 | PA6 | 3V3_PG | Input, high = power good |
| 15 | PA7 | CH6_ALERT | Input, low = overcurrent alert |
| 16 | PC4 | CH6_OFF | Output, high = channel off |
| 17 | PB0 | CH1_ALERT | Input, low = overcurrent alert |
| 18 | PB1 | CH2_ALERT | Input, low = overcurrent alert |
| 19 | PB2 | 3V3_ALERT | Input, low = overcurrent alert |
| 20 | VREF+ | +3.3A | Power |
| 21 | VDDA | +3.3A | Power |
| 22 | PB10 | CH7_ALERT | Input, low = overcurrent alert |
| 23 | VDD | +3V3 | Power |
| 24 | PB11 | CH7_FLT_N | Input, low = eFuse fault |
| 25 | PB12 | SD_CS | Output, active low |
| 26 | PB13 | SD_SCK | SPI2, AF5 |
| 27 | PB14 | SD_MISO | SPI2, AF5 |
| 28 | PB15 | SD_MOSI | SPI2, AF5 |
| 29 | PC6 | SD_CD | Card detect switch, 10k pull-up. Not used by the firmware |
| 30 | PA8 | I2C_SDA | I2C2, AF4 |
| 31 | PA9 | I2C_SCL | I2C2, AF4 |
| 32 | PA10 | CH7_OFF | Output, high = channel off |
| 33 | PA11 | CAN_R | FDCAN1 RX, AF9 |
| 34 | PA12 | CAN_D | FDCAN1 TX, AF9 |
| 35 | VDD | +3V3 | Power |
| 36 | PA13 | SWDIO | Debug, never configure |
| 37 | PA14 | SWDCLK | Debug, never configure |
| 38 | PA15 | SWDEXTB | Debug, never configure |
| 39 | PC10 | HEART_N | Output, LED D1019, low = lit |
| 40 | PC11 | CH4_PG | Input, high = power good |
| 41 | PB3 | SWO | Debug, never configure |
| 42 | PB4 | CH5_PG | Input, high = power good |
| 43 | PB5 | CH4_OFF | Output, high = channel off |
| 44 | PB6 | CH5_OFF | Output, high = channel off |
| 45 | PB7 | CH3_PG | Input, high = power good |
| 46 | PB8-BOOT0 | BOOT | BOOT0 and SW901, never configure |
| 47 | PB9 | CH1_OFF | Output, high = channel off |
| 48 | VDD | +3V3 | Power |
| 49 | VSS | GND | Power |

Every GPIO is in use, so there are no spare pins. PB4 and PB6 are also the chip's USB-C pins:
startup turns off the pull-downs they have after reset.

## LEDs, buttons and test points

| LED | Shows | Driven by |
|---|---|---|
| D1010 to D1015 | CH1 to CH6 power good | Hardware |
| D1016 | 3V3 power good | Hardware |
| D1017 | 24 V present on the CH7 output | Hardware |
| D1018 | 3.3 V present | Hardware |
| D1019 | Heartbeat | **Firmware**, PC10 |

SW902 resets the MCU. Holding SW901 during reset starts ST's built-in bootloader instead of the firmware.

| Test point | Net | Test point | Net |
|---|---|---|---|
| TP1001 | 24 V in, before the shunt | TP1010 | CH6 |
| TP1002 | 24 V bus, after the shunt | TP1011 | CH7 |
| TP1003 | 3.3 V | TP1012 | I2C SDA |
| TP1004 | CH1 | TP1013 | I2C SCL |
| TP1005 | CH2 | TP1014 | CANH |
| TP1006 | CH3 | TP1015 | CANL |
| TP1007 | CH4 | TP1016 | Reset |
| TP1008 | CH5_TILT | TP1017 | BOOT0 |
| TP1009 | CH5_TILT_R | TP1018 to TP1021 | GND |

## Interface circuits

| Interface | Circuit |
|---|---|
| I2C | 4.7k pull-ups (R904, R905) to 3.3 V. One bus for all ten monitors and J904, so one stuck device stops all readings |
| UART | 3.3 V levels, 1k in series each way. Not 5 V, not RS-232 |
| CAN | SN65HVD230 transceiver (U902) with NUP2105 surge protection. **The 120 ohm terminator R921 is not fitted** |
| SD card | SPI2. CS, MOSI, MISO, DAT1, DAT2 and card detect each have a 10k pull-up |
| Clock | 20 MHz crystal X902, 27 pF load capacitors, 390 ohm in series on the output |
| USB | None. PA11 and PA12 are used for CAN |

Not fitted in `PDB_Default_On`: C116, C216, C608, C615, C616, D301, R105, R205, R304, R404, R504,
R605, R805, R921.

## Datasheets

[STM32G474](https://www.st.com/resource/en/datasheet/stm32g474ce.pdf) ·
[INA226](https://www.ti.com/lit/ds/symlink/ina226.pdf) ·
[LM61480 / LM61495](https://www.ti.com/lit/ds/symlink/lm61480.pdf) ·
[TPS26600](https://www.ti.com/lit/ds/symlink/tps2660.pdf) ·
[SN65HVD230](https://www.ti.com/lit/ds/symlink/sn65hvd230.pdf) ·
[TVS2700](https://www.ti.com/lit/ds/symlink/tvs2700.pdf)
