#include "Theme.h"
#include <Settings.h>

// The display is RGB565, so each colour is rounded (red and blue to steps of 8,
// green to steps of 4). The greys here are picked to keep the same slightly blue
// hue after rounding; a careless value turns visibly green or purple next to the
// others. White on a FILL colour needs about 5:1 contrast.
static const uint32_t DARK[TC_COUNT] = {
    /* TC_SURFACE          */ 0x191d21,
    /* TC_SURFACE_RAISED   */ 0x29313a,
    /* TC_SURFACE_DEEP     */ 0x191d21,
    /* TC_BORDER           */ 0x313942,
    /* TC_BORDER_STRONG    */ 0x424d5a,
    /* TC_TEXT_PRIMARY     */ 0xf2f5f8,
    /* TC_TEXT_SECONDARY   */ 0xa3adb8,
    /* TC_TEXT_HINT        */ 0x84919e,
    /* TC_TEXT_MUTED       */ 0x66727f,
    /* TC_ACCENT           */ 0x7ba2ce,
    /* TC_SECTION          */ 0x84919e,
    /* TC_ICON_ACTIVE      */ 0xf2f5f8,
    /* TC_ICON_INACTIVE    */ 0x4a5563,
    /* TC_BADGE_BG         */ 0x293542,
    /* TC_BADGE_FG         */ 0xa5c3e6,
    /* TC_TEAL_BG          */ 0x293542,
    /* TC_DANGER           */ 0xbd3c39,
    /* TC_GAUGE_BG         */ 0x101419,
    /* TC_GAUGE_FACE       */ 0x101419,
    /* TC_GAUGE_BORDER     */ 0x424d5a,
    /* TC_GAUGE_RING       */ 0x29313a,
    /* TC_GAUGE_TICK_MAJOR */ 0xa3adb8,
    /* TC_GAUGE_TICK_MINOR */ 0x84919e,
    /* TC_GAUGE_LABEL      */ 0xa3adb8,
    /* TC_GAUGE_NEEDLE     */ 0xff9a21,
    /* TC_GAUGE_HUB        */ 0x29313a,
    /* TC_BG               */ 0x101419,
    /* TC_ACCENT_FILL      */ 0x4a75a5,
    /* TC_OK               */ 0x7bb694,
    /* TC_WARN             */ 0xd6a663,
    /* TC_DANGER_TEXT      */ 0xde928c,
    /* TC_DANGER_BG        */ 0x3a1a1d,
    /* TC_LED_ON           */ 0x21d75a,
    /* TC_LED_OFF          */ 0xff453a,
    /* TC_FN_ON            */ 0x2971c5,
};

static const uint32_t LIGHT[TC_COUNT] = {
    /* TC_SURFACE          */ 0xffffff,
    /* TC_SURFACE_RAISED   */ 0xdee7ef,
    /* TC_SURFACE_DEEP     */ 0xffffff,
    /* TC_BORDER           */ 0xd3dae2,
    /* TC_BORDER_STRONG    */ 0xc3ccd6,
    /* TC_TEXT_PRIMARY     */ 0x141a21,
    /* TC_TEXT_SECONDARY   */ 0x4b5765,
    /* TC_TEXT_HINT        */ 0x5b6876,
    /* TC_TEXT_MUTED       */ 0x7c8896,
    /* TC_ACCENT           */ 0x3a6194,
    /* TC_SECTION          */ 0x5b6876,
    /* TC_ICON_ACTIVE      */ 0x141a21,
    /* TC_ICON_INACTIVE    */ 0xb4bec9,
    /* TC_BADGE_BG         */ 0xdee6f7,
    /* TC_BADGE_FG         */ 0x315584,
    /* TC_TEAL_BG          */ 0xdee6f7,
    /* TC_DANGER           */ 0xbd3c39,
    /* TC_GAUGE_BG         */ 0xeef1f5,
    /* TC_GAUGE_FACE       */ 0xeef1f5,
    /* TC_GAUGE_BORDER     */ 0xc3ccd6,
    /* TC_GAUGE_RING       */ 0xdee7ef,
    /* TC_GAUGE_TICK_MAJOR */ 0x4b5765,
    /* TC_GAUGE_TICK_MINOR */ 0x7c8896,
    /* TC_GAUGE_LABEL      */ 0x4b5765,
    /* TC_GAUGE_NEEDLE     */ 0xde6500,
    /* TC_GAUGE_HUB        */ 0xffffff,
    /* TC_BG               */ 0xeef1f5,
    /* TC_ACCENT_FILL      */ 0x4a75a5,
    /* TC_OK               */ 0x3a7152,
    /* TC_WARN             */ 0x8c5d21,
    /* TC_DANGER_TEXT      */ 0x9c3431,
    /* TC_DANGER_BG        */ 0xfbe3e3,
    /* TC_LED_ON           */ 0x108239,
    /* TC_LED_OFF          */ 0xd62821,
    /* TC_FN_ON            */ 0x2971c5,
};

