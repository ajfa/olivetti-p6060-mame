# Olivetti P6060 in MAME

A MAME driver for the Olivetti P6060 (1975), the desktop computer that put the floppy disk drives
inside the machine: a 32 character display, keyboard, console with lit keys and a decimal wheel, a
thermal printer and a FLODIS unit with two 8" disks. Its TTL processor, PUCE, loads microcode from the
floppy and with it interprets an instruction set close to the IBM 360, in which the operating system
and BASIC are written.

The driver emulates the machine at the microcode level, so the original boot ROM and the original
system floppies run unchanged. Release 2.0 (disk 122) boots to `READY`, and BASIC programs run, print,
draw on the printer and use both drives.

Nobody else emulated the P6060 before this driver. No documentation of the floppy controller or of the
GOINO (the display, keyboard and printer controller) is known; how they work was measured from the boot
ROM and the firmware. `docs/hardware.md` writes it down.

## Download

The [release](https://github.com/ajfa/olivetti-p6060-mame/releases) has a ready to run Windows pack:
the emulator, the boot ROM and the floppies. Unzip it and double click `start.bat`, or `demo.bat` for
Olivetti's own 1977 demonstration program, which runs by itself for about 9 minutes and draws a
structure on the thermal printer. `README.txt` inside the pack explains the keyboard and the console.

## What works

- Boot ROM self test, memory probe and the firmware load from floppy; the system reaches `READY` in
  about 7 seconds.
- BASIC: editing, `RUN`, `LIST`, `SAVE`/`OLD`, decimal floating point, `CONFIGURE`, `OPTIONS`
  (matrices, strings, plotter).
- Display, keyboard (with the BASIC keyword and command keys), the 7 console keys and their lamps,
  decimal wheel, buzzer.
- Thermal printer, text and plotter graphics, shown as a strip of paper under the display; text lines
  also go to a text file.
- Both disks of the FLODIS unit, read and write, IMD images.

Not working yet: system releases 3.x and 4.x do not boot (4.1 stops polling the floppy controller after
selecting it), and the external peripherals (video display, serial and IPSO printers) are not emulated.
The buzzer tone is a guess, so the driver flags its sound as imperfect.

## Layout

    src/devices/cpu/puce/   the PUCE CPU and its disassembler
    src/mame/olivetti/      the machine (p6060.cpp) and the floppy controller (p6060_fdc.*)
    build/                  build for Linux (MAME 0.289) and for Windows (MSYS2 MinGW64)
    pack/                   launchers, demo script and README of the Windows pack
    tools/                  headless runner, Lua probes, 360 test benches, disk tools, pack builder
    docs/                   hardware notes and a summary of the 144 floppies

## Building

The driver is added to a MAME 0.289 source tree as the `p6060` subtarget:

    MAME_DIR=/path/to/mame bash build/build-linux.sh

`build-linux.sh` copies the sources, registers them, and builds with one job per 2.5 GB of free memory
(at most 3). For Windows, copy the prepared tree with `build/copy-tree.sh` and run
`build/build-windows.sh` from an MSYS2 MinGW64 shell. The executable needs only system DLLs.

## Running headless

    P6060_ROM=/path/to/romca.bin bash tools/run.sh 40 -flop1 disks/122.IMD

`tools/run.sh` runs without a window (`SDL_VIDEODRIVER=dummy`, `-video none`) in `$P6060_WORK`.
`tools/press.lua` and `tools/natkey.lua` type text and take snapshots; `tools/snapdec.py` turns the
snapshots back into display text. `tools/demo-test.sh` runs the whole demo and checks how it ends.
The 360 test benches (`tools/t360.py`, `tmem.py`, `tmem2.py`, `treg.py` and the rest) assemble small
programs, run them through the emulated firmware and compare the results with IBM 360 semantics; they
all pass.

`tools/make-pack.sh` builds the Windows release from the executable, the ROM and the floppy images,
including the system disk with `OPTIONS MAT,STR,PLO` already applied (`tools/make-system-disk.sh`).

## Where to look

- [github.com/dthierbach/olivetti-p6060](https://github.com/dthierbach/olivetti-p6060): the boot ROM
  dump, the PUCE disassembler, commented listings of the ROM and of firmware 2.0, and a catalog tool for
  the floppies. This driver started from that work.
- [z80ne.com/p6060](https://www.z80ne.com/default.asp?page=/p6060/software.asp): the 144 floppy images
  and the scanned manuals (general system manual with the error list, Assembler, FLODIS, STAC service
  manuals). `tools/fetch-manuals.sh` downloads the manuals.
- US patents 4032895 and 3987420 describe the PUCE microinstructions.

## License

BSD-3-Clause, the license of MAME drivers; see `LICENSE`. The Olivetti software and the boot ROM in the
release are not covered by it; see `NOTICE.md`.

## AI assistance

Written with Claude Opus 5.5 (model claude-opus-5-5, Anthropic) through Claude Code.
