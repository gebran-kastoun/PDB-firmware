# SD card

Works: starting the card, reading and writing blocks with checksums, and formatting CSV rows.

**Not done: saving files.** That needs a filesystem library such as FatFs so a PC can read the card.
Until then nothing in this repo writes to a card, because raw writes would wipe what's on it.