const lv_font_t* ui_font_default() {
    // Menu symbols, then Overpass 15 or 17 for the text
#if defined(TFT_HEIGHT) && TFT_HEIGHT >= 480
    return &icons_ui_16;
#else
    return &icons_ui_14;
#endif
}

lv_color_t tc(ThemeColor color) {
    bool dark = (Settings.theme == SettingsClass::Theme::DARK);
    return lv_color_hex(dark ? DARK[color] : LIGHT[color]);
}

void set_btn_color(lv_obj_t* btn, lv_color_t bg, lv_color_t text) {
    lv_obj_set_style_bg_color(btn, bg, 0);
    lv_obj_set_style_text_color(btn, text, 0);
    lv_obj_set_style_border_width(btn, 0, 0);
}

lv_color_t tc_tint(ThemeColor tone) {
    bool dark = (Settings.theme == SettingsClass::Theme::DARK);
    lv_color_t c = lv_color_mix(tc(tone), tc(TC_SURFACE), dark ? 56 : 36);
    // The display drops the low bits; round to nearest so the tint keeps its hue
    c.red   = LV_MIN(c.red + 4, 255);
    c.green = LV_MIN(c.green + 2, 255);
    c.blue  = LV_MIN(c.blue + 4, 255);
    return c;
}

void set_btn_tone(lv_obj_t* btn, ThemeColor tone) {
    set_btn_color(btn, tc_tint(tone), tc(tone));
    lv_obj_set_style_border_color(btn, tc(tone), 0);
    lv_obj_set_style_border_width(btn, 1, 0);
}

// ─── Shared styles ───────────────────────────────────────────────────────────
static lv_style_t st_base, st_text;
static lv_style_t st_btn, st_btn_pressed, st_btn_checked, st_btn_disabled;
static lv_style_t st_panel, st_field, st_key, st_key_special, st_popup_header, st_track;
static lv_style_t st_any_btn, st_any_btn_disabled;

