Olivetti P6060 (1975) in MAME for Windows
=========================================

The P6060 is a 1975 Olivetti desktop system: a one line display of 32
characters, keyboard, console with 7 lit keys and indicators, decimal wheel,
thermal printer and 8" floppy disk drives built in. Its processor (PUCE) loads
its microcode from the floppy and uses it to interpret an instruction set close
to the IBM 360. Here the Release 2.0 operating system boots from floppy 122
and works in BASIC.

The emulator is MAME 0.289 with a P6060 driver of its own; everything is in
this folder, nothing needs installing.


START
-----
1. Double click start.bat.
2. A window opens: at the top the 32 character display, below it the 16
   console lamps and, below them, the printer paper. For a second all the
   lamps light up and it beeps (the ROM self test); that is normal.
3. About 6 seconds later READY appears. You can type now.


DEMO
----
demo.bat starts the P6060 with floppy 001 in the second drive: the program
Olivetti used in 1977 to demonstrate its structural analysis package (in
Italian). demo.bat types RUN *DEMO and answers 0 to the first question (1 was
for when an Olivetti salesman explained it alongside).

From there it runs on its own: it sets up a plane frame (TELAI PIANI) with 15
nodes and 16 members. Every value is already stored; the demo shows it on the
display for a couple of seconds, with a beep, as if someone were typing it, and
everything is printed on the paper. First it draws the structure on the paper
with the thermal printer. It takes about 9 minutes.

At the end the demo asks whether to print the results of the calculation;
demo.bat answers 0 by itself, so there is nothing to press. Then the program
goes back to its start and waits at its first question: type 0 and Enter to
see it again, or close the window.

Every time demo.bat starts, the demo floppy goes back to its original state
(disks\demo-original.imd); the system works on disks\demo.imd.


FIRST PROGRAM
-------------
Type these lines, each followed by Enter (lower case is fine, the system
turns it to upper case):

   NEW
   10 FOR I=1 TO 5
   20 PRINT I, SQR(I)
   30 NEXT I
   40 END
   RUN

PROGRAM RUNNING appears and the table is printed on the paper, below the
display. Then it goes back to READY. LIST prints the program.

To see a line on the display: FETCH 10.
DISP "TEXT" writes on the display instead of printing.


KEYBOARD
--------
   Enter               END OF LINE (sends the line)
   Backspace           CHAR DELETE
   Left / Right arrow  moves the pointer inside the line
   Esc                 CLEAR (clears the line)
   F1 to F12           P6060 function keys F1 to F12
   Letters, digits and signs: as on the PC keyboard.

The P6060 command keys (LIST, OLD, AUTO#, SAVE, RUN, DELETE LINE, NEW, FETCH)
are typed with letters; they can also be given a key in the MAME menu (Tab,
Input (this Machine)).

The ninth lamp (counting from the left) lit steady means the system is waiting
for the keyboard; blinking means busy. What you type meanwhile is queued and
goes in when the lamp is steady again.


CONSOLE
-------
The 7 console keys are on the editing block of the PC keyboard:

   Pause       BREAK            stops the running program (or LIST)
   Page Down   STEP             stops the program, then runs line by line
   Page Up     CONTINUE         resumes the stopped program
   End         TRACE            prints the number of each line executed
   Insert      PRINT ALL        also prints everything shown on the display
   Delete      NO PRINT         prints nothing
   Home        CALCULATOR MODE  calculator: type 22/7 and Enter

Each one lights up while active: NO PRINT is the 1st lamp, PRINT ALL the 2nd,
STEP the 3rd, TRACE the 4th, CONTINUE the 5th (lit while a program runs),
BREAK the 6th and CALCULATOR MODE the 7th. To turn TRACE, PRINT ALL, NO PRINT
or CALCULATOR MODE off, press the same key again.

Decimal wheel: sets how many decimals the calculator shows (0 to 13), or ST
(8 significant digits, the default) or Flt (scientific notation). Change it in
the MAME menu: Tab, Machine Configuration, Decimal indicator.


PRINTER
-------
The thermal printer shows as a strip of paper below the lamps. Everything
printed is also saved as text in printer.txt, in this folder (it starts over
every session: copy it if you want to keep it). Drawings (OPTIONS PLO, like the
one in the demo) only show on the paper in the window, not in printer.txt.


FLOPPIES
--------
disks\system.imd is the system floppy (122, Release 2.0), with OPTIONS
MAT,STR,PLO already applied: matrices, character strings and drawing on the
printer work from the start. The system writes on it (saved programs,
configuration), so it changes with use.

Backup: original-disks.7z holds the 144 original floppies untouched (and a PDF
with their index). To start over from scratch, take 122.IMD out of that 7z,
rename it system.imd and put it in the disks folder instead of the used one.
That original 122 has no options; to get them type OPT MAT,STR,PLO (the system
restarts and comes back to READY).

To use another floppy in the second drive: MAME menu (Tab), File Manager,
flop2, and pick the .IMD (better a copy, because MAME rewrites it).


MEMORY CONFIGURATION
--------------------
CONFIGURE,MS=16 leaves 16 KB of user memory and restarts the system (READY
again in about 10 seconds). CONFIGURE alone goes back to the full memory. The
short form CON only works without operands: CON MS=16 gives ERROR 196.


BUZZER
------
The P6060 has a buzzer that beeps, for example, on errors. The tone (2 kHz, a
short beep) is an approximation: there is no recording of the original.


MESSAGES THAT MAY LOOK ALARMING
-------------------------------
- All lamps lit and a beep at start or after CONFIGURE: it is the self test.
- ERROR followed by a number: an error of the P6060 itself (for example 196 =
  invalid operand, 211 = no program in memory, 187 = file not found, 75 = the
  program needs an option that is not loaded: OPT MAT,STR,PLO is missing). The
  list is in the general system manual, pages 561 to 573.


QUIT
----
Close the window. (Or: Scroll Lock, then Esc; with Scroll Lock the keyboard
goes from the machine to the MAME menus, and MAME says so on screen.)
