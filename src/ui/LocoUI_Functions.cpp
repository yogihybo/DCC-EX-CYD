// LocoUI functions. The first few in the loco's set get fixed buttons on the
// Loco tab; a full-screen grid shows all of them. The order comes from the web
// editor, so dragging a function to the top there puts it on the Loco tab.
#include "LocoUI.h"
#include "Theme.h"
#include <FileSystems.h>
#include <SD.h>
#include <Settings.h>
#include <StreamUtils.h>


// Encode a Unicode codepoint (U+0800..U+FFFF) as a null-terminated UTF-8 string
static void cp_to_utf8(uint32_t cp, char buf[5]) {
    if (cp < 0x800) {
        buf[0] = 0xC0 | (cp >> 6);
        buf[1] = 0x80 | (cp & 0x3F);
        buf[2] = '\0';
    } else {
        buf[0] = 0xE0 | (cp >> 12);
        buf[1] = 0x80 | ((cp >> 6) & 0x3F);
        buf[2] = 0x80 | (cp & 0x3F);
        buf[3] = '\0';
    }
}

static const char* BUILTIN_PATHS[] = {
    "/www/fns/builtin-basic.json",
    "/www/fns/builtin-extended.json",
};

bool LocoUI::loadFunctionJson(DynamicJsonDocument& doc, fs::FS& fs, const String& path) {
    static constexpr size_t INITIAL_CAPACITY = 4096;
    static constexpr size_t MAX_CAPACITY     = 16384;
    static constexpr size_t HEAP_RESERVE     = 8192;  // leave room for the widgets

    StaticJsonDocument<64> filter;
    filter["name"] = true;
    filter["functions"] = true;

    for (size_t capacity = INITIAL_CAPACITY; ; capacity *= 2) {
        File file = fs.open(path);
        if (!file) return false;

        doc = DynamicJsonDocument(capacity);
        ReadBufferingStream buffered(file, 64);
        DeserializationError err = deserializeJson(doc, buffered, DeserializationOption::Filter(filter));
        file.close();

        if (err == DeserializationError::NoMemory &&
            capacity * 2 <= MAX_CAPACITY &&
            ESP.getMaxAllocHeap() > capacity * 2 + HEAP_RESERVE) {
            continue;  // didn't fit: retry with double the space
        }
        if (err) {
            Serial.printf("[Loco] %s: %s at %u bytes, functions may be missing\n",
                          path.c_str(), err.c_str(), (unsigned)capacity);
        }
        doc.shrinkToFit();  // hand unused space back before building widgets
        return !err;
    }
}

// Reads the loco's function set into _fns, so the JSON can be freed before any
// widgets are created.
void LocoUI::loadFunctions(DynamicJsonDocument& locoDoc) {
    if (!locoDoc["functions"].is<JsonArray>()) {
        fs::FS& fs = Settings.getFS();
        bool loaded = false;

        // Copied, because loading replaces the document it came from
        const String fnPath = locoDoc["functions"] | "";
        if (fnPath.startsWith("builtin:")) {
            int idx = fnPath.substring(8).toInt();
            if (idx >= 0 && idx < (int)(sizeof(BUILTIN_PATHS) / sizeof(BUILTIN_PATHS[0]))) {
                loadFunctionJson(locoDoc, WebsiteFS, BUILTIN_PATHS[idx]);
                loaded = locoDoc["functions"].is<JsonArray>();
            }
        } else if (fnPath.length() > 0 && fs.exists(fnPath)) {
            loadFunctionJson(locoDoc, fs, fnPath);
            loaded = locoDoc["functions"].is<JsonArray>();
        }

        if (!loaded) {
            if (WebsiteFS.exists("/default.json"))  loadFunctionJson(locoDoc, WebsiteFS, "/default.json");
            else if (fs.exists("/default.json"))    loadFunctionJson(locoDoc, fs, "/default.json");
        }
    }

    for (JsonArrayConst row : locoDoc["functions"].as<JsonArrayConst>()) {
        for (JsonObjectConst fn : row) {
            FnDef def;
            def.fn = fn["fn"] | 0;
            if (def.fn >= 32) continue;
            def.latching    = fn["latching"] | true;
            def.idleIcon    = fn["btn"]["idle"]["icon"]    | (uint16_t)0;
            def.pressedIcon = fn["btn"]["pressed"]["icon"] | (uint16_t)0;
            if (!def.pressedIcon) def.pressedIcon = def.idleIcon;

            def.name = fn["name"] | "";
            if (def.name.isEmpty()) def.name = fn["btn"]["idle"]["label"] | "";
            if (def.name.isEmpty()) def.name = "F" + String(def.fn);
            _fns.push_back(def);
        }
    }
}

