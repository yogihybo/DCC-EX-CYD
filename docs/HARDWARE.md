# Hardware

Pins and wiring for both supported boards. The values come from [`platformio.ini`](../platformio.ini), where each board has its
own section. To add another board, see [variant.md](../variant.md).

- [Rotary encoder](#rotary-encoder)
- [Battery reading](#battery-reading)
- [Board differences](#board-differences)
- [CYD 2.8" pins](#cyd-28-pins)
- [3.5" pins](#35-pins)
- [Touch and the SD card](#touch-and-the-sd-card)

## Rotary encoder

An HW-040 encoder is optional: everything can be done by touch.

| HW-040 pin | CYD 2.8" | 3.5" | |
|---|---|---|---|
| CLK | GPIO 22 | GPIO 32 | |
| DT | GPIO 27 | GPIO 25 | |
| SW (push button) | GPIO 35 | GPIO 23 | Optional: stops trains. See below |
| + | 3.3V | 3.3V | Not 5V: the ESP32's pins are 3.3V only |
| GND | GND | GND | |

- **CYD:** GPIO 22 and 27 are on connector CN1, and GPIO 35 is on P3.
- **3.5":** GPIO 23 is also the SD card's data line. Leave SW unconnected if you use an SD card.

**Push button:** off until you turn on **Set › Knob button stops**, because an unwired pin could stop trains by itself. A press then
stops the current loco, and holding it stops every train. **Knob hold: stop all** sets how long to hold.

- **CYD:** GPIO 35 has no pull-up of its own, so fit a **10k resistor from SW to 3.3V**. Many HW-040 boards leave this one out.
- **3.5":** no resistor is needed. The button is ignored while an SD card is in use.

If the knob works backwards, swap CLK and DT.

## Battery reading

The status bar shows the battery voltage. Below 3.6 V it warns you and dims the screen.

- **CYD:** read by the touch chip (XPT2046). Solder a wire from the JP3 pad (battery voltage) to pin 7 (VBAT) of that chip.
- **3.5":** read on GPIO 34 through a divider already on the board. No wiring needed.

## Board differences

| | CYD (ESP32-2432S028R) | ESP32-32E 3.5" |
|---|---|---|
| Display driver | ILI9341 or ST7789 (detected at startup) | ST7796 |
| Resolution | 240 × 320 | 320 × 480 |
| Touch | XPT2046 on its own pins, driven in software | XPT2046 on the display's SPI bus, through TFT_eSPI |
| Battery | XPT2046 pin 7 | GPIO 34, 1:1 divider |
| PSRAM | None | None |
| RGB LED | GPIO 4 / 16 / 17 | Red only, GPIO 22 |
| Functions on the Loco tab | 6 | 8 |

The Loco tab has its own measurements for each board (`LAYOUT` in `LocoUI.h`). Other screens are drawn for the CYD and scaled up
with `us()` (height) and `usw()` (width) from `Theme.h`.

## CYD 2.8" pins

| Function | GPIO | Notes |
|---|---|---|
| LCD MISO | 12 | Display SPI MISO |
| LCD MOSI | 13 | Display SPI MOSI |
| LCD SCLK | 14 | Display SPI clock |
| LCD CS | 15 | Display chip select |
| LCD DC | 2 | Display data/command select |
| LCD RST | -1 | Not connected |
| Backlight | 21 | PWM backlight control (resistive CYD variant) |
| Touch MISO | 39 | XPT2046 Bit-bang SPI |
| Touch MOSI | 32 | XPT2046 Bit-bang SPI |
| Touch CLK | 25 | XPT2046 Bit-bang SPI |
| Touch CS | 33 | XPT2046 chip select |
| Touch IRQ | 36 | XPT2046 interrupt |
| Red LED | 4 | RGB LED |
| Green LED | 16 | RGB LED |
| Blue LED | 17 | RGB LED |
| SD MISO | 19 | Hardware VSPI [SD card slot] |
| SD MOSI | 23 | Hardware VSPI [SD card slot] |
| SD CLK | 18 | Hardware VSPI [SD card slot] |
| SD CS | 5 | SD chip select [SD card slot] |
| LDR | 34 | Light dependent resistor (unused) |
| XPT2046 VBAT | pin 7 | Battery voltage read via XPT2046 internal ADC channel (÷4 attenuator, 2.5V ref); solder a wire from the JP3 pad (battery voltage source) directly to pin 7 on the XPT2046 IC |

## 3.5" pins

| Function | GPIO | Notes |
|---|---|---|
| LCD MISO | 12 | Display SPI MISO (shared with touch) |
| LCD MOSI | 13 | Display SPI MOSI (shared with touch) |
| LCD SCLK | 14 | Display SPI clock (shared with touch) |
| LCD CS | 15 | Display chip select |
| LCD DC | 2 | Display data/command select |
| LCD RST | -1 | Not connected |
| Backlight | 27 | PWM backlight (active HIGH) |
| Touch CS | 33 | XPT2046 chip select |
| Touch IRQ | 36 | XPT2046 interrupt (input-only pad) |
| Red LED | 22 | RGB LED red channel |
| Battery ADC | 34 | Battery voltage via on-board 1:1 (100k/100k) divider; read with `analogReadMilliVolts` ×2 |
| SD MISO / MOSI / CLK / CS | 19 / 23 / 18 / 5 | Hardware VSPI [SD card slot] |

> **Note**: GPIO 34–39 are input-only pads with no internal pull resistors, so they are used only for the touch IRQ and battery ADC. Display resolution, driver, backlight polarity, RGB order, touch pins, encoder pins, and battery pin are all set as build flags in the `[env:ESP32-32E-3_5in-LCD]` section of `platformio.ini`.

## Touch and the SD card

> This section applies to the **CYD (ESP32-2432S028R)**. On the **ESP32-32E 3.5" LCD** the XPT2046 touch controller shares the LCD SPI bus directly and is driven through TFT_eSPI's built-in XPT2046 support (hardware SPI with CS switching) — the bit-bang workaround below is compiled out for that board via the `ST7796_DRIVER` flag. Reading touch through TFT_eSPI's `getTouchRaw()`/`getTouchRawZ()` avoids reconfiguring the shared bus pins as GPIO, which would otherwise corrupt the display.

The ESP32 Cheap Yellow Display (CYD) features a notorious hardware conflict: **The SD Card reader and the Resistive Touch Screen are intended to share the same VSPI hardware controller, but are wired to completely different pins.**
- **Touch Pins**: `CLK=25`, `MISO=39`, `MOSI=32`, `CS=33`, `IRQ=36`
- **SD Card Pins**: `CLK=18`, `MISO=19`, `MOSI=23`, `CS=5`

Standard hardware SPI libraries (`SPI.begin()`) cannot easily multiplex between two radically different pin configurations on the fly without triggering core panics or severely degrading performance.

### The bit-bang workaround
To resolve this, this project bypasses the default hardware touch drivers included in `LVGL_CYD`. Instead, the touch screen is driven via a custom **Software SPI (Bit-Bang)** implementation based on [TheNitek/XPT2046_Bitbang_Arduino_Library](https://github.com/TheNitek/XPT2046_Bitbang_Arduino_Library). 
1. **Touch Screen**: Handled entirely in software via standard `digitalRead`/`digitalWrite` pulses. This frees up the hardware VSPI bus completely.
2. **SD Card**: The SD Card reader is granted exclusive access to the hardware VSPI bus (`SD.begin(5, SPI...)`), allowing for high-speed file transfers, formatting, and directory parsing.
3. **Calibration**: Touch calibration coordinates are managed programmatically via the `Settings` menu and scaled dynamically, maintaining native LVGL rotation support.
