# Third-party material

The source code in this repository is BSD-3-Clause (`LICENSE`). The Windows pack in the releases also
contains material that is not covered by that license:

- **MAME 0.289** (`p6060.exe`), built with this driver. MAME is distributed under the GPL-2.0-or-later,
  with many files under BSD-3-Clause; its source is at github.com/mamedev/mame (tag mame0289).
- **The P6060 boot ROM** (`roms/p6060/romca.bin`), dumped and published at
  github.com/dthierbach/olivetti-p6060.
- **The Olivetti floppy disks** (`disks/`, `original-disks.7z`): the system software, BASIC programs and
  application packages of the P6060, copyright Olivetti. The images and their index come from
  z80ne.com. `disks/system.imd` is disk 122 after `OPTIONS MAT,STR,PLO`; `disks/demo-original.imd` is
  disk 001 unchanged.

They are included so the machine can be run for preservation and study.