// ── Buttons on the Loco tab ──────────────────────────────────────────────────

void LocoUI::buildFunctionButtons() {
    const int W = lv_display_get_horizontal_resolution(lv_display_get_default());
    const int count = min((int)_fns.size(), MAIN_FN_COUNT);

    for (int i = 0; i < count; i++) {
        lv_obj_t* btn = make_ui_btn(_container, "", nullptr);
        lv_obj_set_size(btn, LAYOUT.btn, LAYOUT.btn);
        lv_obj_set_pos(btn, i < LAYOUT.fnRows ? LAYOUT.margin : W - LAYOUT.margin - LAYOUT.btn,
                       LAYOUT.fnTop + (i % LAYOUT.fnRows) * (LAYOUT.btn + LAYOUT.fnGap));
        lv_obj_set_ext_click_area(btn, LAYOUT.fnGap / 2); // easier to hit on the small panel
        lv_obj_set_user_data(btn, (void*)(intptr_t)i);

        lv_obj_t* lbl = lv_obj_get_child(btn, 0);
        if (_fns[i].idleIcon) {
            lv_obj_set_style_text_font(lbl, &icons_18, 0);
        } else {
            lv_obj_set_style_text_font(lbl, &lv_font_montserrat_10, 0);
            lv_label_set_long_mode(lbl, LV_LABEL_LONG_CLIP);
            lv_obj_set_width(lbl, LAYOUT.btn - 4);
        }

        if (_loco.address == 0) {
            lv_obj_add_state(btn, LV_STATE_DISABLED);
        } else if (_fns[i].latching) {
            lv_obj_add_event_cb(btn, fn_btn_event_cb, LV_EVENT_CLICKED, this);
        } else {
            lv_obj_add_event_cb(btn, fn_btn_event_cb, LV_EVENT_PRESSED, this);
            lv_obj_add_event_cb(btn, fn_btn_event_cb, LV_EVENT_RELEASED, this);
            lv_obj_add_event_cb(btn, fn_btn_event_cb, LV_EVENT_PRESS_LOST, this);
        }

        _fnButtons.push_back(btn);
        showFunction(i);
    }
}

void LocoUI::fn_btn_event_cb(lv_event_t * e) {
    LocoUI* ui = (LocoUI*)lv_event_get_user_data(e);
    int idx = (intptr_t)lv_obj_get_user_data((lv_obj_t*)lv_event_get_current_target(e));

    switch (lv_event_get_code(e)) {
        case LV_EVENT_CLICKED: ui->setFunction(idx, !ui->_loco.functions.test(ui->_fns[idx].fn)); break;
        case LV_EVENT_PRESSED: ui->holdFunction(idx); break;
        default:               ui->releaseHeldFunction(); break;
    }
}

// ── State ────────────────────────────────────────────────────────────────────

void LocoUI::setFunction(int idx, bool on) {
    if (!_connected || _loco.address == 0) return;
    const uint8_t fn = _fns[idx].fn;
    if (_activeConsist) {
        if (on) _dccex.functionOn(_activeConsist, fn);
        else    _dccex.functionOff(_activeConsist, fn);
    } else if (_activeLoco) {
        if (on) _dccex.functionOn(_activeLoco, fn);
        else    _dccex.functionOff(_activeLoco, fn);
    }
    _loco.functions.set(fn, on);
    showFunction(idx);
}

// Momentary functions (horn, coupler) are on only while the button is held.
void LocoUI::holdFunction(int idx) {
    releaseHeldFunction();
    if (!_connected) return;
    _heldFn = idx;
    setFunction(idx, true);
}

