# PadPort: virtual joystick drivers for Windows 3.0 to NT 4.0

PadPort gives Windows joysticks made from console pads on the parallel port (wired like SNESKey
and DirectPad Pro), the analog game port, the keyboard, the mouse, or a state set by a program.
Its companion [PadMap](https://github.com/horsepijjd/padmap) does the opposite: it turns any
joystick into keys and mouse movement, down to Windows 3.0 in real mode.

| File | System | What it is |
|---|---|---|
| `WIN16\PADPORT.DRV` | Windows 3.0 with Multimedia Extensions, 3.1, 95/98/ME | MMSYSTEM joystick driver |
| `NT\PADPORT.SYS` + `NT\PADPORT.DLL` | Windows NT 3.1, 3.5x, 4.0 (x86) | kernel driver (port access) + WINMM joystick driver |
| `NT\PADSET.EXE` | Windows NT | installer, settings and test tool |
| `DOS\PADREAD.EXE` | DOS | reads devices with the same code as the drivers, for testing wiring |
| `TEST\LPTPAD.EXE`, `TEST\JOYTEST.EXE` | Windows host / emulated Windows | emulator test tools, see below |

Plain Windows 3.0 has no joystick API (it came with the Multimedia Extensions and 3.1). On plain
3.0, PadMap reads the pads and the game port itself with the same code (`src/pad`).

## Devices

Each joystick is one device string: `type [, port] [, pin] [, pad] [, options]`.

| Type | Device | Wiring (DB25 pins) |
|---|---|---|
| `snes` | SNES pad, 12 buttons | clock 2, latch 3, power 4-9, data 10 / 12 / 13 / 15 / 11 (pads 1-5, SNESKey order) |
| `nes` | NES pad | same as SNES |
| `fourscore, lpt1, PIN, 1\|2` | NES Four Score: pad 1 or 2 of a data line | data 10 (pads 1, 3), 12 (pads 2, 4) |
| `snesmt, lpt1, PIN, 1-4` | SNES MultiTap | as SNES, select 4; pads 1-2 with select high, 3-4 low |
| `psx` | PlayStation pad, digital or DualShock analog (left stick X/Y, right stick Z/R) | command 2, attention 3, clock 4, power 5-9, data 10 (or 11, 12, 13, 15) |
| `genesis` | Genesis / Mega Drive, 3 and 6 buttons (detected) | up 11, down 10, left 12, right 13, A/B 15, Start/C 1, select 14, power 2-4 |
| `atari` | Atari 2600 / DB9 joystick, 2 buttons | as Genesis, fire 15, fire 2 on pin 1 |
| `gameport [, a\|b\|ab]` | analog joystick on 201h; `ab` = 4 axes | self calibrating |
| `keys` | keyboard keys: up, down, left, right, then one key per button | |
| `mouse` | mouse: cursor position as X/Y, mouse buttons (or keys) as buttons | |
| `api` | set by a program with `PadSetState` | |
| `none` | not used | |

Port: `lpt1`-`lpt3` (Windows 3.x/9x: from the BIOS; NT: 378h, 278h, 3BCh) or an address
(`378`, `0x278`, `3BCh`). Options: `delay=N` (microseconds per half clock: SNES 6, PSX 10,
Genesis 20 by default), `always` (report the pad even if it does not answer: third party pads
without the SNES/NES presence bit), `sync` (wait by reading the status port, for emulators).
SNES and NES pads are detected by the bit after the last button, which official pads hold low.

Button order (remapping): `ButtonsN=b, a, y, x, l, r, select, start` lists which pad button
becomes joystick button 1, 2, ... Names: `up down left right a b c d x y z l r l2 r2 l3 r3 select
start mode cross circle square triangle none` (`l1`, `r1`, `fire` also work). Defaults: SNES
B A Y X L R Select Start; NES A B Select Start; PSX Cross Circle Square Triangle L1 R1 L2 R2
Select Start L3 R3; Genesis A B C X Y Z Start Mode.

Key names: `up down left right ctrl alt shift rctrl ralt rshift space enter esc tab backspace
insert delete home end pgup pgdn f1-f12 a-z 0-9 num0-num9 num* num+ num- num. num/ numenter
comma period slash semicolon quote grave minus equals lbracket rbracket backslash capslock
numlock scrlock pause prnscrn lbutton rbutton mbutton none`.

## Windows 3.0 MME, 3.1, 95/98/ME: PADPORT.DRV

Install with Control Panel, Drivers, Add, Unlisted (the directory with `PADPORT.DRV` and
`OEMSETUP.INF`), or copy `PADPORT.DRV` to `WINDOWS\SYSTEM` and set in `SYSTEM.INI`:

    [drivers]
    joystick=padport.drv

Restart Windows. Settings: Control Panel, Drivers, PadPort, Setup (or PadMap, Options, PadPort
driver). The dialog shows the live state of the joystick and fits a 320x200 screen. The
settings are in `SYSTEM.INI`:

    [padport.drv]
    Joystick1=snes, lpt1, 10
    Joystick2=psx, lpt1, 13
    Buttons1=b, a, y, x, l, r, select, start
    Keys3=w, s, a, d, space, lctrl

MMSYSTEM of Windows 3.x uses joysticks 1 and 2; Windows 95 up to 16. `PadSetState(id, &state)`
(exported, `id` 0-based, `state` = x, y, z, r as WORD 0-65535 and buttons as DWORD) sets an
`api` joystick.

On Windows 95 only 16-bit programs (through MMSYSTEM) see the joysticks of PADPORT.DRV: the
32-bit WINMM and the Joystick control panel read `VJOYD.VXD` instead.

## Windows NT 3.1 - 4.0: PADPORT.SYS, PADPORT.DLL

As administrator, from the directory with the three files: `padset install`. It copies the
drivers, creates and starts the `PadPort` service and sets `[drivers32] joystick=padport.dll`.
Settings: `padset config` (dialog), `padset set 1 "psx, lpt1, 10"`, `padset buttons 1 ...`,
`padset keys 3 ...` (in `HKLM\System\CurrentControlSet\Services\PadPort\Parameters`, values
`JoystickN`, `ButtonsN`, `KeysN`). `padset show` and `padset test` show what WINMM reports.
`padset remove` uninstalls. The kernel driver only touches the ports named in its settings.

## Building

`./build.sh` in Linux or WSL with Open Watcom v2 (`WATCOM`, default `../ow` or `~/ow`), NASM
and Python 3. Output in `bin`. Checks:

- `tests/host/run.sh`: the core against a model of the pads (SNES, NES, Four Score, MultiTap,
  PlayStation digital and analog, Genesis 3/6, Atari, game port, keys, mouse, settings).
- `tools/checkimp.py DIR MODULE...`: every import exists in the target system (Windows 3.0 MME
  and NT 3.1 modules from the original media).
- `tools/check8086.py`: no 80186+ instructions in code meant for 3.0 real mode on an 8086.

The reference modules are not in the repository; extract them from your own media into
`.ref` (ignored by git), for example `.ref/win30/MWIN`, `.ref/nt31/I386`.

## Testing in 86Box without pads

86Box (6.0) can connect LPT1 to a named pipe. `bin\TEST\LPTPAD.EXE` is the other end: it
models the pads and answers every write of the data register with the input pins.

    lptpad -p padtest -s state.txt snes:10 snes:12 psx:13:analog

In 86Box: Ports, LPT1 device Named Pipe, parallel cable "Unidirectional (8-bit) / LapLink
(4-bit)", path `padtest`. The state file lists the held buttons (`1 b+start`, `2 a+up`); `-k`
takes them from the host keyboard. The pipe adds latency, so use the `sync` option and a long
delay in the guest: `snes, lpt1, 10, delay=3000, sync`. The control lines do not pass the pipe,
so Genesis and Atari pads cannot be tested this way.

`tests/emu` builds test disks from the original media and runs them in 86Box with LPTPAD on
LPT1. `JOYTEST.EXE` checks PADPORT.DRV through MMSYSTEM (caps, `api` joystick, parallel port
SNES pad) and PadMap's key output, writes `C:\TEST\JOYTEST.LOG` and exits Windows. The image
scripts take PadMap from `PADMAP_BIN` (default `../padmap/bin`, a PadMap checkout next to this
one); without it the PadMap checks fail.

    powershell -File tests\emu\runwin30.ps1 -Name t1 -Batch tests\emu\t_win30mm.bat -MsDos
    powershell -File tests\emu\runwin30.ps1 -Name t2 -Batch tests\emu\t_wfwmm.bat -Os wfw
    powershell -File tests\emu\runwin30.ps1 -Name t3 -Batch tests\emu\t_w30real.bat

- `mkdosimg.sh`: 128 MB disk with FreeDOS 1.4 (default) or MS-DOS 6.22 (`MSDOS=1`).
  Windows 3.0 standard and 386 enhanced mode do not start on FreeDOS; use MS-DOS.
- `mkwin30.sh`: Windows 3.0 with Multimedia Extensions (Creative Labs CD, `MWIN`), display
  `vga`, `cga` (640x200 monochrome) or `mcga256` (320x200).
- `mkwfw.sh`: Windows for Workgroups 3.11, 386 enhanced mode. The floppies use KWAJ
  compression: `kwajnames.py` writes an `EXPAND` batch, `t_expand.bat` runs it in 86Box and
  `getwfw.sh` copies the files out.
- Tools: mtools (`MTOOLS`, default `~/qemu-local/root/usr/bin`), 86Box (`BOX86`, default
  `../etc/86box/86Box.exe`). The operating systems come from your own media in `.ref`:
  `msdos622/Disk1.img` (or `MSDOSIMG`), `win30/MWIN`, `wfw311x`, `nt31/I386`, `nt4/I386`.
- `tests/emu/p55t2p4.nvr`: CMOS of the test machine (ASUS P/I-P55T2P4), so that the BIOS does
  not stop at "CMOS checksum error".

Results so far (86Box 6.0): PADREAD reads two SNES pads and detects a missing third;
Windows 3.0 MME standard mode and Windows for Workgroups 3.11 enhanced mode pass all 13
JOYTEST checks (journal playback keys on 3.0, `keybd_event` on 3.11); Windows 3.0 real mode:
PadMap reads the parallel port pad itself and sends keys. Both dialogs fit at 320x200.
SNESKey's test screen starts and finds the pads but shows no buttons: it reads the port faster
than the pipe answers, so validating against SNESKey needs a pad device inside the emulator.

Windows NT and 95 (`vmctl.ps1` drives a VM step by step: start, keys, type, shot, stop):

- NT 3.1 (installed with `mknt31.sh`; BIOS boot order A first for the setup floppy): `padset
  install`, `diag`, `set`, `show` (B + Start = buttons 0081), `config` with the live state, and
  PadMap under WOW typing "padport" into Notepad and moving the pointer in mouse mode.
- NT 4.0 (unattended, `mknt4.sh`): the same, plus the PadMap mapping dialog.
- Windows 95 (`mkwin95.sh`, then `w95pad.sh` for the files and `SYSTEM.INI`): MMSYSTEM loads
  PADPORT.DRV; JOYTEST passes 13 of 13; PadMap types into Notepad; the settings dialog works.
  The Joystick control panel and 32-bit programs do not see PadPort: Windows 95 WINMM reads
  joysticks from `VJOYD.VXD`, not from the 16-bit driver. That needs a VxD (not written).

In the emulator the pipe sometimes drops a read during a long hold, which shows as a doubled
letter; holds of under half a second typed cleanly.

## License

MIT, see `LICENSE`.
