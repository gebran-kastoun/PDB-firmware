# PDB-firmware

Firmware for the CUAir power distribution board PDB_2P1_PEKKA (PCB-00055, STM32G474CEU6).
It monitors and controls the board, talks to the testing UI over UART, and sends power
data to the Pixhawk over DroneCAN.

> **Not yet run on a real board.** Everything so far is compiled and unit tested on a PC only.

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

## Safety rules

- The first thing any app does is `startBoard()`, which holds every channel **on**. An MCU reset
  must never cut power to the Pixhawk.
- Overcurrent only **warns**. Limits in `core/include/pdb/limits.hpp` are placeholders.
- Never configure PB8 (BOOT0) or the debug pins.