void ui_styles_refresh() {
    static bool initialised = false;
    if (!initialised) {
        initialised = true;
        for (lv_style_t* s : { &st_base, &st_text, &st_btn, &st_btn_pressed,
                               &st_btn_checked, &st_btn_disabled, &st_panel, &st_field,
                               &st_key, &st_key_special, &st_popup_header, &st_track,
                               &st_any_btn, &st_any_btn_disabled })
            lv_style_init(s);
    }

    lv_style_set_bg_color(&st_base, tc(TC_BG));
    lv_style_set_border_color(&st_base, tc(TC_BORDER));
    lv_style_set_text_color(&st_text, tc(TC_TEXT_PRIMARY));

    lv_style_set_bg_color(&st_btn, tc(TC_SURFACE_RAISED));
    lv_style_set_bg_opa(&st_btn, LV_OPA_COVER);
    lv_style_set_text_color(&st_btn, tc(TC_TEXT_PRIMARY));
    lv_style_set_radius(&st_btn, 10);
    lv_style_set_border_width(&st_btn, 0);
    lv_style_set_shadow_width(&st_btn, 0);
    lv_style_set_pad_all(&st_btn, 0);

    lv_style_set_bg_color(&st_btn_pressed, tc(TC_BORDER_STRONG));
    lv_style_set_border_color(&st_btn_pressed, tc(TC_ACCENT));
    lv_style_set_border_width(&st_btn_pressed, 2);

    // Function buttons that are on: solid, so they stand out on a pale panel too
    lv_style_set_bg_color(&st_btn_checked, tc(TC_FN_ON));
    lv_style_set_text_color(&st_btn_checked, lv_color_white());
    lv_style_set_border_color(&st_btn_checked, tc(TC_ACCENT));
    lv_style_set_border_width(&st_btn_checked, 1);

    lv_style_set_bg_color(&st_btn_disabled, tc(TC_SURFACE));
    lv_style_set_text_color(&st_btn_disabled, tc(TC_ICON_INACTIVE));

    lv_style_set_opa(&st_btn_disabled, LV_OPA_COVER);

    // Every button: no shadow, and faded when disabled (not LVGL's grey tint)
    lv_style_set_shadow_width(&st_any_btn, 0);
    lv_style_set_recolor_opa(&st_any_btn_disabled, LV_OPA_TRANSP);
    lv_style_set_opa(&st_any_btn_disabled, LV_OPA_40);

    // Keyboard keys; the special ones (backspace, OK) are in the checked state
    lv_style_set_bg_color(&st_key, tc(TC_SURFACE_RAISED));
    lv_style_set_text_color(&st_key, tc(TC_TEXT_PRIMARY));
    lv_style_set_bg_color(&st_key_special, tc(TC_BORDER_STRONG));
    lv_style_set_text_color(&st_key_special, tc(TC_TEXT_PRIMARY));

    lv_style_set_bg_color(&st_popup_header, tc(TC_SURFACE_RAISED));
    lv_style_set_bg_color(&st_track, tc(TC_BORDER_STRONG)); // switch, when off

    lv_style_set_bg_color(&st_field, tc(TC_SURFACE));
    lv_style_set_border_color(&st_field, tc(TC_BORDER_STRONG));
    lv_style_set_border_width(&st_field, 1);

    lv_style_set_bg_color(&st_panel, tc(TC_SURFACE));
    lv_style_set_bg_opa(&st_panel, LV_OPA_COVER);
    lv_style_set_radius(&st_panel, 10);
    lv_style_set_border_width(&st_panel, 0);
    lv_style_set_shadow_width(&st_panel, 0);
    lv_style_set_pad_all(&st_panel, 0);
}

void ui_apply_base_style(lv_obj_t* obj) {
    if (lv_obj_check_type(obj, &lv_obj_class)) lv_obj_add_style(obj, &st_base, 0);
    if (lv_obj_check_type(obj, &lv_button_class)) {
        lv_obj_add_style(obj, &st_any_btn, 0);
        lv_obj_add_style(obj, &st_any_btn_disabled, LV_STATE_DISABLED);
    }
    if (lv_obj_check_type(obj, &lv_textarea_class)) lv_obj_add_style(obj, &st_field, 0);
    if (lv_obj_check_type(obj, &lv_switch_class)) lv_obj_add_style(obj, &st_track, 0);
    if (lv_obj_check_type(obj, &lv_msgbox_header_class)) lv_obj_add_style(obj, &st_popup_header, 0);
    if (lv_obj_check_type(obj, &lv_keyboard_class)) {
        lv_obj_add_style(obj, &st_base, 0);
        lv_obj_add_style(obj, &st_key, LV_PART_ITEMS);
        lv_obj_add_style(obj, &st_key_special, (lv_style_selector_t)LV_PART_ITEMS | LV_STATE_CHECKED);
        lv_obj_add_style(obj, &st_key_special, (lv_style_selector_t)LV_PART_ITEMS | LV_STATE_PRESSED);
    }

    // Button labels inherit from their button so state colours reach them.
    lv_obj_t* parent = lv_obj_get_parent(obj);
    bool inButton = parent && lv_obj_check_type(parent, &lv_button_class);
    if (!inButton) lv_obj_add_style(obj, &st_text, 0);
}

lv_obj_t* make_ui_btn(lv_obj_t* parent, const char* text, const lv_font_t* font) {
    lv_obj_t* btn = lv_btn_create(parent);
    lv_obj_add_style(btn, &st_btn, 0);
    lv_obj_add_style(btn, &st_btn_checked, LV_STATE_CHECKED);
    lv_obj_add_style(btn, &st_btn_pressed, LV_STATE_PRESSED);
    lv_obj_add_style(btn, &st_btn_checked, (lv_style_selector_t)LV_STATE_CHECKED | LV_STATE_PRESSED); // a horn being held
    lv_obj_add_style(btn, &st_btn_disabled, LV_STATE_DISABLED);
    lv_obj_t* lbl = lv_label_create(btn);
    lv_obj_set_style_text_align(lbl, LV_TEXT_ALIGN_CENTER, 0);
    if (font) lv_obj_set_style_text_font(lbl, font, 0);
    lv_label_set_text(lbl, text);
    lv_obj_center(lbl);
    return btn;
}

