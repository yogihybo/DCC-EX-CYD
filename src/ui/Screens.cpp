#include "Screens.h"

static constexpr int KEYBOARD_H = TFT_HEIGHT >= 480 ? 200 : 140;

// The body starts a little higher than its content, so the top row can grow
static constexpr int BODY_H = SCREEN_BODY_H + PRESS_GROW;

// ── Screen ───────────────────────────────────────────────────────────────────

static void plain(lv_obj_t* obj) {
    lv_obj_set_style_pad_all(obj, 0, 0);
    lv_obj_set_style_border_width(obj, 0, 0);
    lv_obj_set_style_radius(obj, 0, 0);
}

Screen make_screen(const char* title, lv_event_cb_t onBack, void* user) {
    const int m = SCREEN_MARGIN;
    Screen s;
    s.root = lv_obj_create(lv_layer_top());
    plain(s.root);
    lv_obj_set_pos(s.root, 0, STATUS_BAR_H);
    lv_obj_set_size(s.root, LV_PCT(100), TFT_HEIGHT - STATUS_BAR_H);
    lv_obj_set_style_text_font(s.root, ui_font_default(), 0);
    lv_obj_clear_flag(s.root, LV_OBJ_FLAG_SCROLLABLE);

    // The status bar shows the loco's speed while its tab is covered
    header_screen_opened(true);
    lv_obj_add_event_cb(s.root, [](lv_event_t*) { header_screen_opened(false); }, LV_EVENT_DELETE, nullptr);

    lv_obj_t* back = make_ui_btn(s.root, LV_SYMBOL_LEFT, &icons_ui_16);
    lv_obj_set_size(back, SCREEN_HEAD, SCREEN_HEAD);
    lv_obj_set_pos(back, m, m);
    lv_obj_add_event_cb(back, onBack, LV_EVENT_CLICKED, user);

    lv_obj_t* lbl = lv_label_create(s.root);
    lv_label_set_text(lbl, title);
    lv_label_set_long_mode(lbl, LV_LABEL_LONG_DOT);
    const int lineH = lv_font_get_line_height(ui_font_default());
    lv_obj_set_size(lbl, TFT_WIDTH - 2 * m - SCREEN_HEAD - 10, lineH);
    lv_obj_set_pos(lbl, m + SCREEN_HEAD + 10, m + (SCREEN_HEAD - lineH) / 2);

    s.body = lv_obj_create(s.root);
    plain(s.body);
    lv_obj_set_pos(s.body, 0, SCREEN_BODY_Y - PRESS_GROW);
    lv_obj_set_size(s.body, LV_PCT(100), BODY_H);
    lv_obj_set_style_pad_top(s.body, PRESS_GROW, 0);
    lv_obj_set_style_pad_hor(s.body, m, 0);
    lv_obj_set_style_pad_bottom(s.body, m, 0);
    lv_obj_set_style_pad_row(s.body, SCREEN_GAP, 0);
    lv_obj_set_flex_flow(s.body, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scroll_dir(s.body, LV_DIR_VER);
    return s;
}

lv_obj_t* screen_action(const Screen& s, const char* text, lv_event_cb_t cb, void* user) {
    lv_obj_t* btn = make_ui_btn(s.root, text, &overpass_13);
    lv_obj_set_size(btn, SCREEN_ACTION_W, SCREEN_HEAD);
    lv_obj_align(btn, LV_ALIGN_TOP_RIGHT, -SCREEN_MARGIN, SCREEN_MARGIN);
    if (cb) lv_obj_add_event_cb(btn, cb, LV_EVENT_CLICKED, user);
    // Keep the title clear of it
    lv_obj_set_width(lv_obj_get_child(s.root, 1),
                     TFT_WIDTH - 2 * SCREEN_MARGIN - SCREEN_HEAD - 10 - SCREEN_ACTION_W - 6);
    return btn;
}

void close_screen(lv_obj_t*& root) {
    if (root) lv_obj_delete_async(root);
    root = nullptr;
}

// ── Contents ─────────────────────────────────────────────────────────────────

lv_obj_t* make_wide_btn(lv_obj_t* parent, const char* text, lv_event_cb_t cb, void* user) {
    lv_obj_t* btn = make_ui_btn(parent, text, nullptr);
    lv_obj_set_size(btn, LV_PCT(100), SCREEN_ROW);
    if (cb) lv_obj_add_event_cb(btn, cb, LV_EVENT_CLICKED, user);
    return btn;
}

lv_obj_t* make_list_row(lv_obj_t* parent, const char* text, const char* value, lv_event_cb_t cb, void* user) {
    lv_obj_t* btn = make_wide_btn(parent, text, cb, user);
    lv_obj_set_style_pad_hor(btn, 10, 0);
    lv_obj_set_style_pad_column(btn, 8, 0);
    lv_obj_set_flex_flow(btn, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(btn, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_t* lbl = lv_obj_get_child(btn, 0);
    lv_obj_set_style_text_align(lbl, LV_TEXT_ALIGN_LEFT, 0);
    lv_label_set_long_mode(lbl, LV_LABEL_LONG_DOT);
    lv_obj_set_height(lbl, lv_font_get_line_height(ui_font_default()));
    lv_obj_set_flex_grow(lbl, 1);

    lv_obj_t* right = lv_label_create(btn);
    lv_label_set_text(right, value ? value : LV_SYMBOL_RIGHT);
    lv_obj_set_style_text_color(right, tc(value ? TC_TEXT_SECONDARY : TC_TEXT_MUTED), 0);
    return btn;
}

lv_obj_t* make_heading(lv_obj_t* parent, const char* text) {
    lv_obj_t* lbl = lv_label_create(parent);
    lv_label_set_text(lbl, text);
    lv_obj_set_width(lbl, LV_PCT(100));
    lv_obj_set_style_text_color(lbl, tc(TC_SECTION), 0);
    if (lv_obj_get_index(lbl) > 0) lv_obj_set_style_pad_top(lbl, us(5), 0);
    return lbl;
}

lv_obj_t* make_note(lv_obj_t* parent, const char* text) {
    lv_obj_t* lbl = lv_label_create(parent);
    lv_label_set_text(lbl, text);
    lv_obj_set_width(lbl, LV_PCT(100));
    lv_obj_set_style_text_font(lbl, &overpass_13, 0);
    lv_obj_set_style_text_color(lbl, tc(TC_TEXT_SECONDARY), 0);
    return lbl;
}

static int text_width(const String& text, const lv_font_t* font) {
    lv_point_t size;
    lv_text_get_size(&size, text.c_str(), font, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    return size.x;
}

String fit_text(String s, const lv_font_t* font, int maxW) {
    if (text_width(s, font) <= maxW) return s;
    while (s.length() > 1 && text_width(s + "..", font) > maxW) {
        // Drop whole UTF-8 characters
        while (s.length() > 1 && ((uint8_t)s[s.length() - 1] & 0xC0) == 0x80) s.remove(s.length() - 1);
        s.remove(s.length() - 1);
    }
    s.trim();
    return s + "..";
}

lv_obj_t* make_btn_row(lv_obj_t* parent, int height) {
    lv_obj_t* row = lv_obj_create(parent);
    plain(row);
    lv_obj_set_size(row, LV_PCT(100), height);
    lv_obj_set_style_pad_column(row, SCREEN_GAP, 0);
    lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
    allow_press_grow(row);
    return row;
}

static void text_input_cb(lv_event_t* e) {
    lv_obj_t* ta   = (lv_obj_t*)lv_event_get_current_target(e);
    lv_obj_t* root = (lv_obj_t*)lv_event_get_user_data(e);
    lv_obj_t* body = lv_obj_get_child_by_type(root, 0, &lv_obj_class);
    lv_obj_t* kb   = lv_obj_get_child_by_type(root, 0, &lv_keyboard_class);

    switch (lv_event_get_code(e)) {
        case LV_EVENT_FOCUSED:
        case LV_EVENT_CLICKED: // tapping the same field again sends no FOCUSED
            if (!kb) {
                kb = lv_keyboard_create(root);
                lv_obj_set_size(kb, LV_PCT(100), KEYBOARD_H);
                lv_obj_align(kb, LV_ALIGN_BOTTOM_MID, 0, 0);
            }
            lv_keyboard_set_textarea(kb, ta);
            lv_obj_clear_flag(kb, LV_OBJ_FLAG_HIDDEN);
            lv_obj_set_height(body, BODY_H - KEYBOARD_H);
            lv_obj_update_layout(body);
            lv_obj_scroll_to_view_recursive(ta, LV_ANIM_OFF);
            break;
        case LV_EVENT_READY:
        case LV_EVENT_CANCEL:
        case LV_EVENT_DEFOCUSED:
            if (kb) {
                lv_keyboard_set_textarea(kb, nullptr);
                lv_obj_add_flag(kb, LV_OBJ_FLAG_HIDDEN);
            }
            lv_obj_clear_state(ta, LV_STATE_FOCUSED);
            lv_obj_set_height(body, BODY_H);
            break;
        default: break;
    }
}

void screen_text_input(const Screen& s, lv_obj_t* textarea) {
    for (lv_event_code_t code : { LV_EVENT_FOCUSED, LV_EVENT_CLICKED, LV_EVENT_READY, LV_EVENT_CANCEL, LV_EVENT_DEFOCUSED })
        lv_obj_add_event_cb(textarea, text_input_cb, code, s.root);
}

// ── Popup ────────────────────────────────────────────────────────────────────

Popup make_popup(const char* title, const char* text, ThemeColor titleColor) {
    Popup p;
    // Dims what's behind and keeps taps away from it
    p.root = lv_obj_create(lv_layer_top());
    plain(p.root);
    lv_obj_set_size(p.root, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_color(p.root, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(p.root, LV_OPA_50, 0);
    lv_obj_clear_flag(p.root, LV_OBJ_FLAG_SCROLLABLE);

    p.panel = make_ui_panel(p.root);
    lv_obj_set_size(p.panel, LV_PCT(90), LV_SIZE_CONTENT);
    lv_obj_center(p.panel);
    lv_obj_set_style_pad_all(p.panel, us(10), 0);
    lv_obj_set_style_pad_row(p.panel, us(8), 0);
    lv_obj_set_style_border_width(p.panel, 1, 0);
    lv_obj_set_style_border_color(p.panel, tc(TC_BORDER_STRONG), 0);
    lv_obj_set_style_text_font(p.panel, ui_font_default(), 0);
    lv_obj_set_flex_flow(p.panel, LV_FLEX_FLOW_COLUMN);

    lv_obj_t* lbl = lv_label_create(p.panel);
    lv_label_set_text(lbl, title);
    lv_obj_set_width(lbl, LV_PCT(100));
    lv_obj_set_style_text_color(lbl, tc(titleColor), 0);
    if (text) make_note(p.panel, text);
    return p;
}

lv_obj_t* popup_button(Popup& p, const char* text, ThemeColor tone, lv_event_cb_t cb, void* user) {
    if (!p.buttons) {
        p.buttons = make_btn_row(p.panel, SCREEN_ROW);
        lv_obj_set_style_margin_top(p.buttons, us(4), 0);
    }
    lv_obj_t* btn = make_ui_btn(p.buttons, text, nullptr);
    lv_obj_set_flex_grow(btn, 1);
    lv_obj_set_height(btn, SCREEN_ROW);
    if (tone != TC_TEXT_PRIMARY) set_btn_tone(btn, tone);
    lv_obj_add_event_cb(btn, [](lv_event_t* e) {
        lv_obj_delete_async((lv_obj_t*)lv_event_get_user_data(e));
    }, LV_EVENT_CLICKED, p.root);
    if (cb) lv_obj_add_event_cb(btn, cb, LV_EVENT_CLICKED, user);
    return btn;
}

// ── Keypad ───────────────────────────────────────────────────────────────────

namespace {
struct Keypad {
    lv_obj_t* root;
    lv_obj_t* value;
    lv_obj_t* keys;
    uint32_t number = 0, min, max;
    bool empty = true, closed = false;
    std::function<void(uint32_t)> done;
    std::function<void()> back;

    static constexpr int KEY_BACK = 9, KEY_ZERO = 10, KEY_OK = 11;
    static constexpr lv_buttonmatrix_ctrl_t OFF = LV_BUTTONMATRIX_CTRL_DISABLED;

    void show() {
        if (empty) lv_label_set_text(value, "");
        else       lv_label_set_text_fmt(value, "%lu", (unsigned long)number);
        bool ok = !empty && number >= min && number <= max;
        if (ok) lv_buttonmatrix_clear_button_ctrl(keys, KEY_OK, OFF);
        else    lv_buttonmatrix_set_button_ctrl(keys, KEY_OK, OFF);
        // CHECKED is just the look of the OK key
        if (ok) lv_buttonmatrix_set_button_ctrl(keys, KEY_OK, LV_BUTTONMATRIX_CTRL_CHECKED);
        else    lv_buttonmatrix_clear_button_ctrl(keys, KEY_OK, LV_BUTTONMATRIX_CTRL_CHECKED);
    }

    void press(uint32_t key) {
        if (closed) return;
        if (key == KEY_OK) {
            if (empty || number < min || number > max) return;
            auto call = done;
            uint32_t n = number;
            close();
            call(n);
            return;
        }
        if (key == KEY_BACK) {
            number /= 10;
            empty = number == 0;
        } else {
            uint32_t next = number * 10 + (key == KEY_ZERO ? 0 : key + 1);
            if (next > max) return;
            number = next;
            empty = false;
        }
        show();
    }

    void close() {
        closed = true;
        lv_obj_delete_async(root);
    }
};
}

lv_obj_t* open_keypad(const char* title, const char* what, uint32_t min, uint32_t max,
                      std::function<void(uint32_t)> done, std::function<void()> back) {
    Keypad* k = new Keypad();
    k->min = min;
    k->max = max;
    k->done = std::move(done);
    k->back = std::move(back);

    Screen s = make_screen(title, [](lv_event_t* e) {
        Keypad* k = (Keypad*)lv_event_get_user_data(e);
        if (k->closed) return;
        auto call = k->back;
        k->close();
        if (call) call();
    }, k);
    k->root = s.root;
    lv_obj_add_event_cb(s.root, [](lv_event_t* e) {
        delete (Keypad*)lv_event_get_user_data(e);
    }, LV_EVENT_DELETE, k);
    lv_obj_clear_flag(s.body, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* note = make_note(s.body, "");
    lv_label_set_text_fmt(note, "%s, %lu to %lu", what, (unsigned long)min, (unsigned long)max);

    lv_obj_t* field = make_ui_panel(s.body);
    lv_obj_set_size(field, LV_PCT(100), us(40));
    lv_obj_set_style_border_width(field, 1, 0);
    lv_obj_set_style_border_color(field, tc(TC_BORDER_STRONG), 0);
    k->value = lv_label_create(field);
    lv_obj_set_style_text_font(k->value, &overpass_29, 0);
    lv_obj_center(k->value);

    static const char* MAP[] = { "1", "2", "3", "\n", "4", "5", "6", "\n", "7", "8", "9", "\n",
                                 LV_SYMBOL_BACKSPACE, "0", LV_SYMBOL_OK, "" };
    k->keys = lv_buttonmatrix_create(s.body);
    lv_obj_set_width(k->keys, LV_PCT(100));
    lv_obj_set_flex_grow(k->keys, 1);
    lv_obj_set_style_bg_opa(k->keys, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(k->keys, 0, 0);
    lv_obj_set_style_pad_all(k->keys, 0, 0);
    lv_obj_set_style_pad_gap(k->keys, SCREEN_GAP, 0);
    style_key_matrix(k->keys, TC_SURFACE_RAISED);
    lv_obj_set_style_text_font(k->keys, &icons_ui_16, LV_PART_ITEMS);
    lv_buttonmatrix_set_map(k->keys, MAP);
    lv_buttonmatrix_set_button_ctrl_all(k->keys, LV_BUTTONMATRIX_CTRL_NO_REPEAT);
    lv_buttonmatrix_clear_button_ctrl(k->keys, Keypad::KEY_BACK, LV_BUTTONMATRIX_CTRL_NO_REPEAT);
    lv_obj_add_event_cb(k->keys, [](lv_event_t* e) {
        Keypad* k = (Keypad*)lv_event_get_user_data(e);
        uint32_t key = lv_buttonmatrix_get_selected_button(k->keys);
        if (key != LV_BUTTONMATRIX_BUTTON_NONE) k->press(key);
    }, LV_EVENT_VALUE_CHANGED, k);
    k->show();
    return s.root;
}
