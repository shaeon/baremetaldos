# BM-DOS changelog

*[Leer en español](CHANGELOG.es.md)*

Every change in each version of the fork (github.com/shaeon/baremetaldos),
newest first. Each new version adds its entry here.

Legend: **New**, **Changed**, **Fixed**. The numbering is the fork's own (the
`BMDOS_VERSION` file), not that of the original BM-DOS by
[@mmoroca](https://github.com/mmoroca), which goes by date.

## Unreleased

- **Fixed**: USB pads that Circle does not know (the common USB SNES pads, and
  any generic HID pad): their buttons came out wrong or did nothing, and a d-pad
  reported as a hat did nothing. Their buttons are now read in HID order (1-6 as
  A, B, X, Y, LB, RB; Select and Start by the number of buttons) and the hat is
  the d-pad. The log says whether each pad is `known` or `generic HID`. From
  @mmoroca's .105.
- **Changed**: with the 2-axis joystick, buttons 3 and 4 fire buttons 1 and 2
  as well, so any face button fires. With 4 axes, the shoulders and triggers
  that are not DOS buttons no longer click the emulated mouse.
- **Fixed**: the README put the CM5 with the Pi 4; it takes the Pi 5's kernel.

## 0.80 (9 December 2026)

First published version of the fork. It starts from @mmoroca's BM-DOS
2026-11-10.78 and includes his fixes up to .104.

### Installing and updating

- **New**: one download, `BM-DOS-0.80-sd.zip`. Unzip it and copy its contents
  to a FAT32 card, and it boots on the Pi 3, the Pi 4/400/CM4 and the Pi
  5/500/CM5. Nothing needs compiling.
- **New**: an updater on the board itself (SETUP, Sistema, Actualización). It
  finds the latest GitHub release, downloads it over HTTPS and installs it. It
  keeps `boot.conf`, `dosbox/dosbox.conf`, `cmdline.txt`, `config.txt` and
  `wpa_supplicant.conf`, and never touches `dos/` or `dosbox/saves/`. This is
  the first version, so the updater can first be used when 0.81 comes out.
- **New**: GitHub Actions builds the three kernels and the card on every
  change. A `v*` tag leaves a draft release.

### SETUP (configuration menu)

- **New**: a BIOS-style setup screen. It opens with **DEL** or **F2** at boot,
  or with **Win+F12** at any time.
- **New**: the Sistema, Vídeo, Máquina (machine, memory, CPU and speed), Sonido
  (output, volumes, cards, MIDI and sound tests), Unidades (C:/E: folders, A:/D:
  images swapped live and a card browser), Entrada (keyboard, mouse and
  gamepads), Rendimiento and Arranque pages.
- **New**: choose the WiFi network from the menu, with the networks in range,
  the password and the country.
- **New**: save, discard or go back to the defaults. On exit you can save and
  stay, or save and restart the board.

### Boot

- **New**: a PC boot screen, with a BIOS-style logo and the boot time. Every
  step is timed into `SD:/bmdos-arranque.txt`.
- **New**: a session log in `SD:/bmdos.log` (`log_file` in `boot.conf`). The
  previous session's log is kept as `.bak`.
- **Changed**: it boots at the top clock from the start (except in power-saving
  mode), and the wait is shorter.

### Network

- **New**: Ethernet or WiFi (on by default), with DHCP. DOS's clock is set from
  the network (NTP).
- **New**: a TCP modem and null-modem on COM1/COM2, and IPX over UDP
  (`IPXNET`) for network games, on in `dosbox.conf`.
- **New**: the card's web server (`web_server = on` in `boot.conf`, with an
  optional password). It uploads, downloads, renames, moves and deletes files
  and shows the free space. It has a fixed upload progress box, works on
  phones, and leaves alone whatever a DOS program has open.
- **New**: what is uploaded through the web shows up in DOS without `RESCAN`.

### Sound and MIDI

- **New**: MT-32 (Munt) and General MIDI (FluidSynth), rendered on core 1. The
  SoundFont loads fast, a read error is retried, and one there is no memory for
  is refused.
- **Changed**: Gravis Ultrasound, General MIDI and an intelligent MPU-401 are on
  by default.
- **Changed**: the final mix is done in floating point, with a soft limiter and
  a DC blocker. Peaks in DOSBox's mix are rounded off instead of cut flat.
- **Fixed**: the `BLASTER` variable announces the MPU (`P330`), so games built
  with Allegro find the MIDI.
- **New**: the panel shows audio gaps (`gap`), clipping (`clip`) and the warning
  `LENTO: menos ciclos, Ctrl+F11` when the emulated machine falls short of its
  own speed.

### Video

- **New**: the picture is presented on core 2, triple-buffered with vsync
  (`video_core` and `vsync` in `boot.conf`).
- **Changed**: sharp scaling by default (`scaler = sharp | smooth`).
- **Fixed**: Pi 5. The picture was garbled because the firmware gave a 24-bit
  frame buffer. `config.txt` now asks for 32 bits on the Pi 5.

### Keyboard and gamepads

- **Fixed**: Caps Lock and Num Lock work, not just their LEDs.
- **Fixed**: fast typing gave repeated letters ("aas" instead of "as"). The left
  Shift in the menu and the key next to Enter (Ç on a Spanish keyboard) work
  too. Keys are now handled outside the USB interrupt.
- **New**: USB gamepads work as real PC joysticks, up to two. They can be set
  up in `boot.conf` and in the menu: type, buttons 1 to 4, and Start and Select
  (Enter and Esc by default).

### DOS

- **New**: Ctrl+Alt+Del works as on a PC. The BIOS asks, and DOS restarts, not
  the board.
- **Fixed**: C: shows the card's real free space, capped at 2 GB so that old
  programs are not confused.
- **Changed**: reads from disk and ISO images, and `COPY`, are faster.

### Performance and stability

- **New**: the clock governor measures the work per emulated frame, rises early
  when a program starts or on an audio gap, and takes the temperature into
  account.
- **Fixed**: the governor lowered the clock when it should have raised it.
- **Fixed**: the core options that BM-DOS answers now reach DOSBox (none of them
  matched before).
- **Fixed**: the frame pacing is exact in modes with rates such as 59.94 Hz or
  70.086 Hz.
- **Changed**: the stall watchdog waits 10 s instead of 2, so a long `COPY` no
  longer blanks the screen with a false stall. Any single call into the core
  over 250 ms is written to the log.
- **Fixed**: restarting DOS survives a second and third go. Also fixed:
  firmware calls from two cores (which read 0 MHz and 0 degrees), lost MIDI
  notes, FluidSynth's messages drawn over the picture, and stopping the audio on
  exit.
