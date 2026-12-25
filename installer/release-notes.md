<!--early-->
> [!WARNING]
> **This is an alpha: an early version for testing.** Expect faults, and don't rely on it as your only way to stop a train. Keep another way to cut track power within reach.
>
> Tested so far on the 3.5" board, mostly with a simulated Command Station. **Not yet tested on the 2.8" CYD.**

<!--/early-->
## Install it

**[Install from your browser]({{PAGE}})**, using Chrome or Edge on a computer and a USB data cable. It keeps your saved locos and settings if you leave "Erase device" unticked. Download a backup from the web editor first.

After installing, test **STOP** with a slow loco before anything else.

## Changed since 0.2.0-alpha.1

- With the optional knob: turning it no longer switches tabs behind an open menu, form or popup, so closing one takes you back to where you were. The speed still changes as you turn.

## What's new in 0.2.0

- New Loco tab with a speed dial and function buttons that light up when they're on
- STOP: tap for this loco, hold for every train
- A clear warning when the Command Station stops answering, and automatic reconnection
- Turnouts by name, routes and automations
- Guided loco programming
- New web editor for locos, functions, groups and consists, with backup and restore

SD cards are no longer used.

## Found a problem?

[Report it here]({{REPO}}/issues). Say which board you have, that you're on {{VERSION}}, and what you pressed.

## Flashing by hand

Most people don't need the files below. Each fills the whole board, so write it at address `0x0`. **This erases saved locos and settings.**

| Board | File |
|---|---|
| 2.8" CYD (ESP32-2432S028R) | `DCC-EX-CYD-{{VERSION}}-2.8-CYD.bin` |
| 3.5" (ESP32-32E, ST7796 screen) | `DCC-EX-CYD-{{VERSION}}-3.5.bin` |
