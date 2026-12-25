#include "LVGL_Layouts.h"
#include "Theme.h"


SemaphoreHandle_t lvgl_mutex = NULL;

lv_obj_t* header_bar;
lv_obj_t* main_tabview;

lv_obj_t* loco_tab;
lv_obj_t* acc_tab;
lv_obj_t* pwr_tab;
lv_obj_t* set_tab;

static lv_obj_t* wifi_label;
static lv_obj_t* cs_wave;
static lv_obj_t* power_label;
static lv_obj_t* voltage_label;
static lv_obj_t* loco_label;

// DCC square-wave icon drawn as a single lv_line polyline.
// 4 pulses across 22px with a 2px horizontal lead-in and trail so the line
// starts and ends with a visible horizontal segment rather than a vertical edge.
static lv_obj_t* make_dcc_waveform(lv_obj_t* parent) {
    lv_obj_t* cont = lv_obj_create(parent);
    lv_obj_set_size(cont, 22, 18);
    lv_obj_set_style_pad_all(cont, 0, 0);
    lv_obj_set_style_border_width(cont, 0, 0);
    lv_obj_set_style_bg_opa(cont, 0, 0);
    lv_obj_clear_flag(cont, LV_OBJ_FLAG_SCROLLABLE);

    // 2px low lead → 4 pulses (4px high + 4px low each) → 2px high trail = 22px total
    static const lv_point_precise_t pts[] = {
        { 0, 14}, { 2, 14}, { 2,  4}, { 6,  4}, { 6, 14},
        {10, 14}, {10,  4}, {14,  4}, {14, 14},
        {18, 14}, {18,  4}, {22,  4},
    };
    lv_obj_t* line = lv_line_create(cont);
    lv_line_set_points(line, pts, sizeof(pts) / sizeof(pts[0]));
    lv_obj_set_style_line_width(line, 2, 0);
    lv_obj_set_style_line_color(line, tc(TC_ICON_INACTIVE), 0);
    lv_obj_set_pos(line, 0, 0);
    return cont;
}

#include <Settings.h>

// Custom theme overrides — strip the blue tint from LVGL's default palette
// and enforce a clean neutral colour hierarchy. Runs AFTER the base theme
// so only bg/border on plain containers are affected.
static lv_theme_t* custom_dark_theme  = nullptr;
static lv_theme_t* custom_light_theme = nullptr;

static void override_cb(lv_theme_t* th, lv_obj_t* obj) {
    LV_UNUSED(th);
    ui_apply_base_style(obj);
}

static void light_override_cb(lv_theme_t* th, lv_obj_t* obj) {
    override_cb(th, obj);
    // Buttons: neutralise all states so the LVGL secondary colour (red tint)
    // never bleeds through. Later styles override these.
    if (lv_obj_check_type(obj, &lv_button_class)) {
        static lv_style_t st, stPressed;
        static bool ready = false;
        if (!ready) {
            ready = true;
            lv_style_init(&st);
            lv_style_set_bg_color(&st, tc(TC_SURFACE_RAISED));
            lv_style_init(&stPressed);
            lv_style_set_bg_color(&stPressed, tc(TC_BORDER_STRONG));
        }
        lv_obj_add_style(obj, &st, 0);
        lv_obj_add_style(obj, &stPressed, LV_STATE_PRESSED);
    }
}

void apply_theme() {
    bool is_dark = (Settings.theme == SettingsClass::Theme::DARK);
    ui_styles_refresh();
    lv_disp_t* disp = lv_disp_get_default();
    lv_theme_t* base = lv_theme_default_init(disp,
        tc(TC_ACCENT_FILL),
        tc(TC_BORDER_STRONG),
        is_dark,
        ui_font_default());
    // Pop-ups live on the top layer, which themes don't style. Same size as LVGL's default.
    lv_obj_set_style_text_font(lv_layer_top(), &icons_ui_14, 0);

    if (is_dark) {
        if (!custom_dark_theme) custom_dark_theme = lv_theme_create();
        lv_theme_set_parent(custom_dark_theme, base);
        lv_theme_set_apply_cb(custom_dark_theme, override_cb);
        lv_disp_set_theme(disp, custom_dark_theme);
    } else {
        if (!custom_light_theme) custom_light_theme = lv_theme_create();
        lv_theme_set_parent(custom_light_theme, base);
        lv_theme_set_apply_cb(custom_light_theme, light_override_cb);
        lv_disp_set_theme(disp, custom_light_theme);
    }
}

