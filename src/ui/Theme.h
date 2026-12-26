#pragma once
#include <lvgl.h>

enum ThemeColor {
    // Surfaces
    TC_SURFACE,          // card / panel background
    TC_SURFACE_RAISED,   // button neutral / elevated element bg
    TC_SURFACE_DEEP,     // tab bar, deeper containers, join button
    TC_BTN_EDGE,         // thin outline of a grey button; still shows when the fill washes out

    // Borders
    TC_BORDER,           // standard container border
    TC_BORDER_STRONG,    // button borders, strong dividers

    // Text
    TC_TEXT_PRIMARY,     // main body text
    TC_TEXT_SECONDARY,   // de-emphasised (icons, sub-labels)
    TC_TEXT_HINT,        // dim labels, placeholders, status text
    TC_TEXT_MUTED,       // very dim (chevrons, inactive elements)

    // Accents
    TC_ACCENT,           // interactive highlight blue
    TC_SECTION,          // section titles and headings

    // Status indicators (dynamic, called at runtime)
    TC_ICON_ACTIVE,      // active WiFi bar / CS wave
    TC_ICON_INACTIVE,    // inactive bar / wave

    // Badges
    TC_BADGE_BG,         // info badge background (blue-tinted)
    TC_BADGE_FG,         // info badge foreground
    TC_TEAL_BG,          // blue-tinted surface (CV shortcuts, write button)

    // Danger / destructive actions
    TC_DANGER,           // STOP

    // Speed gauge (lv_scale dial)
    TC_GAUGE_BG,          // matches container background (face + hub blend into screen)
    TC_GAUGE_FACE,       // gauge background fill
    TC_GAUGE_BORDER,     // gauge outer border
    TC_GAUGE_RING,       // scale arc ring
    TC_GAUGE_TICK_MAJOR, // major tick lines
    TC_GAUGE_TICK_MINOR, // minor tick lines
    TC_GAUGE_LABEL,      // tick label text
    TC_GAUGE_NEEDLE,     // needle line
    TC_GAUGE_HUB,        // centre masking circle

    // ACCENT_FILL sits behind white text; the others are for lines, arcs and text.
    TC_BG,               // screen background
    TC_ACCENT_FILL,      // count badge, slider, switch when on
    TC_OK,               // track power on, success
    TC_WARN,             // reverse, thrown, joined
    TC_DANGER_TEXT,      // red text and icons
    TC_DANGER_BG,        // dark/pale red panel
    TC_LED_ON,          // status lights: brighter than the text colours
    TC_LED_OFF,
    TC_FN_ON,           // function button that is on; its icon is white

    TC_COUNT
};

// ─── UI scale ────────────────────────────────────────────────────────────────
// Hardcoded pixel dimensions are authored against the 2.8" CYD (240x320).
// Larger panels scale those values up proportionally so controls keep the same
// apparent size relative to the screen. Both factors are derived from the
// board's own TFT_WIDTH/TFT_HEIGHT vs the CYD reference, so a new board variant
// scales automatically with no extra #ifdefs.
//
//   us(px)  — height-ratio scale (e.g. 480/320 = 1.5x on the 3.5"). Default for
//             most dimensions; ties vertical layout to the taller screen.
//   usw(px) — width-ratio scale  (e.g. 320/240 = 1.33x on the 3.5"). For controls
//             that must hold the same proportion of screen WIDTH across boards
//             (e.g. the bottom control row: stop / page / direction).
//
// On the CYD both are exactly 1.0x, so that build is unaffected.
#define UI_REF_WIDTH  240
#define UI_REF_HEIGHT 320
static inline int us(int px)  { return px * TFT_HEIGHT / UI_REF_HEIGHT; }
static inline int usw(int px) { return px * TFT_WIDTH  / UI_REF_WIDTH; }

// Returns the default body font for the current board (scaled up on larger panels).
const lv_font_t* ui_font_default();

// Our own icons (tools/build_icons.py). The ui ones hold the LV_SYMBOL_ icons and
// fall back to Overpass for text, which is 1 px larger than its icons.
LV_FONT_DECLARE(icons_18);
LV_FONT_DECLARE(icons_ui_14);
LV_FONT_DECLARE(icons_ui_16);

// Text (tools/build_fonts.py)
LV_FONT_DECLARE(overpass_11);
LV_FONT_DECLARE(overpass_13);
LV_FONT_DECLARE(overpass_15);
LV_FONT_DECLARE(overpass_17);
LV_FONT_DECLARE(overpass_29);

// Returns the lv_color_t for the given token under the current theme.
lv_color_t tc(ThemeColor color);

void set_btn_color(lv_obj_t* btn, lv_color_t bg, lv_color_t text);
// A button that is on or coloured: dark tint, thin edge and text in the same
// colour. Solid colour is kept for STOP. tone: TC_ACCENT, TC_OK, TC_WARN, TC_DANGER_TEXT.
void set_btn_tone(lv_obj_t* btn, ThemeColor tone);
lv_color_t tc_tint(ThemeColor tone);

// ─── Shared styles ───────────────────────────────────────────────────────────
// These use shared lv_style_t objects instead of per-widget local styles, which
// each cost heap. Call ui_styles_refresh() whenever the theme changes.
void ui_styles_refresh();
// Flat rounded button with pressed / checked (accent) / disabled looks.
lv_obj_t* make_ui_btn(lv_obj_t* parent, const char* text, const lv_font_t* font);
// Colours of a button matrix drawn like our buttons: checked = on (blue tint).
void style_key_matrix(lv_obj_t* matrix, ThemeColor key);
// Rounded surface panel: no border, padding, shadow or scrolling.
lv_obj_t* make_ui_panel(lv_obj_t* parent);

// A pressed button grows this much on each side. Whatever holds buttons needs that
// much space around them, or their frame is cut off.
static constexpr int PRESS_GROW = 2;
// For a container that fits its buttons exactly: lets them grow past its edge.
void allow_press_grow(lv_obj_t* container);
// Background / text style for plain containers, applied by the theme callback.
void ui_apply_base_style(lv_obj_t* obj);
