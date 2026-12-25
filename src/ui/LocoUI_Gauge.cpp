// LocoUI speedometer: a ring you drag to set speed, with ticks, numbers and a
// needle inside it like a cab gauge.
#include "LocoUI.h"
#include "Theme.h"
#include <math.h>

static constexpr int   MAX_SPEED   = 126;
static constexpr int   SWEEP_DEG   = 270;
static constexpr int   START_DEG   = 135;
// Tick marks run 0-120 so they fall on round numbers; the ring and needle carry
// on to 126. Both use the same degrees per step, so the needle always agrees.
static constexpr int   SCALE_MAX   = 120;
static constexpr int   SCALE_SWEEP = SWEEP_DEG * SCALE_MAX / MAX_SPEED;
static constexpr bool  BIG         = LAYOUT.dialR >= 75;

void LocoUI::buildGauge() {
    const bool haveLoco = _loco.address != 0;
    const int blockH = LAYOUT.fnRows * LAYOUT.btn + (LAYOUT.fnRows - 1) * LAYOUT.fnGap;
    const int cx = lv_display_get_horizontal_resolution(lv_display_get_default()) / 2;
    const int cy = LAYOUT.fnTop + blockH / 2 + (BIG ? 4 : 3);

    // Ring: grey track with a blue fill up to the current speed
    const int arcSize = 2 * LAYOUT.dialR + LAYOUT.arcW;
    _speedArc = lv_arc_create(_container);
    lv_obj_set_size(_speedArc, arcSize, arcSize);
    lv_obj_set_pos(_speedArc, cx - arcSize / 2, cy - arcSize / 2);
    lv_obj_set_style_pad_all(_speedArc, 0, 0);
    lv_arc_set_rotation(_speedArc, START_DEG);
    lv_arc_set_bg_angles(_speedArc, 0, SWEEP_DEG);
    lv_arc_set_range(_speedArc, 0, MAX_SPEED);
    lv_arc_set_value(_speedArc, _loco.speed);
    lv_obj_remove_style(_speedArc, NULL, LV_PART_KNOB);
    lv_obj_set_style_arc_width(_speedArc, LAYOUT.arcW, LV_PART_MAIN);
    lv_obj_set_style_arc_color(_speedArc, tc(TC_GAUGE_RING), LV_PART_MAIN);
    lv_obj_set_style_arc_width(_speedArc, LAYOUT.arcW, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(_speedArc, tc(TC_ACCENT), LV_PART_INDICATOR);
    if (haveLoco) lv_obj_add_event_cb(_speedArc, speed_arc_event_cb, LV_EVENT_VALUE_CHANGED, this);
    else          lv_obj_clear_flag(_speedArc, LV_OBJ_FLAG_CLICKABLE);

    // Ticks and numbers; lets touches through to the ring
    const int scaleSize = 2 * (LAYOUT.dialR - LAYOUT.arcW / 2 - 3);
    _speedScale = lv_scale_create(_container);
    lv_obj_set_size(_speedScale, scaleSize, scaleSize);
    lv_obj_set_pos(_speedScale, cx - scaleSize / 2, cy - scaleSize / 2);
    lv_obj_clear_flag(_speedScale, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(_speedScale, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_opa(_speedScale, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(_speedScale, 0, 0);
    lv_obj_set_style_pad_all(_speedScale, 0, 0);
    lv_scale_set_mode(_speedScale, LV_SCALE_MODE_ROUND_INNER);
    lv_scale_set_range(_speedScale, 0, SCALE_MAX);
    lv_scale_set_total_tick_count(_speedScale, 25);          // every 5 steps
    lv_scale_set_major_tick_every(_speedScale, BIG ? 4 : 8); // numbers every 20 or 40
    lv_scale_set_angle_range(_speedScale, SCALE_SWEEP);
    lv_scale_set_rotation(_speedScale, START_DEG);

    lv_obj_set_style_arc_width(_speedScale, 0, LV_PART_MAIN);
    lv_obj_set_style_length(_speedScale, BIG ? 9 : 7, LV_PART_INDICATOR);
    lv_obj_set_style_line_width(_speedScale, 2, LV_PART_INDICATOR);
    lv_obj_set_style_line_color(_speedScale, tc(TC_GAUGE_TICK_MAJOR), LV_PART_INDICATOR);
    lv_obj_set_style_text_font(_speedScale, &overpass_13, LV_PART_INDICATOR);
    lv_obj_set_style_text_color(_speedScale, tc(TC_GAUGE_LABEL), LV_PART_INDICATOR);
    lv_obj_set_style_pad_radial(_speedScale, -4, LV_PART_INDICATOR);
    lv_obj_set_style_length(_speedScale, 5, LV_PART_ITEMS);
    lv_obj_set_style_line_width(_speedScale, 1, LV_PART_ITEMS);
    lv_obj_set_style_line_color(_speedScale, tc(TC_GAUGE_TICK_MINOR), LV_PART_ITEMS);
    _shownSpeed = _loco.speed;
    if (haveLoco) lv_obj_add_event_cb(_speedScale, gauge_draw_cb, LV_EVENT_DRAW_MAIN_END, this);

    // Speed and state, in the gap at the bottom of the dial
    auto addLabel = [&](const lv_font_t* font, int y) {
        lv_obj_t* lbl = lv_label_create(_container);
        lv_obj_set_width(lbl, 80);
        lv_obj_set_pos(lbl, cx - 40, y);
        lv_obj_set_style_text_font(lbl, font, 0);
        lv_obj_set_style_text_align(lbl, LV_TEXT_ALIGN_CENTER, 0);
        lv_label_set_text(lbl, "");
        return lbl;
    };
    _speedLabel = addLabel(&overpass_29, cy + (BIG ? 28 : 15));
    _stateLabel = addLabel(&overpass_13, cy + (BIG ? 59 : 45));
}

static constexpr int HUB_R = BIG ? 9 : 7;

struct Needle { float cx, cy; lv_point_precise_t p[3]; }; // tip, then the two corners at the hub

static Needle needle_at(lv_obj_t* scale, int speed) {
    lv_area_t coords;
    lv_obj_get_coords(scale, &coords);
    Needle n;
    n.cx = (coords.x1 + coords.x2) * 0.5f;
    n.cy = (coords.y1 + coords.y2) * 0.5f;
    const float len = lv_area_get_width(&coords) * 0.5f - 1.0f;
    const float baseHalf = BIG ? 4.5f : 3.5f;
    const float angle = (START_DEG + (float)speed * SWEEP_DEG / MAX_SPEED) * (float)M_PI / 180.0f;
    const float dx = cosf(angle), dy = sinf(angle);
    n.p[0].x = n.cx + dx * len;       n.p[0].y = n.cy + dy * len;
    n.p[1].x = n.cx - dy * baseHalf;  n.p[1].y = n.cy + dx * baseHalf;
    n.p[2].x = n.cx + dy * baseHalf;  n.p[2].y = n.cy - dx * baseHalf;
    return n;
}

// Redraws only where the needle was and where it is now. Invalidating the scale
// itself redraws most of the screen, because LVGL allows a wide margin round it.
void LocoUI::moveNeedle() {
    if (_shownSpeed == _loco.speed) return;
    for (int speed : { _shownSpeed, (int)_loco.speed }) {
        const Needle n = needle_at(_speedScale, speed);
        const int cx = (int)n.cx, cy = (int)n.cy, tx = (int)n.p[0].x, ty = (int)n.p[0].y;
        const int m = HUB_R + 2;
        lv_area_t area = { LV_MIN(cx - m, tx - 2), LV_MIN(cy - m, ty - 2),
                           LV_MAX(cx + m, tx + 2), LV_MAX(cy + m, ty + 2) };
        lv_obj_invalidate_area(_speedScale, &area);
    }
    _shownSpeed = _loco.speed;
}

void LocoUI::gauge_draw_cb(lv_event_t* e) {
    LocoUI* ui = (LocoUI*)lv_event_get_user_data(e);
    lv_layer_t* layer = lv_event_get_layer(e);
    const Needle n = needle_at((lv_obj_t*)lv_event_get_target(e), ui->_loco.speed);

    lv_draw_triangle_dsc_t tri;
    lv_draw_triangle_dsc_init(&tri);
    for (int i = 0; i < 3; i++) tri.p[i] = n.p[i];
    tri.color = tc(TC_GAUGE_NEEDLE);
    tri.opa   = LV_OPA_COVER;
    lv_draw_triangle(layer, &tri);

    // Hub
    const int32_t cx = (int32_t)n.cx, cy = (int32_t)n.cy;
    lv_area_t hub = { cx - HUB_R, cy - HUB_R, cx + HUB_R, cy + HUB_R };
    lv_draw_rect_dsc_t dsc;
    lv_draw_rect_dsc_init(&dsc);
    dsc.radius       = LV_RADIUS_CIRCLE;
    dsc.bg_color     = tc(TC_GAUGE_HUB);
    dsc.border_color = tc(TC_GAUGE_NEEDLE);
    dsc.border_width = 2;
    lv_draw_rect(layer, &dsc, &hub);
}

void LocoUI::speed_arc_event_cb(lv_event_t * e) {
    LocoUI* ui = (LocoUI*)lv_event_get_user_data(e);
    int speed = lv_arc_get_value(ui->_speedArc);
    if (ui->canDrive()) ui->setSpeed(speed);
    else                lv_arc_set_value(ui->_speedArc, ui->_loco.speed);
}