void LocoUI::releaseHeldFunction() {
    // If the link is down, remember it: setConnected() releases it on reconnect
    if (_heldFn < 0 || !_connected) return;
    int idx = _heldFn;
    _heldFn = -1;
    if (idx < (int)_fns.size()) setFunction(idx, false);
}

void LocoUI::showFunction(int idx) {
    const FnDef& def = _fns[idx];
    const bool on = _loco.functions.test(def.fn);

    if (idx < (int)_fnButtons.size()) {
        lv_obj_t* btn = _fnButtons[idx];
        if (on) lv_obj_add_state(btn, LV_STATE_CHECKED);
        else    lv_obj_remove_state(btn, LV_STATE_CHECKED);

        lv_obj_t* lbl = lv_obj_get_child(btn, 0);
        if (def.idleIcon) {
            char utf8[5];
            cp_to_utf8(on ? def.pressedIcon : def.idleIcon, utf8);
            lv_label_set_text(lbl, utf8);
        } else {
            lv_label_set_text(lbl, def.name.c_str());
        }
    }
    if (_grid) {
        if (on) lv_buttonmatrix_set_button_ctrl(_grid, idx, LV_BUTTONMATRIX_CTRL_CHECKED);
        else    lv_buttonmatrix_clear_button_ctrl(_grid, idx, LV_BUTTONMATRIX_CTRL_CHECKED);
    }
    showFunctionBadge();
}

