# Compact wheel case: work in progress

> [!WARNING]
> **This is an unfinished design. Nobody has printed or assembled it yet.** The fit has only been checked on a computer, so parts may not fit. Expect changes, and don't buy parts for it yet.
>
> **The wheel doesn't work with the current firmware.** Support for it hasn't been written.

A one-handed case, 147.5 mm long, designed around:

- the 3.5" board (ESP32-32E). It doesn't fit the 2.8" CYD
- an [Adafruit 6310](https://www.adafruit.com/product/6310) wheel with buttons
- a 103450 LiPo battery (3.7 V, 2000 mAh)

## Files

| File | What it is |
|---|---|
| `Compact wheel case front.stl`, `back.stl`, `cover.stl` | The three parts to print. The cover is for the battery |
| `Compact wheel case.step`, `.3dm` | The same design for editing in CAD |
| `case_wheel_compact.py` | Builds the case in Rhino 8 |
| `compact wheel case report.txt` | Sizes, and the results of the computer checks |