// Shows the key being pressed. A style for the pressed state would do this too, but
// then LVGL redraws every key at each press and release, which makes typing sluggish.
static void draw_pressed_key(lv_event_t* e) {
    lv_obj_t* m = (lv_obj_t*)lv_event_get_current_target(e);
    if (!lv_obj_has_state(m, LV_STATE_PRESSED)) return;
    lv_draw_task_t* task = lv_event_get_draw_task(e);
    const lv_draw_dsc_base_t* base = (const lv_draw_dsc_base_t*)lv_draw_task_get_draw_dsc(task);
    const uint32_t key = lv_buttonmatrix_get_selected_button(m);
    if (base->part != LV_PART_ITEMS || base->id1 != key) return;

    if (lv_draw_fill_dsc_t* fill = lv_draw_task_get_fill_dsc(task)) {
        // Keys that are on keep their colour
        if (!lv_buttonmatrix_has_button_ctrl(m, key, LV_BUTTONMATRIX_CTRL_CHECKED))
            fill->color = tc(TC_BORDER_STRONG);
    } else if (lv_draw_border_dsc_t* border = lv_draw_task_get_border_dsc(task)) {
        border->color = tc(TC_ACCENT);
        border->width = 2;
    }
}

void style_key_matrix(lv_obj_t* m, ThemeColor key) {
    const lv_style_selector_t ITEM     = LV_PART_ITEMS;
    const lv_style_selector_t ITEM_ON       = (lv_style_selector_t)LV_PART_ITEMS | LV_STATE_CHECKED;
    const lv_style_selector_t ITEM_PRESSED  = (lv_style_selector_t)LV_PART_ITEMS | LV_STATE_PRESSED;
    const lv_style_selector_t ITEM_DISABLED = (lv_style_selector_t)LV_PART_ITEMS | LV_STATE_DISABLED;
    lv_obj_set_style_bg_color(m, tc(key), ITEM);
    lv_obj_set_style_text_color(m, tc(TC_TEXT_PRIMARY), ITEM);
    lv_obj_set_style_radius(m, 8, ITEM);
    lv_obj_set_style_border_width(m, 1, ITEM); // unseen until draw_pressed_key() colours it
    lv_obj_set_style_border_color(m, tc(key), ITEM);
    lv_obj_set_style_border_opa(m, LV_OPA_COVER, ITEM);
    lv_obj_set_style_shadow_width(m, 0, ITEM);
    lv_obj_set_style_bg_color(m, tc_tint(TC_ACCENT), ITEM_ON);
    lv_obj_set_style_text_color(m, tc(TC_BADGE_FG), ITEM_ON);
    lv_obj_set_style_border_width(m, 1, ITEM_ON);
    lv_obj_set_style_border_color(m, tc(TC_ACCENT), ITEM_ON);
    lv_obj_remove_style(m, nullptr, ITEM_PRESSED); // the theme's
    lv_obj_add_flag(m, LV_OBJ_FLAG_SEND_DRAW_TASK_EVENTS);
    lv_obj_add_event_cb(m, draw_pressed_key, LV_EVENT_DRAW_TASK_ADDED, nullptr);
    lv_obj_set_style_bg_color(m, tc(TC_SURFACE), ITEM_DISABLED);
    lv_obj_set_style_border_color(m, tc(TC_SURFACE), ITEM_DISABLED);
    lv_obj_set_style_text_color(m, tc(TC_ICON_INACTIVE), ITEM_DISABLED);
    lv_obj_set_style_recolor_opa(m, LV_OPA_TRANSP, ITEM_DISABLED);
}

void allow_press_grow(lv_obj_t* container) {
    lv_obj_add_flag(container, LV_OBJ_FLAG_OVERFLOW_VISIBLE);
    // Children may only overflow into the space the container itself draws in
    lv_obj_add_event_cb(container, [](lv_event_t* e) {
        lv_event_set_ext_draw_size(e, PRESS_GROW);
    }, LV_EVENT_REFR_EXT_DRAW_SIZE, nullptr);
    lv_obj_refresh_ext_draw_size(container);
}

lv_obj_t* make_ui_panel(lv_obj_t* parent) {
    lv_obj_t* panel = lv_obj_create(parent);
    lv_obj_add_style(panel, &st_panel, 0);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
    return panel;
}
