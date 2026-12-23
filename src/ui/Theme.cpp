#include "Theme.h"
#include <Settings.h>

static const uint32_t DARK[TC_COUNT] = {
    /* TC_SURFACE          */ 0x1a1f26,
    /* TC_SURFACE_RAISED   */ 0x262d37,
    /* TC_SURFACE_DEEP     */ 0x1a1f26,
    /* TC_BORDER           */ 0x2a323c,
    /* TC_BORDER_STRONG    */ 0x36404c,
    /* TC_TEXT_PRIMARY     */ 0xf2f5f8,
    /* TC_TEXT_SECONDARY   */ 0xa3adb8,
    /* TC_TEXT_HINT        */ 0x84919e,
    /* TC_TEXT_MUTED       */ 0x66727f,
    /* TC_ACCENT           */ 0x4c95ff,
    /* TC_SECTION          */ 0x84919e,
    /* TC_ICON_ACTIVE      */ 0xf2f5f8,
    /* TC_ICON_INACTIVE    */ 0x4a5561,
    /* TC_BADGE_BG         */ 0x1a2c3e,
    /* TC_BADGE_FG         */ 0x7db1ff,
    /* TC_TEAL_BG          */ 0x1a2c3e,
    /* TC_OVERLAY_BG       */ 0x1a1f26,
    /* TC_OVERLAY_BORDER   */ 0x36404c,
    /* TC_OVERLAY_TEXT     */ 0xa3adb8,
    /* TC_DANGER           */ 0xcf3434,
    /* TC_GAUGE_BG         */ 0x0f1216,
    /* TC_GAUGE_FACE       */ 0x0f1216,
    /* TC_GAUGE_BORDER     */ 0x36404c,
    /* TC_GAUGE_RING       */ 0x262d37,
    /* TC_GAUGE_TICK_MAJOR */ 0xa3adb8,
    /* TC_GAUGE_TICK_MINOR */ 0x84919e,
    /* TC_GAUGE_LABEL      */ 0xa3adb8,
    /* TC_GAUGE_NEEDLE     */ 0xf5a623,
    /* TC_GAUGE_HUB        */ 0x262d37,
    /* TC_BG               */ 0x0f1216,
    /* TC_ACCENT_FILL      */ 0x2563eb,
    /* TC_OK               */ 0x46c078,
    /* TC_OK_FILL          */ 0x1b8246,
    /* TC_WARN             */ 0xf5a623,
    /* TC_WARN_TEXT        */ 0x1b1300,
    /* TC_DANGER_TEXT      */ 0xff8080,
    /* TC_DANGER_BG        */ 0x3a1a1d,
};

static const uint32_t LIGHT[TC_COUNT] = {
    /* TC_SURFACE          */ 0xffffff,
    /* TC_SURFACE_RAISED   */ 0xdce2ea,
    /* TC_SURFACE_DEEP     */ 0xffffff,
    /* TC_BORDER           */ 0xd3dae2,
    /* TC_BORDER_STRONG    */ 0xc3ccd6,
    /* TC_TEXT_PRIMARY     */ 0x141a21,
    /* TC_TEXT_SECONDARY   */ 0x4b5765,
    /* TC_TEXT_HINT        */ 0x5b6876,
    /* TC_TEXT_MUTED       */ 0x7c8896,
    /* TC_ACCENT           */ 0x2563eb,
    /* TC_SECTION          */ 0x5b6876,
    /* TC_ICON_ACTIVE      */ 0x141a21,
    /* TC_ICON_INACTIVE    */ 0xb4bec9,
    /* TC_BADGE_BG         */ 0xdfe9fc,
    /* TC_BADGE_FG         */ 0x1d4fc0,
    /* TC_TEAL_BG          */ 0xdfe9fc,
    /* TC_OVERLAY_BG       */ 0xffffff,
    /* TC_OVERLAY_BORDER   */ 0xc3ccd6,
    /* TC_OVERLAY_TEXT     */ 0x4b5765,
    /* TC_DANGER           */ 0xcf3434,
    /* TC_GAUGE_BG         */ 0xeef1f5,
    /* TC_GAUGE_FACE       */ 0xeef1f5,
    /* TC_GAUGE_BORDER     */ 0xc3ccd6,
    /* TC_GAUGE_RING       */ 0xdce2ea,
    /* TC_GAUGE_TICK_MAJOR */ 0x4b5765,
    /* TC_GAUGE_TICK_MINOR */ 0x7c8896,
    /* TC_GAUGE_LABEL      */ 0x4b5765,
    /* TC_GAUGE_NEEDLE     */ 0xd97706,
    /* TC_GAUGE_HUB        */ 0xffffff,
    /* TC_BG               */ 0xeef1f5,
    /* TC_ACCENT_FILL      */ 0x2563eb,
    /* TC_OK               */ 0x1b8246,
    /* TC_OK_FILL          */ 0x1b8246,
    /* TC_WARN             */ 0xf5a623,
    /* TC_WARN_TEXT        */ 0x1b1300,
    /* TC_DANGER_TEXT      */ 0xb32222,
    /* TC_DANGER_BG        */ 0xfbe3e3,
};

