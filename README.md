# PDB-firmware

Firmware for the CUAir power distribution board PDB_2P1_PEKKA (PCB-00055, STM32G474CEU6).
It monitors and controls the board, talks to the testing UI over UART, and sends power
data to the Pixhawk over DroneCAN.

> **Not yet run on a real board.** Everything so far is compiled and unit tested on a PC only.

## Documentation

| Read this | For |
|---|---|
| [docs/hardware.md](docs/hardware.md) | The board: every pin, connector, channel, sensor and test point. No Altium needed |
| [docs/firmware.md](docs/firmware.md) | How the firmware works, why, and how to change it |
| [docs/bring-up.md](docs/bring-up.md) | Testing a new board step by step |

## Get started

```powershell
git clone --recursive https://github.com/gebran-kastoun/PDB-firmware
cd PDB-firmware
.\build.ps1 test       # unit tests on your PC, no hardware needed
.\build.ps1 firmware   # STM32 build: build\firmware\apps\<name>\<name>.elf / .hex / .bin
```

If you cloned without `--recursive`, run `git submodule update --init`.
If PowerShell blocks the script, use `powershell -ExecutionPolicy Bypass -File .\build.ps1 test`.

You need:
- **Visual Studio 2022** with "Desktop development with C++" (includes CMake and Ninja)
- **Arm GNU Toolchain** (`arm-none-eabi`), for STM32 builds only. `winget install Arm.GnuArmEmbeddedToolchain`
  fails on Windows 10 because Arm's server needs TLS 1.3. Download the .msi in a browser instead.
  To install without admin rights: `msiexec /a <file>.msi /qn TARGETDIR=%USERPROFILE%\tools\arm-gnu-toolchain`

## Layout

| Folder | What's in it |
|---|---|
| `core/` | Board map (pins, addresses, shunts), warning limits, interfaces, safe boot. No STM32 code. |
| `modules/<name>/` | One feature each, with its own tests |
| `apps/<name>/` | One flashable program each |
| `target/` | STM32 startup, clocks, GPIO, linker script |
| `tests/` | Test framework and fake hardware |
| `third_party/` | ST drivers (submodules, don't edit) |

A new folder in `modules/` or `apps/` with a `CMakeLists.txt` is picked up automatically.

## Branches

- `main`: the shared base. Every branch starts here.
- `mod/*`: one module each. **Fix a module's bugs here**, then merge into the `test/*` branches again.
- `test/*`: modules combined, with integration tests and a flashable app.

After switching branches, run `git submodule update --init`.

### Bench order for a new board

Each app's `main.cpp` starts with what to connect and what you should see.

| Step | Branch | App | Needs |
|---|---|---|---|
| 1 | `main` | `base` | Power and an SWD programmer |
| 2 | `mod/leds` | `leds_demo` | - |
| 3 | `mod/uart` | `uart_demo` | 3.3 V USB-TTL adapter on J1003 |
| 4 | `mod/i2c` | `i2c_scan_demo` | - |
| 5 | `mod/status` | `status_demo` | - |
| 6 | `mod/channels` | `channels_demo` | **All loads unplugged** |
| 7 | `test/monitoring` | `monitoring` | USB-TTL, multimeter |
| 8 | `test/power-control` | `power_control` | USB-TTL |
| 9 | `test/protection` | `protection` | USB-TTL, test load |
| 10 | `mod/can` | `can_demo` | Pixhawk or USB-CAN adapter |
| 11 | `test/pixhawk` | `pixhawk` | Pixhawk |
| 12 | `mod/sd` | `sd_demo`, then `sd_log_demo` | FAT32 SD card, 32 GB or less (`sd_log_demo` adds a file) |
| 13 | `test/full-system` | `pdb_main` | Everything |

`mod/ina226`, `mod/alerts` and `mod/protocol` have unit tests but no app of their own: they need
other modules to run, so the `test/*` apps cover them.

## Safety rules

- The first thing any app does is `startBoard()`, which holds every channel **on**. An MCU reset
  must never cut power to the Pixhawk.
- Overcurrent only **warns**. Limits in `core/include/pdb/limits.hpp` are placeholders.
- Never configure PB8 (BOOT0) or the debug pins.
