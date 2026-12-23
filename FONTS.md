# Icons

Every icon on the throttle and in the web editor is our own, drawn in code in [`tools/build_icons.py`](tools/build_icons.py). That script generates everything else, so don't edit the generated files:

| File | Used for |
|------|----------|
| `src/fonts/icons_18.c` | Function icons on the device |
| `src/fonts/icons_ui_14.c`, `icons_ui_16.c` | Menu symbols on the device (LVGL's `LV_SYMBOL_` names), falling back to Montserrat for text |
| `data/www/icons.woff2` | The function icons in the web editor |
| `data/www/icons.js` | Names and codepoints for the web icon picker |

## Changing or adding an icon

1. Once only: `pip install fonttools brotli skia-pathops pillow`
2. Edit the drawing in `ICONS`, or add a line with the next free codepoint. Icons are drawn on an 18 x 18 grid, where one unit is one pixel on the device, so whole numbers look sharpest.
3. Run `python tools/build_icons.py preview.png` and check the preview: it shows the exact device pixels.
4. Upload both the firmware and the website files.

**Never change or reuse a codepoint.** They are saved in loco and function files. Many match older icon fonts, so that files made with earlier versions still show the right kind of icon.