const lv_font_t* ui_font_default() {
    // Body font per board. Flash is near full, so reuse already-enabled sizes
    // (montserrat 14/16) rather than adding new ones. 3.5" gets the larger face.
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

lv_obj_t* make_danger_btn(lv_obj_t* parent, const char* label) {
    lv_obj_t* btn = lv_btn_create(parent);
    lv_obj_set_style_bg_color(btn, tc(TC_DANGER), 0);
    lv_obj_set_style_shadow_width(btn, 0, 0);
    lv_obj_t* lbl = lv_label_create(btn);
    lv_label_set_text(lbl, label);
    lv_obj_set_style_text_color(lbl, lv_color_hex(0xffffff), 0);
    lv_obj_center(lbl);
    return btn;
}

// ─── Shared styles ───────────────────────────────────────────────────────────
static lv_style_t st_base, st_text;
static lv_style_t st_btn, st_btn_pressed, st_btn_checked, st_btn_disabled;
static lv_style_t st_panel;

void ui_styles_refresh() {
    static bool initialised = false;
    if (!initialised) {
        initialised = true;
        for (lv_style_t* s : { &st_base, &st_text, &st_btn, &st_btn_pressed,
                               &st_btn_checked, &st_btn_disabled, &st_panel })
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

    lv_style_set_bg_color(&st_btn_checked, tc(TC_ACCENT_FILL));
    lv_style_set_text_color(&st_btn_checked, lv_color_white());

    lv_style_set_bg_color(&st_btn_disabled, tc(TC_SURFACE));
    lv_style_set_text_color(&st_btn_disabled, tc(TC_ICON_INACTIVE));

    lv_style_set_bg_color(&st_panel, tc(TC_SURFACE));
    lv_style_set_bg_opa(&st_panel, LV_OPA_COVER);
    lv_style_set_radius(&st_panel, 10);
    lv_style_set_border_width(&st_panel, 0);
    lv_style_set_shadow_width(&st_panel, 0);
    lv_style_set_pad_all(&st_panel, 0);
}

void ui_apply_base_style(lv_obj_t* obj) {
    if (lv_obj_check_type(obj, &lv_obj_class)) lv_obj_add_style(obj, &st_base, 0);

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
    lv_obj_add_style(btn, &st_btn_disabled, LV_STATE_DISABLED);
    lv_obj_t* lbl = lv_label_create(btn);
    lv_obj_set_style_text_align(lbl, LV_TEXT_ALIGN_CENTER, 0);
    if (font) lv_obj_set_style_text_font(lbl, font, 0);
    lv_label_set_text(lbl, text);
    lv_obj_center(lbl);
    return btn;
}

lv_obj_t* make_ui_panel(lv_obj_t* parent) {
    lv_obj_t* panel = lv_obj_create(parent);
    lv_obj_add_style(panel, &st_panel, 0);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
    return panel;
}
