#include "Splash.h"
#include "Theme.h"
#include <Version.h>
#include <math.h>

static constexpr int DIAL_R = TFT_HEIGHT >= 480 ? 112 : 78;
static constexpr int DIAL_Y = TFT_HEIGHT >= 480 ? 172 : 114;
static constexpr int TEXT_Y = DIAL_Y + DIAL_R + (TFT_HEIGHT >= 480 ? 6 : 0);

static void draw_dial(lv_event_t* e) {
    lv_layer_t* layer = lv_event_get_layer(e);
    lv_area_t area;
    lv_obj_get_coords((lv_obj_t*)lv_event_get_current_target(e), &area);
    const float cx = area.x1 + TFT_WIDTH / 2, cy = area.y1 + DIAL_Y;

    // From one radius to another, at an angle
    auto spoke = [&](float degrees, float from, float to, int width, lv_color_t color) {
        const float a = degrees * (float)M_PI / 180, c = cosf(a), s = sinf(a);
        lv_draw_line_dsc_t d;
        lv_draw_line_dsc_init(&d);
        d.p1 = { (lv_value_precise_t)(cx + c * from), (lv_value_precise_t)(cy + s * from) };
        d.p2 = { (lv_value_precise_t)(cx + c * to), (lv_value_precise_t)(cy + s * to) };
        d.width = width;
        d.color = color;
        d.round_start = d.round_end = 1;
        lv_draw_line(layer, &d);
    };
    auto arc = [&](float from, float to, int radius, int width, lv_color_t color) {
        lv_draw_arc_dsc_t d;
        lv_draw_arc_dsc_init(&d);
        d.center = { (int32_t)cx, (int32_t)cy };
        d.radius = radius;
        d.width = width;
        d.start_angle = from;
        d.end_angle = to;
        d.color = color;
        lv_draw_arc(layer, &d);
    };

    // 270 degrees in 28 steps, with the needle on step 17
    constexpr int START = 135, STEPS = 28, NEEDLE = 17;
    constexpr float STEP = 270.0f / STEPS;
    const lv_color_t blue = tc(TC_ACCENT), dim = tc(TC_BORDER_STRONG), amber = tc(TC_GAUGE_NEEDLE);
    arc(START + NEEDLE * STEP, START + 270, DIAL_R + 9, 3, dim);
    arc(START, START + NEEDLE * STEP, DIAL_R + 9, 3, blue);
    for (int i = 0; i <= STEPS; i++) {
        const bool major = i % 4 == 0;
        spoke(START + i * STEP, DIAL_R - DIAL_R / (major ? 7 : 14), DIAL_R, major ? 3 : 2, i <= NEEDLE ? blue : dim);
    }
    spoke(START + NEEDLE * STEP, -DIAL_R / 6, DIAL_R - DIAL_R / 5, 4, amber);
    arc(0, 360, DIAL_R / 11, DIAL_R / 11, amber);
}

lv_obj_t* make_splash(lv_obj_t* parent) {
    lv_obj_t* root = lv_obj_create(parent);
    lv_obj_remove_style_all(root);
    lv_obj_set_size(root, TFT_WIDTH, TFT_HEIGHT);
    lv_obj_add_event_cb(root, draw_dial, LV_EVENT_DRAW_MAIN, nullptr);

    auto text = [&](const char* s, const lv_font_t* font, ThemeColor color, lv_align_t align, int y) {
        lv_obj_t* lbl = lv_label_create(root);
        lv_label_set_text(lbl, s);
        lv_obj_set_style_text_font(lbl, font, 0);
        lv_obj_set_style_text_color(lbl, tc(color), 0);
        lv_obj_align(lbl, align, 0, y);
    };
    char version[24];
    snprintf(version, sizeof(version), "Version %d.%d.%d", T3_VERSION_MAJOR, T3_VERSION_MINOR, T3_VERSION_PATCH);
    text("DCC-EX-CYD", &lv_font_montserrat_28, TC_TEXT_PRIMARY, LV_ALIGN_TOP_MID, TEXT_Y);
    text("Pocket-sized control", &lv_font_montserrat_16, TC_ACCENT, LV_ALIGN_TOP_MID, TEXT_Y + 40);
    text(version, &lv_font_montserrat_12, TC_TEXT_MUTED, LV_ALIGN_BOTTOM_MID, -14);
    return root;
}
