# DCC-EX-CYD

**A handheld WiFi throttle for [DCC-EX](https://dcc-ex.com/) model railways, built on a low-cost ESP32 touchscreen.**
Drive locos and consists, work turnouts, switch track power and program CVs from one small screen. Set up your locos from
a phone or computer.

It began as a fork of [EX-T3-WiFi](https://github.com/DCC-EX/EX-T3-WiFi) and runs on two ready-made boards: the 2.8"
"Cheap Yellow Display" (CYD) and a 3.5" version.

<p align="center">
  <img src="docs/img/demo.webp" width="320" alt="Animation: choosing loco 60 by name, dragging the dial up to speed, switching on two functions, tapping STOP, then driving in reverse">
  <br>
  <sub>Choosing and driving a loco on the 3.5" board.<br>Throttle pictures on this page are drawn by its own screen code running on a computer, with example locos.</sub>
</p>

> [!WARNING]
> **This is an alpha: an early version for testing.** Expect faults. It has been tested on the 3.5" board, mostly with a simulated
> Command Station, and not yet on the 2.8" CYD. Please [report any problems](https://github.com/yogihybo/DCC-EX-CYD/issues).
> For the previous version, use [commit `ec90441`](https://github.com/yogihybo/DCC-EX-CYD/tree/ec90441).

> [!WARNING]
> **Don't rely on a WiFi throttle as your only way to stop a train.** If the connection drops, a moving train keeps moving
> and the throttle can't stop it. Keep another way to cut track power within reach.

---

## What's new

- **New Loco tab:** a clearer speed dial, your favourite functions on fixed buttons, and the rest on one full screen.
- **A proper STOP button:** tap to emergency-stop this loco, hold to stop every train.
- **A clear warning when the connection drops,** instead of controls that quietly do nothing.
- **New web editor:** made for phones as well as computers, with no internet needed. Each loco can have its own functions.
- **Our own icons:** 140 function icons, including air horn, ditch lights, pantograph and sanding.

> [!IMPORTANT]
> **Updating from an earlier version?** The new firmware needs the new web pages. The [browser installer](#install) updates both.
> With PlatformIO, do both [steps 3 and 4](#3-upload-the-firmware).

## What you get

- **Driving:** speed by touch or with an optional rotary knob, forward and reverse, and quick switching between several locos.
- **Functions F0 to F28:** each with its own name and icon, either on/off or only while held.

  <p align="center">
    <img src="docs/img/icons.webp" width="610" alt="The 16 built-in functions with their icons: headlights, bell, horn, dynamic brake, ditch lights, cab light, strobe, coupler, mute, cooling fan, prime mover, air compressor, brake squeal, smoke unit, firebox and injector">
    <br>
    <sub>The 16 functions in the built-in Extended set. There are 140 icons to choose from.</sub>
  </p>
- **Consists:** run 2 to 8 locos as one, each facing either way. Build them on the throttle or in the web editor.
- **Turnouts:** tap them by name from your Command Station's list, or throw and close by DCC address.
- **Routes and automations:** start the ones in your Command Station's EX-RAIL file, and stop or resume them all.
- **Track power:** main and programming tracks, separately or together, and joining the two.
- **Loco programming:** read a loco, change its address, speed and options by name, and write only what changed. Single CVs too.
- **Web editor:** set up locos, functions, groups and consists from a phone or computer, and back everything up to one file.

  <p align="center">
    <img src="docs/img/web_locos.webp" width="250" alt="Web editor on a phone: the list of locos with their addresses, names and function sets">
    <img src="docs/img/web_loco.webp" width="250" alt="Web editor on a phone: editing a loco's address, name and functions">
    <img src="docs/img/web_icons.webp" width="250" alt="Web editor on a phone: choosing a function icon">
    <br>
    <sub>The web editor on a phone: your locos, editing one, and choosing an icon.</sub>
  </p>
- **Made for handheld use:** dark and light themes, a screen that dims when idle but never goes fully dark, and a battery
  warning.

## Which board?

Both run the same features; the 3.5" simply has more room.

| | CYD 2.8" | 3.5" |
|---|---|---|
| **Board** | ESP32-2432S028R | [LCDWIKI ESP32-32E 3.5"](https://www.lcdwiki.com/3.5inch_ESP32-32E_Display) |
| **Screen** | 240 × 320 | 320 × 480 |
| **Functions on the Loco tab** | 6 | 8 |
| **Battery reading** | Needs one wire soldered | Built in |
| **Name in PlatformIO** | `esp32-2432S028R` | `ESP32-32E-3_5in-LCD` |

<p align="center">
  <img src="docs/img/screen_loco_cyd.webp" width="240" alt="Loco tab on the CYD, with six function buttons">
  <img src="docs/img/screen_loco.webp" width="320" alt="Loco tab on the 3.5-inch board, with eight function buttons">
  <br>
  <sub>The Loco tab on the CYD (left) and the 3.5" board (right).</sub>
</p>

You also need a DCC-EX Command Station with WiFi, and power: a USB supply, or a LiPo battery with a USB charging board.

**Optional:**
- **HW-040 rotary encoder,** for speed control by feel ([wiring](docs/HARDWARE.md#rotary-encoder)).

There's no finished 3D-printed case for these boards yet. New designs for the 3.5" board are in [`3d/`](3d/), but they're **work in progress**: nobody has printed and assembled one yet.

## Install

### From your browser

**[Open the installer](https://yogihybo.github.io/DCC-EX-CYD/)** in Chrome or Edge on a computer. Choose your board, connect it with
a USB **data** cable and click **Install**. Then [set up the touchscreen and WiFi](#5-set-up-the-touchscreen-and-wifi).

This installs the latest alpha. The files for flashing by hand are under
[Releases](https://github.com/yogihybo/DCC-EX-CYD/releases), but they erase saved locos and settings.

### With PlatformIO

Use this to build the newest code yourself, or to change it. You need a computer with [VS Code](https://code.visualstudio.com/) and its
[PlatformIO extension](https://platformio.org/install/ide?install=vscode), and a USB **data** cable.

### 1. Get this project

Choose **Code › Download ZIP** on this page and unzip it, or clone the repository. Open the folder in VS Code and let
PlatformIO finish setting up. The first time takes several minutes.

### 2. Choose your board

Connect the board by USB. Click the PlatformIO icon in the left-hand bar, then open your board's name under *Project Tasks*.
Use the tasks **inside that section** for the next two steps.

### 3. Upload the firmware

Choose **General › Upload**.

### 4. Upload the website

Choose **Custom › Upload Website FS**. This adds the web editor and the built-in function sets, so don't skip it.

### 5. Set up the touchscreen and WiFi

On the throttle, open the **Set** tab:

1. **Calibrate touch screen**, and follow the prompts.
2. **WiFi setup**: enter your network name and password, then your Command Station's address and port.

| Your setup | Server address | Port |
|---|---|---|
| Command Station on your home WiFi | Its IP address, or its name (such as `dccex`) | `2560` |
| Command Station with its own WiFi network | `192.168.4.1` | `2560` |

The WiFi symbol at the top turns on when you're connected. If a name doesn't work, use the IP address.

### Updating

Install the new version the same way: from your browser with **Erase device** unticked, or by repeating steps 3 and 4. Your locos and settings are stored separately and are kept, but download a
[backup](#back-up-and-restore) first.

## Using it

### Drive a loco

1. On the **Loco** tab, tap **Select loco** and choose by address, name, group or consist, or pick a recent one.
2. Drag the dial, or turn the knob, to set the speed.
3. Tap **FWD** or **REV** to change direction. The train must be stopped first.

- **Several locos:** tap the address to add another, then use the arrows beside it to switch. To drop the current loco, tap the
  address and choose **Release loco**.
- **Taking over a moving loco** doesn't change its speed: the throttle reads it from the Command Station first.

<p align="center">
  <img src="docs/img/screen_select.webp" width="320" alt="Select loco screen: by address, name, group or consist, with recent locos below">
  <img src="docs/img/screen_names.webp" width="320" alt="List of saved locos to choose from by name">
  <img src="docs/img/screen_two_locos.webp" width="320" alt="Loco 4472 at speed 40, with arrows beside the address to switch locos">
  <br>
  <sub>Choosing a loco, picking one by name, and driving with two locos selected.</sub>
</p>

### Stop

| | |
|---|---|
| **Tap STOP** | Emergency-stops the current loco or consist, as soon as you touch the button |
| **Hold STOP** | Emergency-stops every train |

If you've wired the optional knob's push button, turn on **Set › Knob button stops**: press it to stop the current loco, or hold it
to stop every train. Check the [wiring](docs/HARDWARE.md#rotary-encoder) first.

If the connection drops, the Loco tab is covered by **Connection lost** until the throttle reconnects. After 15 seconds it says what's wrong and lets you release the loco; it keeps trying to reconnect.

<p align="center">
  <img src="docs/img/screen_stopped.webp" width="320" alt="Loco tab after STOP: speed 0, marked Stopped">
  <img src="docs/img/screen_offline.webp" width="320" alt="Connection lost warning: your train may still be moving, this throttle can't stop it">
  <br>
  <sub>After pressing STOP, and when the connection is lost.</sub>
</p>

### Use functions

The first functions in a loco's list are on the Loco tab. Tap the **list** button at the bottom left for all of them; a number
on it shows how many others are switched on. To change which come first, reorder them in the web editor.

<p align="center">
  <img src="docs/img/screen_functions.webp" width="320" alt="Functions screen: 16 named buttons with icons, three of them switched on">
  <br>
  <sub>The Functions screen, with three functions on.</sub>
</p>

### Run a consist

Tap the address and choose **By consist**. Tap the blue button beside a saved consist to drive it, or **+ New consist** to build
one. The dial, direction buttons and STOP then control all of its locos together.

<p align="center">
  <img src="docs/img/screen_consist.webp" width="320" alt="Loco tab driving the consist Freight double header: 4472, 1501 and 60">
  <br>
  <sub>Driving a three-loco consist. The lead loco is in blue.</sub>
</p>

### Turnouts and power

- **Acc:** lists the turnouts set up in your Command Station by name. Tap one to throw or close it; thrown ones are amber.
  **Reload list** is at the bottom.
- **Acc › Routes:** tap a route to start it. An automation drives a loco by itself: select the loco on the Loco tab first, then tap
  the automation and confirm.
  - **Stop scripts** pauses every route and automation, and also stops **every** train, including ones you're driving.
  - **Resume** carries on from there. Trains the scripts were driving move off again, so it asks first.
  - STOP on the Loco tab stops the loco but not the script, which may move it again.
- **Acc › By address:** enter a turnout's address (1 to 2044), then **Throw** or **Close**. Its current state is shown if that
  number is also a turnout ID in your Command Station.
- **Pwr:** switch the main and programming tracks. **Join tracks** connects the two so you can drive from the programming track;
  **unjoining cuts the power**.

<p align="center">
  <img src="docs/img/screen_turnouts.webp" width="320" alt="Acc tab: turnouts listed by name, with thrown ones in amber">
  <img src="docs/img/screen_power.webp" width="320" alt="Pwr tab: main and programming tracks both on">
  <br>
  <sub>Turnouts and track power.</sub>
</p>

### Program a loco

1. Put **only that loco** on the programming track.
2. Choose **Set › Loco programming**, then **Read loco**.
3. Tap a setting to change it. Changed settings turn blue.
4. Tap **Write**. Only the changes are written, then they're read back to check.

**Drive** then takes you to the Loco tab, and **Add to this throttle** saves the loco under a name. If you change the address of a
saved loco, the throttle offers to keep its name, functions and groups. Saved consists aren't updated, so edit those yourself.

- **On the main track:** choose the loco you're driving under *Main track* to change its speed settings. They can be written but
  not read back.
- **Single CV:** read or write any CV, as a number or bit by bit, or reset the decoder.

<p align="center">
  <img src="docs/img/screen_cv.webp" width="320" alt="Loco 4472 read from the programming track: address and speed settings, with two changes in blue ready to write">
  <br>
  <sub>Two changes, ready to write.</sub>
</p>

### Set up locos in the web editor

1. **Stop your trains.** This throttle can't drive while the editor is open.
2. On the throttle, choose **Set › Throttle programming**.
3. On a phone or computer on the same network, open the address it shows, or **http://dcc-ex-cyd.local**.
4. Make your changes, press **Save**, then tap the back arrow on the throttle.

<p align="center">
  <img src="docs/img/screen_editing.webp" width="320" alt="Throttle programming screen showing the web addresses to open">
  <br>
  <sub>While the editor is available, the throttle shows the addresses to open.</sub>
</p>

| Tab | What it's for |
|---|---|
| **Locos** | Add locos by address and name, and choose their functions |
| **Functions** | Make sets of functions to share between locos. Copy a built-in set to start from |
| **Groups** | Sort locos into named lists, such as Steam or Diesel |
| **Consists** | Put locos together, lead loco first, each set to Forward or Reverse |
| **Settings** (the gear) | WiFi, Command Station, backup and restore |

For functions that suit only one loco, choose **Just for this loco** in its Functions list.

> [!NOTE]
> There's no password, so anyone on your network can use the editor while Throttle programming is open. Nothing can be read or
> changed while it's closed.

### Back up and restore

In the web editor, open **Settings** and choose **Download**. The file holds your locos, function sets, groups and consists, but
not your WiFi password. **Restore** puts them back.

## If something isn't working

| Problem | Try this |
|---|---|
| Touches land in the wrong place | **Set › Calibrate touch screen** |
| **Not connected** on the Loco tab | Check the WiFi details, use the Command Station's IP address rather than its name, and check the port is `2560` |
| No web page, or built-in functions are missing | Install again from your browser, or repeat [step 4](#4-upload-the-website) |
| The page says **Editing is off** | Open **Set › Throttle programming** on the throttle |
| `dcc-ex-cyd.local` doesn't open | Use the numbered address shown on the throttle |
| The throttle has no WiFi network to join | Turn on **Set › Access point**, then join the network and password shown in **WiFi setup** |
| **Couldn't read the loco** | Check that it's the only loco on the programming track, with clean wheels and track |

## For developers

- **[TECHNICAL.md](TECHNICAL.md):** how the firmware and web editor work, file formats and the web API.
- **[docs/HARDWARE.md](docs/HARDWARE.md):** every pin on both boards, encoder and battery wiring, and touch details.
- **[variant.md](variant.md):** adding another board.
- **[FONTS.md](FONTS.md):** drawing or changing icons.
- **[docs/theming.md](docs/theming.md):** colours and themes.

To try the web editor without a throttle, run `python emulators/throttle_server_emulator.py` and open http://localhost:8000.

## Credits & License

This project is built on **[EX-T3-WiFi](https://github.com/DCC-EX/EX-T3-WiFi)**. Grateful thanks to its authors and the
[DCC-EX](https://dcc-ex.com/) team.

Licensed under the **GNU General Public License v3.0**, like the original project: see [LICENSE.md](LICENSE.md). If you share
a modified version, it must stay under GPL-3.0, keep these credits and make its source code available.

### Third-party libraries & assets
- **[DCC-EX/EX-T3-WiFi](https://github.com/DCC-EX/EX-T3-WiFi)** — original project this is forked from (GPL-3.0).
- **[DCCEXProtocol](https://github.com/DCC-EX/DCCEXProtocol)** — official DCC-EX command-station client library.
- **[LVGL](https://lvgl.io/)** (v9) — embedded graphics library (MIT).
- **LVGL_CYD** by Rop Gonggrijp — CYD board driver layer, vendored and modified for multi-board support (MIT).
- **[XPT2046_Bitbang_Arduino_Library](https://github.com/TheNitek/XPT2046_Bitbang_Arduino_Library)** — software-SPI touch driver used on the CYD.
- **[TFT_eSPI](https://github.com/Bodmer/TFT_eSPI)** — display driver (used directly for the 3.5" board's shared-bus touch).
- **[ArduinoJson](https://arduinojson.org/)**, **[ESPAsyncWebServer](https://github.com/mathieucarbou/ESPAsyncWebServer)**, **[StreamUtils](https://github.com/bblanchon/ArduinoStreamUtils)**, **[AiEsp32RotaryEncoder](https://github.com/igorantolic/ai-esp32-rotary-encoder)**.
- **[Overpass](https://github.com/RedHatOfficial/Overpass)** — the throttle's text font (SIL Open Font License 1.1).
- Icons are original to this project: see [FONTS.md](FONTS.md).
