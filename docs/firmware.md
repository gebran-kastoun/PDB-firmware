# Firmware guide

How the whole firmware works, what each part does, and how to change it. It describes the complete
firmware on the [`test/full-system`](https://github.com/gebran-kastoun/PDB-firmware/tree/test/full-system)
branch. `main` only has the shared base, so most modules below aren't on it.

[Where things stand](#where-things-stand) · [Big picture](#big-picture) · [Modules](#modules) ·
[Startup](#startup) · [Main loop](#main-loop) · [Overcurrent](#overcurrent-warnings) ·
[Testing UI](#testing-ui-uart) · [Pixhawk](#pixhawk-dronecan) · [SD card](#sd-card-logging) ·
[Failures](#what-happens-when-something-fails) · [Decisions](#why-its-built-this-way) ·
[How to change things](#how-to-change-things) · [Known limits](#known-limits)

## Where things stand

| | |
|---|---|
| Written | Everything below: 10 modules, 5 combined programs |
| Checked | 84 unit tests pass on a PC: 74 on `test/full-system`, 10 only on the other `test/` branches. Every app compiles for the STM32 |
| **Not done** | **Nothing has run on a real board.** See [bring-up.md](bring-up.md) |
| Needs real numbers | The overcurrent limits in `core/include/pdb/limits.hpp` are placeholders |
| Not started | The testing UI |

## Big picture

```
10 current monitors --I2C--+                 +--UART--> testing UI
7 alert lines -------------+--> Snapshot ----+--CAN---> Pixhawk --> ground station
8 power-good inputs -------+                 +--SPI---> SD card
                                             +--------> heartbeat LED
testing UI ----commands----> 7 channel switches
```

- **`Snapshot`** (`core/include/pdb/telemetry.hpp`) holds the board's state right now. Everything
  that reports anything reads it, so the UI, Pixhawk and SD log can't disagree.
- **Only a typed command can switch a channel.** Overcurrent warns and never cuts power.
- It runs one loop, with no operating system and no dynamic memory in our code. The only
  interrupts are the 1 ms clock and the UART.
- Size, debug build: about 35 KB of 512 KB flash and 30 KB of 128 KB RAM. 17 KB of that RAM is the
  SD buffer.

### Layers

| Layer | Where | Knows about the STM32? |
|---|---|---|
| Apps | `apps/<name>/main.cpp`, `modules/app_*` | Only `main.cpp` |
| Modules: the logic | `modules/<name>/include`, `src` | No, it also runs on a PC |
| Interfaces | `IGpio`, `II2cBus`, `ISerial`, `ICanPort`, `ISpiCard` | No |
| Drivers | `target/`, `modules/<name>/target` | Yes, through ST's HAL |

Each interface has a real driver and a fake one for tests. That is how everything is tested without
a board.

## Modules

| Module | Branch | Main class | Does |
|---|---|---|---|
| core | `main` | `board.hpp`, `applySafeBootState` | Pin map, addresses, limits, interfaces, safe startup |
| leds | `mod/leds` | `Heartbeat` | Blink patterns on D1019 |
| uart | `mod/uart` | `Uart`, `RingBuffer` | Interrupt-driven serial port |
| i2c | `mod/i2c` | `HalI2cBus`, `recoverI2cBus` | I2C at 100 kHz, frees a stuck bus |
| ina226 | `mod/ina226` | `Ina226`, `MonitorBank` | Reads voltage and current, sets the warning limits |
| channels | `mod/channels` | `ChannelControl` | Switches CH1 to CH7 |
| status | `mod/status` | `StatusReader` | Debounced power-good and eFuse inputs |
| alerts | `mod/alerts` | `AlertWatcher` | Finds which monitor raised a shared alert line |
| protocol | `mod/protocol` | `HostProtocol` | Text commands and telemetry |
| can | `mod/can` | `DroneCanNode` | DroneCAN messages to the Pixhawk |
| sd | `mod/sd` | `SdCard`, `SdLogger` | CSV logging to a FAT32 card |

| Combined program | Branch | Modules |
|---|---|---|
| `monitoring` | `test/monitoring` | i2c, ina226, uart, protocol |
| `power_control` | `test/power-control` | channels, status, uart, protocol |
| `protection` | `test/protection` | i2c, ina226, alerts, channels, uart, protocol |
| `pixhawk` | `test/pixhawk` | i2c, ina226, can |
| `pdb_main` | `test/full-system` | Everything. **Flash this one for normal use** |

## Startup

Power comes first, so a later failure can't affect the outputs.

1. Drive every OFF pin low, which holds all channels on. Status and alert pins become inputs.
2. Start the clock: 170 MHz from the 20 MHz crystal. If the crystal fails, 170 MHz from the
   internal clock, without CAN.
3. Start UART and I2C (freeing the bus first), then CAN.
4. Set up the ten monitors: check the chip ID, average 16 samples, load the warning limit.
5. Enter the main loop. The SD card starts from there, so a missing card delays nothing.

## Main loop

`PdbApp::update()` in `modules/app_pdb_main`.

| How often | What |
|---|---|
| Every pass | UART commands, CAN messages, heartbeat LED, writing buffered rows to the SD card |
| 10 ms | Power-good inputs and alert lines. An input must agree 3 times in a row to count |
| 50 ms | Read all ten monitors, about 9.4 ms (calculated). A new sensor result is ready about every 35 ms |
| 100 ms | Put one row in the SD buffer |
| 1 s | Status and all ten battery messages to the Pixhawk, spread out. Save the SD file |
| 50 ms to 60 s | Telemetry to the UI, if `stream` is on |

If no monitor answers at all, reads slow to once a second so timeouts don't stall everything.

Heartbeat LED:

| Pattern | Meaning |
|---|---|
| Slow blink, once a second | Normal |
| Fast blink, five a second | Overcurrent warning |
| Two short flashes, then a pause | A monitor can't be read, or a rail is on but not good |

## Overcurrent warnings

1. Each INA226 compares its own readings with the limit from `limits.hpp`.
2. Over the limit, it pulls its alert line low and holds it there until it is read.
3. The firmware asks each monitor on that line, because three lines are shared.
4. The warning bit stays set until `clear`. If the current is still too high, it comes back.
5. It shows in telemetry, the SD log, the LED, and the Pixhawk's overload flag.

`AlertWatcher` only gets read access to the pins, so it can't switch a channel even by mistake. Tests
also check that no OFF pin ever goes high: with CH4 overloaded on the full firmware, and with all ten
monitors over their limits on `test/protection`.

Placeholder limits, **to be replaced with real ones**:

| Monitor | Limit | Monitor | Limit |
|---|---|---|---|
| CH1_PIX1 | 5 A | CH5_TILT_R | 10 A |
| CH2_PIX2 | 5 A | CH6_AIRDROP | 5 A |
| CH3_AUX | 10 A | CH7_POE | 0.7 A |
| CH4_SERVO | 15 A | LOGIC_3V3 | 1.5 A |
| CH5_TILT | 10 A | VIN_24V | 20 A |

CH4's 15 A is above its regulator's 10 A rating, so it can't give a useful warning yet.

## Testing UI (UART)

J1003, 115200 baud, 8N1, 3.3 V. Text lines, so any serial terminal works. Full reference:
[PROTOCOL.md](https://github.com/gebran-kastoun/PDB-firmware/blob/test/full-system/modules/protocol/PROTOCOL.md).

| Command | Does |
|---|---|
| `id`, `names`, `status` | Board ID, monitor names, one telemetry line |
| `stream 200` | Telemetry every 200 ms, `stream 0` stops |
| `ch 4 off`, `ch 4 on` | Switch a channel |
| `ch 1 off force` | CH1 and CH2 power the Pixhawk, so they need `force` |
| `clear` | Clear warnings |

Replies look like `$OK*04`, with a checksum. `$OK` means accepted, so check telemetry to see that
the output really changed. A monitor that can't be read is sent as blank, never zero.

## Pixhawk (DroneCAN)

J903, 1 Mbit/s classic CAN, node ID 42. Each monitor is sent once a second as its own "battery":
the 24 V input is battery 0, the others are their monitor index + 1. A status message carries
overall health. Setup:
[modules/can/README.md](https://github.com/gebran-kastoun/PDB-firmware/blob/test/full-system/modules/can/README.md).

- **Termination:** a CAN bus needs 120 ohm at each end, and this board's isn't fitted.
- **Don't use these as failsafe batteries.** The board doesn't know the charge level.
- If nothing can be sent for 500 ms, waiting messages are dropped, so old readings are never sent
  as new.

## SD card logging

Files `LOG00001.CSV`, `LOG00002.CSV` and so on, a new one each start. Ten rows a second.
Use a **FAT32 card, 32 GB or smaller**. Old files are never changed and the firmware can't format a
card.

Columns: `uptime_ms, on_mask, good_mask, logic_good, warn_mask`, then `_mV` and `_mA` for each
monitor. The masks are plain numbers in which bit 0 is CH1 (or monitor 0 for `warn_mask`). An
unreadable monitor leaves blank cells.

A slow card doesn't hold up the rest:

- Rows go into a RAM buffer of 128 rows, or 12.8 s.
- While the card is busy, the driver keeps calling `whileWaiting()`, which runs everything else.
- In simulation, a card busy for 400 ms after every write lost no rows in 60 s, and the longest
  pause was 5 ms.

Cutting the power loses about the last second.

## What happens when something fails

| Failure | Firmware | You see |
|---|---|---|
| MCU resets | Channels stay on. Any you had turned off come back on | Uptime restarts |
| One monitor stops answering | Blank reading, set up again on the next pass | Double flash, Pixhawk health error |
| Whole I2C bus dies | Frees the bus, retries once a second. Commands still work | All readings blank |
| Crystal fails | Runs from the internal clock | No CAN |
| CAN unplugged | Drops old messages, rejoins by itself | Pixhawk stops getting data |
| SD card missing or bad | Retries every 5 s | No log |
| SD card full | Stops logging until restart | Log ends |
| Channel on but not good | Reports it, changes nothing | Double flash |
| 3.3 V rail fails | MCU is off | No data. CH1 to CH6 stay on, CH7 goes off |
| Firmware freezes | Nothing: there is no watchdog yet | LED stops, channels keep their last state |

## Why it's built this way

| Decision | Reason |
|---|---|
| Overcurrent only warns | A false alarm in flight must never cut power |
| Channels are on by default | An MCU reset can't cut Pixhawk power |
| I2C at 100 kHz, not 400 | The 4.7k pull-ups are too weak for ten sensors and a cable at 400 |
| Current is worked out in firmware | The INA226's own calculation needs a setting it loses in a power dip |
| Polling, not pin interrupts | Several pins share an interrupt line, and alerts stay low until read anyway |
| No operating system | One loop is easier to test and reason about |
| Text protocol for the UI | Works in any serial terminal |
| One branch per module | Each can be flashed and tested alone |

## How to change things

**Fix a module.** Do it on its `mod/*` branch, then merge that into each `test/*` branch that uses it:

```powershell
git switch mod/leds
```
```powershell
.\build.ps1 test
```
Commit, then:
```powershell
git switch test/full-system; git merge mod/leds; git submodule update --init; .\build.ps1 all
```

Modules are never merged into `main`. Changes to `core/`, `target/` or these docs go on `main`, then
get merged into the other branches.

**Set real warning limits.** Edit `core/include/pdb/limits.hpp` on `main`. Order matches `kMonitors`.

**The board changed.** Edit `core/include/pdb/board.hpp` on `main`, the only place with pins,
addresses and shunts, and update [hardware.md](hardware.md). Some drivers have a `static_assert`
that stops the build if their pins no longer match.

**Add a module.** Create `modules/<name>/CMakeLists.txt`. CMake finds it by itself. `leds` is the
smallest example:

```cmake
add_library(pdb_leds INTERFACE)
target_include_directories(pdb_leds INTERFACE include)
target_link_libraries(pdb_leds INTERFACE pdb_core)
pdb_add_test(leds_tests SOURCES tests/test_heartbeat.cpp LIBS pdb_leds)
```

An app needs one line: `pdb_add_app(leds_demo SOURCES main.cpp LIBS pdb_leds)`.

**Write a test.** `TEST(name) { CHECK(x); CHECK_EQ(a, b); }`, with fake hardware from
`tests/fakes.hpp`. Warnings count as errors in both builds.

## Known limits

- Nothing is proven on hardware.
- Reading the monitors pauses the loop for about 9 ms every 50 ms. Fine for this job, and it could
  move to interrupts later.
- No watchdog. Worth adding before flight.
- The UI can't see whether SD logging is working, because it isn't in the telemetry.
- The board has no real-time clock, so logs count milliseconds since power-on and file dates aren't real.
- exFAT cards (most cards over 32 GB) don't work until reformatted as FAT32.
