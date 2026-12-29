# Bringing up a board

How to test a new board step by step, one piece of firmware at a time. If a step fails, fix it
before moving on: later steps rely on it.

> No firmware here has run on a real board yet, so expect to find problems. Pin and connector
> details are in [hardware.md](hardware.md).

## Before power

1. Unplug every load, including the Pixhawk and servos.
2. With a meter, check that 24 V in (TP1001) isn't shorted to GND (TP1018). Do the same for 3.3 V
   (TP1003) and each output.
3. Check input polarity twice. **The board has no reverse-polarity protection.**
4. Use a bench supply at 24 V with a low current limit, about 0.5 A, on the J1002 pads. Raise it
   only when you add loads.

## First power

Every channel turns on by itself, even with a blank MCU. Check each rail with a meter:

| Rail | Test point | Expect about |
|---|---|---|
| 3.3 V | TP1003 | 3.3 V |
| CH1, CH2, CH3 | TP1004, TP1005, TP1006 | 5.2 V |
| CH4 | TP1007 | 7.3 V |
| CH5, both outputs | TP1008, TP1009 | 7.9 V, not 8.3 |
| CH6 | TP1010 | 12.0 V |
| CH7 | TP1011 | Same as the input |

LEDs D1010 to D1018 should all be lit. If a rail is wrong, stop: that is a board problem, not firmware.

## Flashing

Connect an ST-Link to J901 with a 10-pin 1.27 mm SWD cable. Build, then flash with
[STM32CubeProgrammer](https://www.st.com/en/development-tools/stm32cubeprog.html):

```powershell
.\build.ps1 firmware
```
```powershell
STM32_Programmer_CLI -c port=SWD -w build\firmware\apps\base\base.elf -v -rst
```

Swap `base` for the app you want. If `STM32_Programmer_CLI` isn't found, use its full path, usually
`C:\Program Files\STMicroelectronics\STM32Cube\STM32CubeProgrammer\bin`.

## Steps

Switch branch, update submodules, build, flash:

```powershell
git switch mod/leds; git submodule update --init; .\build.ps1 firmware
```

| Step | Branch | App | Pass if |
|---|---|---|---|
| 1 | `main` | `base` | D1019 is solid on. Off means the crystal didn't start |
| 2 | `mod/leds` | `leds_demo` | D1019 changes pattern every 5 s. Wrong blink speed means a clock problem |
| 3 | `mod/uart` | `uart_demo` | "alive" once a second on J1003, and what you type comes back |
| 4 | `mod/i2c` | `i2c_scan_demo` | D1019 blinks. Solid = some monitors missing. Off = bus stuck |
| 5 | `mod/status` | `status_demo` | D1019 is solid. Otherwise it flashes the number of the first bad channel (8 = 3V3) |
| 6 | `mod/channels` | `channels_demo` | CH1 to CH7 switch off for 2 s in turn. **All loads unplugged** |
| 7 | `test/monitoring` | `monitoring` | Send `stream 200`. Voltages match a meter, and current matches a known load |
| 8 | `test/power-control` | `power_control` | `ch 4 off` turns CH4 off, `ch 1 off` is refused without `force` |
| 9 | `test/protection` | `protection` | Lower a limit below your test load: a warning appears and nothing switches off |
| 10 | `mod/can` | `can_demo` | Node 42 `org.cuair.pdb` appears. **Never fly with this: the numbers are made up** |
| 11 | `test/pixhawk` | `pixhawk` | Real readings on the Pixhawk |
| 12 | `mod/sd` | `sd_demo`, then `sd_log_demo` | D1019 solid. Then a `LOGxxxxx.CSV` that opens on a PC |
| 13 | `test/full-system` | `pdb_main` | Everything at once |

UART settings: 115200 baud, 8N1, **3.3 V** adapter. Adapter RX goes to J1003 pin 2, TX to pin 3,
GND to pin 1.

## Things worth measuring

These were designed from datasheets and need a real check:

- [ ] Reset the MCU with a scope on CH1. The output must not dip.
- [ ] I2C rise time on TP1012 and TP1013, with the J904 cable connected if you use one.
- [ ] Current accuracy on every channel at two loads.
- [ ] Hold the I2C lines low for a moment. Readings go blank, then recover by themselves.
- [ ] Pull out the SD card, and unplug CAN, while running. Everything else keeps working.
- [ ] CH4 and CH5 while the servos move hard: how low the voltage dips, how high the current goes.
- [ ] Real current draw of every load, to replace the placeholder warning limits.

## If something goes wrong

| Symptom | Look at |
|---|---|
| Programmer can't connect | 3.3 V on TP1003, cable direction, then hold SW902 (reset) while connecting |
| No text on J1003 | TX and RX swapped, 5 V adapter, wrong connector (J903 looks the same) |
| UART garbage | Baud rate, or the clock: does `leds_demo` blink at the right speed? |
| One monitor blank | That INA226's soldering |
| All monitors blank | SDA or SCL shorted or stuck low |
| Current reads negative or zero | Sense traces or solder on that shunt |
| Pixhawk sees nothing | Termination (R921 isn't fitted), 1 Mbit/s, crystal running |
| D1019 double-flashes on `pdb_main` | `status` shows which: a blank monitor, or a channel that's on but not good |
