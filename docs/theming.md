# Theming

The throttle supports **Dark** and **Light** display themes, switchable at runtime from the Settings screen. All colour decisions go through a central palette so changing a token updates every screen that uses it.

---

## Files

| File | Purpose |
|------|---------|
| `src/ui/Theme.h` | `ThemeColor` enum and `tc()` declaration |
| `src/ui/Theme.cpp` | `DARK[]` and `LIGHT[]` palettes; `tc()` implementation |
| `src/ui/LVGL_Layouts.cpp` | `apply_theme()` — wires the LVGL base theme and override callbacks |

---

## How it works

### 1. Palette lookup — `tc()`

```cpp
lv_color_t tc(ThemeColor color);
```

Every UI file calls `tc()` instead of a raw `lv_color_hex()` or `lv_color_make()`. At call time it reads `Settings.theme` and returns the matching colour from the active palette. Because the check is at call time (not construction time), dynamically-rebuilt widgets (WiFi bars, power status dots, direction labels) always pick up the current theme automatically.

### 2. LVGL base theme — `apply_theme()`

`apply_theme()` in `LVGL_Layouts.cpp` is called once at startup and again whenever the user switches theme in Settings.

```cpp
void apply_theme() {
    lv_theme_t* base = lv_theme_default_init(disp,
        tc(TC_ACCENT_FILL),     // primary
        tc(TC_BORDER_STRONG),   // secondary
        is_dark,
        ui_font_default());
    // ...attaches override callback
}
```

This re-initialises LVGL's built-in default theme, which automatically recolours buttons, text areas, checkboxes, sliders, and keyboards.

### 3. Override callbacks

LVGL's default theme has its own tints for containers, text fields, keyboards, pop-up headers and disabled buttons. The override callbacks run for every new widget and call `ui_apply_base_style()` in `Theme.cpp`, which replaces them with palette colours. In the light theme, plain buttons also get their neutral grey here.

---

## Colour tokens

Defined in `src/ui/Theme.h` as the `ThemeColor` enum.

Blue means on or selected, amber means reverse, thrown or joined, green means track power on or success, and red means stop, off, delete or an error. Only STOP is a solid block of colour: other coloured buttons use `set_btn_tone()`, which draws a dark tint with a thin edge and text in the same colour. Back and Close use `make_nav_btn()`, which is grey.

The display is RGB565, so every colour is rounded (red and blue to steps of 8, green to steps of 4). Check that a new grey keeps the same hue after rounding.

| Token | Dark | Light | Used for |
|-------|------|-------|---------|
| `TC_SURFACE` | `#191d21` | `#ffffff` | card / panel background |
| `TC_SURFACE_RAISED` | `#29313a` | `#dee7ef` | button neutral / elevated element bg |
| `TC_SURFACE_DEEP` | `#191d21` | `#ffffff` | tab bar, deeper containers, join button |
| `TC_BORDER` | `#313942` | `#d3dae2` | standard container border |
| `TC_BORDER_STRONG` | `#424d5a` | `#c3ccd6` | button borders, strong dividers |
| `TC_TEXT_PRIMARY` | `#f2f5f8` | `#141a21` | main body text |
| `TC_TEXT_SECONDARY` | `#a3adb8` | `#4b5765` | de-emphasised (icons, sub-labels) |
| `TC_TEXT_HINT` | `#84919e` | `#5b6876` | dim labels, placeholders, status text |
| `TC_TEXT_MUTED` | `#66727f` | `#7c8896` | very dim (chevrons, inactive elements) |
| `TC_ACCENT` | `#7ba2ce` | `#3a6194` | interactive highlight blue |
| `TC_SECTION` | `#84919e` | `#5b6876` | section titles and headings |
| `TC_ICON_ACTIVE` | `#f2f5f8` | `#141a21` | active WiFi bar / CS wave |
| `TC_ICON_INACTIVE` | `#4a5563` | `#b4bec9` | inactive bar / wave |
| `TC_BADGE_BG` | `#293542` | `#dee6f7` | info badge background (blue-tinted) |
| `TC_BADGE_FG` | `#a5c3e6` | `#315584` | info badge foreground |
| `TC_TEAL_BG` | `#293542` | `#dee6f7` | blue-tinted surface (CV shortcuts, write button) |
| `TC_OVERLAY_BG` | `#191d21` | `#ffffff` | msgbox / popup background |
| `TC_OVERLAY_BORDER` | `#424d5a` | `#c3ccd6` | msgbox border |
| `TC_OVERLAY_TEXT` | `#a3adb8` | `#4b5765` | msgbox body text |
| `TC_DANGER` | `#bd3c39` | `#bd3c39` | STOP |
| `TC_GAUGE_BG` | `#101419` | `#eef1f5` | matches container background (face + hub blend into screen) |
| `TC_GAUGE_FACE` | `#101419` | `#eef1f5` | gauge background fill |
| `TC_GAUGE_BORDER` | `#424d5a` | `#c3ccd6` | gauge outer border |
| `TC_GAUGE_RING` | `#29313a` | `#dee7ef` | scale arc ring |
| `TC_GAUGE_TICK_MAJOR` | `#a3adb8` | `#4b5765` | major tick lines |
| `TC_GAUGE_TICK_MINOR` | `#84919e` | `#7c8896` | minor tick lines |
| `TC_GAUGE_LABEL` | `#a3adb8` | `#4b5765` | tick label text |
| `TC_GAUGE_NEEDLE` | `#d6a663` | `#b57529` | needle line |
| `TC_GAUGE_HUB` | `#29313a` | `#ffffff` | centre masking circle |
| `TC_BG` | `#101419` | `#eef1f5` | screen background |
| `TC_ACCENT_FILL` | `#4a75a5` | `#4a75a5` | count badge, slider, switch when on |
| `TC_OK` | `#7bb694` | `#3a7152` | track power on, success |
| `TC_WARN` | `#d6a663` | `#8c5d21` | reverse, thrown, joined |
| `TC_DANGER_TEXT` | `#de928c` | `#9c3431` | red text and icons |
| `TC_DANGER_BG` | `#3a1a1d` | `#fbe3e3` | dark/pale red panel |

---

## Adding a new colour

1. Add a new entry to the `ThemeColor` enum in `Theme.h` (before `TC_COUNT`).
2. Add the hex value to both `DARK[]` and `LIGHT[]` in `Theme.cpp`, at the matching index position.
3. Use `tc(YOUR_TOKEN)` in the UI code.

## Switching theme at runtime

The Settings screen writes to `Settings.theme`, saves, then calls:

```cpp
apply_theme();              // re-initialises LVGL base theme + callbacks
create_main_ui();           // rebuilds the full UI so all tc() calls re-evaluate
```

Widgets that update dynamically (e.g. WiFi signal bars, CS status, power dots, direction labels) call `tc()` inside their update functions, so they automatically reflect the current theme without a rebuild.

## Adding a new palette (third theme)

1. Add a new entry to `SettingsClass::Theme` enum in `Settings.h`.
2. Add a third palette array in `Theme.cpp` (e.g. `HICON[]`).
3. Extend the `tc()` switch to select it.
4. Add a third `lv_theme_t*` pointer and override callback in `LVGL_Layouts.cpp`.
