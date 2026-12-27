# SD card logging

`SdLogger` saves all readings 10 times a second to `LOG00001.CSV`, `LOG00002.CSV` and so on, which
open in Excel. Each start (or reinserted card) makes a new file. Old files are never changed, and
the firmware can't format a card.

**Use a FAT32 card, 32 GB or smaller.** Bigger cards usually come as exFAT, which isn't supported:
reformat them as FAT32 on a PC first.

- It doesn't hold up the rest of the firmware. Rows wait in a 12.8 s RAM buffer, and while the card
  is busy the driver runs everything else (`IWhileWaiting`).
- Data is saved once a second, so cutting the power loses about the last second.
- There is no clock on the board: `uptime_ms` counts from power-on, and file dates are not real.
- No card, or an unreadable one: retries every 5 s. Full card: stops until restart.
- The filesystem is FatFs R0.16 (`third_party/stm32-mw-fatfs`), configured in `fatfs/ffconf.h`.

Apps: `sd_demo` only reads the card. `sd_log_demo` writes a log file.
