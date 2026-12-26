<!--early-->
> [!WARNING]
> **This is an alpha: an early version for testing.** Expect faults, and don't rely on it as your only way to stop a train. Keep another way to cut track power within reach.
>
> Tested so far on the 3.5" board, mostly with a simulated Command Station. **Not yet tested on the 2.8" CYD.**

<!--/early-->
## Install it

**[Install from your browser]({{PAGE}})**, using Chrome or Edge on a computer and a USB data cable. It keeps your saved locos and settings if you leave "Erase device" unticked. Download a backup from the web editor first.

After installing, test **STOP** with a slow loco before anything else.

## Changed since 0.2.0-alpha.3

- Buttons that are off now have a thin outline, and a lighter grey in the dark theme, so they're easier to see when the screen is at an angle

## Changed in 0.2.0-alpha.3

**Please update if you have alpha.1 or alpha.2.** Alpha.3 fixed two serious faults:

- **A train could keep moving with the dial at 0.** A quick change up and back, such as 0 to 5 to 0, could lose the last command. The latest speed is now always sent.
- **The throttle could restart over and over when switched on.**

Also:

- Dragging the speed dial is much smoother, and no longer sticks part way
- The keypad, the Functions screen and turnouts respond faster
- Opening a consist shows the speed it's already doing
- Both themes have stronger contrast, and the dial's needle is easier to see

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
