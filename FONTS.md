# Icons and text

Every icon on the throttle and in the web editor is our own, drawn in code in [`tools/build_icons.py`](tools/build_icons.py). That script generates everything else, so don't edit the generated files:

| File | Used for |
|------|----------|
| `src/fonts/icons_18.c` | Function icons on the device |
| `src/fonts/icons_ui_14.c`, `icons_ui_16.c` | Menu symbols on the device (LVGL's `LV_SYMBOL_` names), falling back to Overpass for text |
| `data/www/icons.woff2` | The function icons in the web editor |
| `data/www/icons.js` | Names and codepoints for the web icon picker |

## Changing or adding an icon

1. Once only: `pip install fonttools brotli skia-pathops pillow`
2. Edit the drawing in `ICONS`, or add a line with the next free codepoint. Icons are drawn on an 18 x 18 grid, where one unit is one pixel on the device, so whole numbers look sharpest.
3. Run `python tools/build_icons.py preview.png` and check the preview: it shows the exact device pixels.
4. Upload both the firmware and the website files.

**Never change or reuse a codepoint.** They are saved in loco and function files. Many match older icon fonts, so that files made with earlier versions still show the right kind of icon.

## Text

The throttle's text is [Overpass](https://github.com/RedHatOfficial/Overpass), a typeface based on American road signs, under the [SIL Open Font License 1.1](https://scripts.sil.org/OFL). [`tools/build_fonts.py`](tools/build_fonts.py) turns it into `src/fonts/overpass_*.c`, with equal-width digits so that a changing speed holds still. It holds plain English letters, digits and symbols only. To add a size or a character:

1. Once only: `pip install fonttools pillow`
2. Download `Overpass[wght].ttf` from [Google Fonts](https://github.com/google/fonts/tree/main/ofl/overpass).
3. Edit `SIZES` or `CHARS`, then run `python tools/build_fonts.py "Overpass[wght].ttf"`. Declare a new size in `src/ui/Theme.h`.