void LocoUI::showFunctionBadge() {
    if (!_fnBadge) return;
    int hidden = 0;
    for (int i = MAIN_FN_COUNT; i < (int)_fns.size(); i++)
        if (_loco.functions.test(_fns[i].fn)) hidden++;
    if (hidden) {
        lv_label_set_text_fmt(_fnBadge, "%d", hidden);
        lv_obj_clear_flag(_fnBadge, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(_fnBadge, LV_OBJ_FLAG_HIDDEN);
    }
}

// Fits a function name to its button: one line, else two split at a space, else
// shortened. Measured rather than counted, since letters vary a lot in width.
static String fitName(const String& name, int maxW, bool twoLines) {
    const lv_font_t* font = &lv_font_montserrat_10;
    auto width = [font](const String& s) {
        lv_point_t size;
        lv_text_get_size(&size, s.c_str(), font, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
        return (int)size.x;
    };
    auto shorten = [&](String s) -> String {
        if (width(s) <= maxW) return s;
        while (s.length() > 1 && width(s + "..") > maxW) {
            // Drop whole UTF-8 characters
            while (s.length() > 1 && ((uint8_t)s[s.length() - 1] & 0xC0) == 0x80) s.remove(s.length() - 1);
            s.remove(s.length() - 1);
        }
        s.trim();
        return s + "..";
    };

    if (width(name) <= maxW) return name;
    int split = -1;
    if (twoLines) {
        // The last space that still leaves a first line that fits
        for (int i = name.indexOf(' '); i > 0; i = name.indexOf(' ', i + 1))
            if (split < 0 || width(name.substring(0, i)) <= maxW) split = i;
    }
    if (split < 0) return shorten(name);
    return shorten(name.substring(0, split)) + "\n" + shorten(name.substring(split + 1));
}

// ── All functions screen ─────────────────────────────────────────────────────
// One button matrix draws every function, so it costs a single widget rather
// than two or three per function, and only while it's open.

void LocoUI::openFunctionGrid() {
    if (_gridScreen || _loco.address == 0 || _fns.empty()) return;

    static constexpr int COLS = 4;
    const bool big = LAYOUT.btn >= 50;
    // Button height is set for at least this many rows, so small sets don't get
    // huge buttons. The CYD needs 5 or fewer to have room for two-line names.
    const int MIN_ROWS = big ? 7 : 5;
    const int W = lv_display_get_horizontal_resolution(lv_display_get_default());
    const int H = lv_display_get_vertical_resolution(lv_display_get_default());
    const int m = LAYOUT.margin;
    const int headH = big ? 46 : 36;
    const int gap = big ? 6 : 4;
    // Tighter across on the CYD, so "Headlights" fits
    const int gridX = big ? m : 4;
    const int colGap = big ? gap : 2;

    _gridScreen = lv_obj_create(lv_layer_top());
    lv_obj_set_size(_gridScreen, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_pad_all(_gridScreen, 0, 0);
    lv_obj_set_style_border_width(_gridScreen, 0, 0);
    lv_obj_set_style_radius(_gridScreen, 0, 0);
    lv_obj_clear_flag(_gridScreen, LV_OBJ_FLAG_SCROLLABLE);

    // Header: back | title and speed | STOP
    lv_obj_t* back = make_ui_btn(_gridScreen, LV_SYMBOL_LEFT, &icons_ui_16);
    lv_obj_set_size(back, headH, headH);
    lv_obj_set_pos(back, m, m);
    lv_obj_add_event_cb(back, [](lv_event_t* e) {
        ((LocoUI*)lv_event_get_user_data(e))->closeFunctionGrid();
    }, LV_EVENT_CLICKED, this);

    lv_obj_t* title = lv_label_create(_gridScreen);
    lv_label_set_text(title, "Functions");
    lv_obj_set_pos(title, m + headH + 10, m + (big ? 4 : 1));

    _gridInfo = lv_label_create(_gridScreen);
    lv_obj_set_style_text_font(_gridInfo, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(_gridInfo, tc(TC_TEXT_SECONDARY), 0);
    lv_obj_set_pos(_gridInfo, m + headH + 10, m + (big ? 26 : 19));

    lv_obj_t* stop = make_ui_btn(_gridScreen, "STOP", &lv_font_montserrat_12);
    lv_obj_set_size(stop, LAYOUT.stopW, headH);
    lv_obj_align(stop, LV_ALIGN_TOP_RIGHT, -m, m);
    lv_obj_set_style_bg_color(stop, tc(TC_DANGER), 0);
    lv_obj_set_style_text_color(stop, lv_color_white(), 0);
    lv_obj_add_event_cb(stop, stop_btn_event_cb, LV_EVENT_PRESSED, this);
    lv_obj_add_event_cb(stop, stop_btn_event_cb, LV_EVENT_LONG_PRESSED, this);

    // Icon font first, falling back to small text for the names
    static lv_font_t gridFont;
    gridFont = icons_18;
    gridFont.fallback = &lv_font_montserrat_10;

    const int count = _fns.size();
    const int rows  = (count + COLS - 1) / COLS;
    const int top   = 2 * m + headH;
    const int cellH = (H - m - top - (max(rows, MIN_ROWS) - 1) * gap) / max(rows, MIN_ROWS);
    const int cellW = (W - 2 * gridX - (COLS - 1) * colGap) / COLS;
    const bool twoLines = cellH >= 44;

    // Text first, then pointers to it: growing the vector would move the strings
    _gridText.clear();
    _gridText.reserve(count);
    for (const FnDef& def : _fns) {
        String text;
        if (def.idleIcon) {
            char utf8[5];
            cp_to_utf8(def.idleIcon, utf8);
            text = String(utf8) + "\n";
        }
        text += fitName(def.name, cellW, twoLines);
        _gridText.push_back(text);
    }
    _gridMap.clear();
    _gridMap.reserve(rows * (COLS + 1) + 1);
    for (int i = 0; i < rows * COLS; i++) {
        if (i && i % COLS == 0) _gridMap.push_back("\n");
        _gridMap.push_back(i < count ? _gridText[i].c_str() : " ");
    }
    _gridMap.push_back("");

    _grid = lv_buttonmatrix_create(_gridScreen);
    lv_obj_set_pos(_grid, gridX, top);
    lv_obj_set_size(_grid, W - 2 * gridX, rows * cellH + (rows - 1) * gap);
    lv_obj_set_style_bg_opa(_grid, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(_grid, 0, 0);
    lv_obj_set_style_pad_all(_grid, 0, 0);
    lv_obj_set_style_pad_row(_grid, gap, 0);
    lv_obj_set_style_pad_column(_grid, colGap, 0);

    const lv_style_selector_t ITEM         = LV_PART_ITEMS;
    const lv_style_selector_t ITEM_ON      = (lv_style_selector_t)LV_PART_ITEMS | LV_STATE_CHECKED;
    const lv_style_selector_t ITEM_PRESSED = (lv_style_selector_t)LV_PART_ITEMS | LV_STATE_PRESSED;
    lv_obj_set_style_text_font(_grid, &gridFont, ITEM);
    lv_obj_set_style_text_align(_grid, LV_TEXT_ALIGN_CENTER, ITEM);
    lv_obj_set_style_text_line_space(_grid, -6, ITEM);
    lv_obj_set_style_text_color(_grid, tc(TC_TEXT_SECONDARY), ITEM);
    lv_obj_set_style_bg_color(_grid, tc(TC_SURFACE), ITEM);
    lv_obj_set_style_radius(_grid, 8, ITEM);
    lv_obj_set_style_border_width(_grid, 0, ITEM);
    lv_obj_set_style_shadow_width(_grid, 0, ITEM);
    lv_obj_set_style_bg_color(_grid, tc_tint(TC_ACCENT), ITEM_ON);
    lv_obj_set_style_text_color(_grid, tc(TC_BADGE_FG), ITEM_ON);
    lv_obj_set_style_border_width(_grid, 1, ITEM_ON);
    lv_obj_set_style_border_color(_grid, tc(TC_ACCENT), ITEM_ON);
    lv_obj_set_style_border_width(_grid, 2, ITEM_PRESSED);
    lv_obj_set_style_border_color(_grid, tc(TC_ACCENT), ITEM_PRESSED);
    lv_obj_set_style_bg_color(_grid, tc(TC_BORDER_STRONG), ITEM_PRESSED);

    lv_buttonmatrix_set_map(_grid, _gridMap.data());
    for (int i = 0; i < rows * COLS; i++) {
        if (i >= count)
            lv_buttonmatrix_set_button_ctrl(_grid, i, LV_BUTTONMATRIX_CTRL_HIDDEN);
        else if (_loco.functions.test(_fns[i].fn))
            lv_buttonmatrix_set_button_ctrl(_grid, i, LV_BUTTONMATRIX_CTRL_CHECKED);
    }
    for (lv_event_code_t code : { LV_EVENT_PRESSED, LV_EVENT_PRESSING, LV_EVENT_RELEASED, LV_EVENT_PRESS_LOST })
        lv_obj_add_event_cb(_grid, fn_grid_event_cb, code, this);

    _gridDown = -1;
    showSpeed();
}

void LocoUI::closeFunctionGrid() {
    if (!_gridScreen) return;
    releaseHeldFunction();
    lv_obj_t* screen = _gridScreen;
    _gridScreen = _grid = _gridInfo = nullptr;
    lv_obj_del(screen);
    // The matrix used these strings directly, so they go after it does
    std::vector<const char*>().swap(_gridMap);
    std::vector<String>().swap(_gridText);
}

void LocoUI::fn_grid_event_cb(lv_event_t * e) {
    LocoUI* ui = (LocoUI*)lv_event_get_user_data(e);
    if (!ui->_grid) return;
    uint32_t sel = lv_buttonmatrix_get_selected_button(ui->_grid);
    int idx = sel < ui->_fns.size() ? (int)sel : -1; // also covers "none"

    switch (lv_event_get_code(e)) {
        case LV_EVENT_PRESSED:
            ui->_gridDown = idx;
            if (idx >= 0 && !ui->_fns[idx].latching) ui->holdFunction(idx);
            break;
        case LV_EVENT_PRESSING:
            if (idx != ui->_gridDown) ui->releaseHeldFunction(); // slid off the button
            break;
        case LV_EVENT_RELEASED:
            ui->releaseHeldFunction();
            if (idx >= 0 && idx == ui->_gridDown && ui->_fns[idx].latching)
                ui->setFunction(idx, !ui->_loco.functions.test(ui->_fns[idx].fn));
            ui->_gridDown = -1;
            break;
        default:
            ui->releaseHeldFunction();
            ui->_gridDown = -1;
            break;
    }
}
