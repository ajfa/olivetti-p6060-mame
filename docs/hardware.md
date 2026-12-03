# Olivetti P6060: what the driver emulates and how it was found

No controller or GOINO documentation is known to exist. Everything below was deduced from the boot ROM,
the firmware loaded from floppy, the Olivetti manuals (z80ne.com) and two patents, and checked by
running the real software in MAME. Firmware addresses are PUCE word addresses of firmware Release 2.0
(disk 122).

## Two levels of code

- The CPU, "PUCE", is TTL logic (two boards) running 16 bit microinstructions. The 4 KB boot ROM
  (`romca.bin`) tests the machine and loads the microcode ("firmware", datasets `P6FWR2.0` and the overlay
  `P6FWO`) from the system floppy into firmware RAM 8800-BFFF.
- The firmware interprets an instruction set very close to the IBM 360. The operating system and BASIC
  (`P6SW`) are written in it. `tools/dis360.py` disassembles that code with the opcode table from
  github.com/dthierbach/olivetti-p6060.

## PUCE CPU (`src/devices/cpu/puce`)

- Registers A0-A15 and B0-B15 of 8 bits; Ln = Bn:An. 64K words of 16 bits; word operations use word
  addresses, byte operations byte addresses (even = high byte).
- Four levels: L0 is the PC of level 4, L1 of level 3 (reset at 8000), L13 of level 2, L12 of level 1.
  COM C0 ends a level.
- Indicators: D0 carry, D1 zero, D2 half carry of ADD and SOT (the BCD adder of the ROM at 84D5-84EC
  tests it right after ADDA with a 0x66 bias). Shifts never touch D1: the firmware's 8x8 multiply
  (ADBF-ADCB) depends on it, and with D1 set by shifts MLH gave wrong results and RUN failed.
  ICA/ICB/ICL leave the indicators alone; AND keeps D0.
- Level 1 and 2 requests are latched. Level 3 follows its line until the level is taken, then stays
  until COM C0; COM C1 and memory probe faults request level 3 directly.
- The ROM memory probe (8098-80A0, DI bit 3) expects writes to the ROM or firmware RAM, and any access
  above BFFF, to request level 3 like a missing module. User memory is words 0000-7FFF.

## Floppy (`src/mame/olivetti/p6060_fdc.cpp`)

- The FLODIS unit holds two 8" disks (IBM 3740 format, 77 x 26 x 128, FM) under one head carriage; the
  SEDIA signal only selects the head (FLODIS manual). The firmware selects E0 for disk 1 and 60 for disk 2
  and seeks disk 2 counting steps from the track disk 1 left, so both controllers share the cylinder.
  With separate cylinders RUN failed with ERROR 12 *A when a disk was in drive 2, because RUN writes a
  work area on that disk.
- Selection answers on level 3 with type 01. Commands: 40/48 seek mode (bit 3 forward), 50/58 step, each
  step reports type 08 status 02, track 00 status 46; 80 loads the head (sector marks pass as status 02),
  80 00 starts a transfer, 81 writes, 82 verifies, a closing 00 reports type 04.
- Each record raises level 1 per byte: ID (7), data mark, 128 data, CRC (2), then one more request for a
  read and two for a write or verify. The CPU sends the expected ID and the controller compares it
  (COM C7 off, C8 on). "Sector read" is reported with the last data byte.
- The firmware double selection (AA1F, then AAC4 within 400 us) switches the controller to answer its
  command bytes with type 03.

## GOINO (display, keyboard, console, printer, buzzer)

- Firmware output words to the GOINO: `20xx` shifts one 5x7 column into the 224 column display,
  `40xx` shifts one lamp bit (16 lamps), `FFxx`/`F1`-`F4` drive the printer, `F0`-`FF` control words.
- Its level 3 tick is one shot, re-armed by the handler's F4 (A402). The tick stops when the boot ROM is
  entered again (restart after CONFIGURE).
- Keyboard: type 10 events, code read with DEA A0. Codes are upper case ASCII; 61-7A are BASIC keyword
  keys, 8E END OF LINE, F0-F7 command keys, 90-9B function keys F1-F12. The firmware keeps one key, so
  the driver queues keys while lamp 9 (keyboard ready) is not steady.
- Console keys: type 30 events, code read with DEA 85: 80 NO PRINT, 81 PRINT ALL, 82 STEP, 83 TRACE,
  84 CONTINUE, 85 BREAK, 86 CALCULATOR MODE.
- DEA 90 returns the printer status (bit 4 busy) and, in the low nibble, the decimal wheel: 0-13
  decimals, 14 ST, 15 Flt.
- Buzzer: lamp bit 13 (INIO X'40'). The tone (2 kHz, 150 ms) is a guess.
- Lamps are MAME outputs `lamp0`-`lamp15`; lamp 4 is "program running", lamp 8 "keyboard ready".

## Thermal printer

- `FFxx` starts a line; each F4 prints 7 dot columns; F1 ends the line; F2 is one paper step (10 per
  text line); F3 ends the feed.
- RAM word 1 (bytes 2-3) addresses the 7 columns and the printer advances it past them, like a
  channel. For text the firmware builds each character from the font in RAM (byte 0A00 + code,
  columns 0x82 apart) and points the address back at it before each F4 (A42B). For the plotter
  (OPTIONS PLO) it lets the address run along a 70 column row of the image (buffers 7680 and 78B7,
  10 groups per row, 6 paper steps per row, 8 dots per column; A412-A42A).
- Text lines also go to MAME's printer device (`-prin file.txt`), decoded back with the RAM font;
  plotter rows only go to the paper on screen.

## Software notes

- OPTIONS MAT,STR,PLO loads the matrix, string and plotter routines; without them a program needing one
  stops with ERROR 75. The system disk of the release has them applied.
- The demo on disk 001 (`RUN *DEMO`) is Olivetti's 1977 demonstration of its structural analysis package.
  It needs OPTIONS and a second drive.
- Error messages: general system manual, pages 561-573 (Italian). "*A" after a number is not a line
  number.
- `docs/disk-summary.txt` lists the 144 floppies: label, system release, datasets and library files.