// What the left of the status bar shows. On the Loco tab the address and speed
// are already on screen, so it gives the loco count; elsewhere it shows what the
// current loco is doing.
static struct { int count = 0; uint16_t address = 0; int speed = 0; bool forward = true; } header_loco;

static int open_screens = 0;

static void render_header_loco() {
    if (!loco_label) return;
    bool onLocoTab = open_screens == 0 && (!main_tabview || lv_tabview_get_tab_act(main_tabview) == 0);
    char text[32];
    if (header_loco.address == 0)
        snprintf(text, sizeof(text), "No loco");
    else if (onLocoTab)
        snprintf(text, sizeof(text), header_loco.count == 1 ? "%d loco" : "%d locos", header_loco.count);
    else if (header_loco.speed == 0)
        snprintf(text, sizeof(text), "%d  Stopped", header_loco.address);
    else
        snprintf(text, sizeof(text), "%d  %s %d", header_loco.address,
                 header_loco.forward ? "Fwd" : "Rev", header_loco.speed);
    if (strcmp(text, lv_label_get_text(loco_label)) != 0) lv_label_set_text(loco_label, text);
}

// Creates the header bar and all status widgets. Safe to call multiple times.
static void create_header_bar() {
    // Fixed 30px on every board (not scaled) so the icons stay pixel-sharp.
    header_bar = lv_obj_create(lv_scr_act());
    lv_obj_set_size(header_bar, LV_PCT(100), 30);
    lv_obj_set_style_pad_all(header_bar, 0, 0);
    lv_obj_set_style_pad_hor(header_bar, 10, 0);
    lv_obj_set_style_pad_column(header_bar, 10, 0);
    lv_obj_set_style_border_width(header_bar, 0, 0);
    lv_obj_set_style_radius(header_bar, 0, 0);
    lv_obj_set_flex_flow(header_bar, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(header_bar, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_clear_flag(header_bar, LV_OBJ_FLAG_SCROLLABLE);

    auto make_label = [](const char* text, const lv_font_t* font, ThemeColor color) {
        lv_obj_t* lbl = lv_label_create(header_bar);
        lv_obj_set_style_text_font(lbl, font, 0);
        lv_obj_set_style_text_color(lbl, tc(color), 0);
        lv_label_set_text(lbl, text);
        return lbl;
    };

    loco_label = make_label("", &overpass_13, TC_TEXT_SECONDARY);
    lv_obj_set_flex_grow(loco_label, 1);
    lv_label_set_long_mode(loco_label, LV_LABEL_LONG_CLIP);
    render_header_loco();

    cs_wave       = lv_obj_get_child(make_dcc_waveform(header_bar), 0);
    wifi_label    = make_label(LV_SYMBOL_WIFI, &icons_ui_16, TC_ICON_INACTIVE);
    voltage_label = make_label("--", &overpass_13, TC_TEXT_SECONDARY);
    power_label   = make_label(LV_SYMBOL_BATTERY_FULL, &icons_18, TC_TEXT_PRIMARY);
}

// Destroys and recreates the header bar so it picks up the current theme.
void rebuild_header_bar() {
    if (header_bar) {
        lv_obj_del(header_bar);
        header_bar  = nullptr;
        power_label   = nullptr;
        voltage_label = nullptr;
        loco_label    = nullptr;
        wifi_label    = nullptr;
        cs_wave = nullptr;
    }
    create_header_bar();
}

// Called once at boot – creates the mutex and builds the header bar.
// CYD rear RGB LED — active LOW, all off by default
// Boards can override these from platformio.ini (the 3.5" has red on IO22).
#ifndef LED_R
#define LED_R 4
#endif
#ifndef LED_G
#define LED_G 16
#endif
#ifndef LED_B
#define LED_B 17
#endif

static void init_rear_led() {
    pinMode(LED_R, OUTPUT); digitalWrite(LED_R, HIGH);
    pinMode(LED_G, OUTPUT); digitalWrite(LED_G, HIGH);
    pinMode(LED_B, OUTPUT); digitalWrite(LED_B, HIGH);
}

void setup_lvgl_layouts() {
    init_rear_led();
    lvgl_mutex = xSemaphoreCreateMutex();

    lv_obj_t* scr = lv_scr_act();
    lv_obj_set_flex_flow(scr, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(scr, 0, 0);
    lv_obj_set_style_pad_row(scr, 0, 0);
    lv_obj_set_style_pad_column(scr, 0, 0);

    create_header_bar();
}

// Creates (or recreates) the main tabview and its four tabs.
// Safe to call multiple times – each call builds a fresh tabview on lv_scr_act().
void create_main_ui() {
    lv_obj_t* scr = lv_scr_act();

    // Main Tabview (middle to bottom)
    main_tabview = lv_tabview_create(scr);
    lv_tabview_set_tab_bar_position(main_tabview, LV_DIR_BOTTOM);
    lv_tabview_set_tab_bar_size(main_tabview, 40);
    lv_obj_set_width(main_tabview, LV_PCT(100));
    lv_obj_set_flex_grow(main_tabview, 1); // Fills remaining vertical space
    
    lv_obj_clear_flag(lv_tabview_get_content(main_tabview), LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* tab_btns = lv_tabview_get_tab_bar(main_tabview);
    lv_obj_set_style_pad_all(tab_btns, 0, 0);
    lv_obj_set_style_bg_color(tab_btns, tc(TC_SURFACE_DEEP), 0);
    lv_obj_set_style_border_width(tab_btns, 0, 0);
    lv_obj_set_style_border_side(tab_btns, LV_BORDER_SIDE_TOP, 0);
    lv_obj_set_style_border_color(tab_btns, tc(TC_BORDER), 0);
    lv_obj_set_style_border_width(tab_btns, 1, 0);

    // UTF-8 for U+F625 gauge-high, U+F074 shuffle, U+F0E7 bolt, U+F013 gear
    loco_tab = lv_tabview_add_tab(main_tabview, "\xEF\x98\xA5 Loco");
    acc_tab  = lv_tabview_add_tab(main_tabview, "\xEF\x81\xB4 Acc");
    pwr_tab  = lv_tabview_add_tab(main_tabview, "\xEF\x83\xA7 Pwr");
    set_tab  = lv_tabview_add_tab(main_tabview, "\xEF\x80\x93 Set");

    lv_obj_set_style_text_font(tab_btns, &icons_ui_16, 0);

    // Style individual tab buttons: grey inactive, blue active
    uint32_t tab_count = lv_obj_get_child_cnt(tab_btns);
    for (uint32_t i = 0; i < tab_count; i++) {
        lv_obj_t* btn = lv_obj_get_child(tab_btns, i);
        // Lock all padding for both states so the theme can't shift content on activation
        lv_obj_set_style_pad_top(btn, us(2), 0);
        lv_obj_set_style_pad_bottom(btn, 0, 0);
        lv_obj_set_style_pad_left(btn, 0, 0);
        lv_obj_set_style_pad_right(btn, 0, 0);
        lv_obj_set_style_pad_top(btn, us(2), LV_STATE_CHECKED);
        lv_obj_set_style_pad_bottom(btn, 0, LV_STATE_CHECKED);
        lv_obj_set_style_pad_left(btn, 0, LV_STATE_CHECKED);
        lv_obj_set_style_pad_right(btn, 0, LV_STATE_CHECKED);
        lv_obj_set_style_bg_color(btn, tc(TC_SURFACE_DEEP), 0);
        lv_obj_set_style_bg_color(btn, tc(TC_SURFACE_DEEP), LV_STATE_CHECKED);
        lv_obj_set_style_text_color(btn, tc(TC_TEXT_MUTED), 0);
        lv_obj_set_style_text_color(btn, tc(TC_ACCENT), LV_STATE_CHECKED);
        lv_obj_set_style_border_width(btn, 2, 0);
        lv_obj_set_style_border_width(btn, 2, LV_STATE_CHECKED);
        lv_obj_set_style_border_side(btn, LV_BORDER_SIDE_TOP, 0);
        lv_obj_set_style_border_side(btn, LV_BORDER_SIDE_TOP, LV_STATE_CHECKED);
        lv_obj_set_style_border_color(btn, tc(TC_BORDER), 0);
        lv_obj_set_style_border_color(btn, tc(TC_ACCENT), LV_STATE_CHECKED);
        lv_obj_set_style_shadow_width(btn, 0, 0);
        lv_obj_set_style_shadow_width(btn, 0, LV_STATE_CHECKED);
        // Runs after the tabview's own handler has switched tab
        lv_obj_add_event_cb(btn, [](lv_event_t*) { render_header_loco(); }, LV_EVENT_CLICKED, nullptr);
    }

    lv_obj_set_style_pad_all(loco_tab, 0, 0);
    lv_obj_set_style_pad_all(acc_tab, 0, 0);
    lv_obj_set_style_pad_all(pwr_tab, 0, 0);
    lv_obj_set_style_pad_all(set_tab, 0, 0);
}

void header_screen_opened(bool opened) {
    open_screens += opened ? 1 : -1;
    render_header_loco();
}

void set_header_loco_count(int count) {
    header_loco.count = count;
    render_header_loco();
}

void set_header_loco(uint16_t address, int speed, bool forward) {
    header_loco.address = address;
    header_loco.speed   = speed;
    header_loco.forward = forward;
    render_header_loco();
}

void set_header_wifi_status(bool connected, int rssi) {
    if (!wifi_label) return;
    // Signal strength is shown by fading the icon towards the background
    lv_opa_t mix = LV_OPA_COVER;
    if      (rssi <= -80) mix = LV_OPA_50;
    else if (rssi <= -70) mix = LV_OPA_70;
    lv_obj_set_style_text_color(wifi_label,
        connected ? lv_color_mix(tc(TC_ICON_ACTIVE), tc(TC_BG), mix) : tc(TC_ICON_INACTIVE), 0);
}

void set_header_cs_status(bool connected) {
    if (cs_wave)
        lv_obj_set_style_line_color(cs_wave, connected ? tc(TC_TEXT_SECONDARY) : tc(TC_DANGER_TEXT), 0);
    // Rear LED: green when connected, red otherwise (active LOW)
    digitalWrite(LED_G, connected ? LOW : HIGH);
    digitalWrite(LED_R, connected ? HIGH : LOW);
}

void set_header_power_status(float voltage) {
    // Low-battery warning: colour the battery indicator red below threshold.
    // (voltage ~0 means no/invalid reading — treat as not-low.)
    bool low = voltage > 0.1f && voltage < LOW_BATTERY_VOLTS;
    lv_color_t iconCol = low ? tc(TC_DANGER_TEXT) : tc(TC_TEXT_PRIMARY);
    lv_color_t textCol = low ? tc(TC_DANGER_TEXT) : tc(TC_TEXT_SECONDARY);

    if (power_label) {
        const char* sym = LV_SYMBOL_BATTERY_EMPTY;
        if      (voltage >= 4.10) sym = LV_SYMBOL_BATTERY_FULL;
        else if (voltage >= 3.90) sym = LV_SYMBOL_BATTERY_3;
        else if (voltage >= 3.75) sym = LV_SYMBOL_BATTERY_2;
        else if (voltage >= 3.60) sym = LV_SYMBOL_BATTERY_1;
        lv_label_set_text(power_label, sym);
        lv_obj_set_style_text_color(power_label, iconCol, 0);
    }
    if (voltage_label) {
        char buf[8];
        snprintf(buf, sizeof(buf), "%.2fV", voltage);
        lv_label_set_text(voltage_label, buf);
        lv_obj_set_style_text_color(voltage_label, textCol, 0);
    }
}
