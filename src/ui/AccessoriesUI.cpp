#include "AccessoriesUI.h"
#include "LocoUI.h"

extern volatile bool csIsConnected;
extern std::unique_ptr<AccessoriesUI> accUI;
extern std::unique_ptr<LocoUI> locoUI;

AccessoriesUI::AccessoriesUI(DCCEXProtocol& dccex, lv_obj_t* parent)
    : _dccex(dccex), _lastState(-1), _lastAddr(0), _pendingQueryAddr(0), _recentCount(0) {

    memset(_recents, 0, sizeof(_recents));

    _container = lv_obj_create(parent);
    lv_obj_set_size(_container, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_pad_all(_container, SCREEN_MARGIN, 0);
    lv_obj_set_style_pad_row(_container, SCREEN_MARGIN, 0);
    lv_obj_set_style_border_width(_container, 0, 0);
    lv_obj_set_flex_flow(_container, LV_FLEX_FLOW_COLUMN);
    lv_obj_clear_flag(_container, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* head = make_btn_row(_container, SCREEN_HEAD);
    lv_obj_set_flex_align(head, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    static const char* const VIEWS[] = { "Turnouts", "Routes" };
    for (int i = 0; i < 2; i++) {
        _viewBtn[i] = make_ui_btn(head, VIEWS[i], &overpass_13);
        lv_obj_set_flex_grow(_viewBtn[i], 1);
        lv_obj_set_height(_viewBtn[i], LV_PCT(100));
        lv_obj_add_event_cb(_viewBtn[i], [](lv_event_t* e) {
            AccessoriesUI* ui = (AccessoriesUI*)lv_event_get_user_data(e);
            ui->setView(lv_event_get_current_target(e) == ui->_viewBtn[1]);
        }, LV_EVENT_CLICKED, this);
    }
    lv_obj_t* by = make_ui_btn(head, "By address", &overpass_13);
    lv_obj_set_size(by, SCREEN_ACTION_W + 26, LV_PCT(100));
    lv_obj_add_event_cb(by, [](lv_event_t* e) { ((AccessoriesUI*)lv_event_get_user_data(e))->openAddress(); },
                        LV_EVENT_CLICKED, this);

    _list = lv_obj_create(_container);
    // Slightly wider than the row above, so its button has room to grow
    lv_obj_set_width(_list, TFT_WIDTH - 2 * (SCREEN_MARGIN - PRESS_GROW));
    lv_obj_set_style_margin_left(_list, -PRESS_GROW, 0);
    lv_obj_set_flex_grow(_list, 1);
    lv_obj_set_style_pad_all(_list, PRESS_GROW, 0);
    lv_obj_set_style_pad_row(_list, SCREEN_GAP, 0);
    lv_obj_set_style_border_width(_list, 0, 0);
    lv_obj_set_flex_flow(_list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scroll_dir(_list, LV_DIR_VER);

    // Outside the list, so they are always in reach
    _footer = make_btn_row(_container, SCREEN_ROW);
    lv_obj_t* stop = make_ui_btn(_footer, "Stop scripts", nullptr);
    set_btn_tone(stop, TC_DANGER_TEXT);
    lv_obj_add_event_cb(stop, [](lv_event_t* e) {
        ((AccessoriesUI*)lv_event_get_user_data(e))->_dccex.pauseRoutes();
        Popup p = make_popup("Scripts paused", "Every train has been stopped too. Use Resume to carry on.");
        popup_button(p, "OK", TC_TEXT_PRIMARY, nullptr, nullptr);
    }, LV_EVENT_CLICKED, this);
    lv_obj_t* resume = make_ui_btn(_footer, "Resume", nullptr);
    lv_obj_add_event_cb(resume, [](lv_event_t*) {
        Popup p = make_popup("Resume scripts?", "The trains they were driving will move off again.");
        popup_button(p, "Cancel", TC_TEXT_PRIMARY, nullptr, nullptr);
        popup_button(p, "Resume", TC_ACCENT, [](lv_event_t*) { if (accUI) accUI->_dccex.resumeRoutes(); }, nullptr);
    }, LV_EVENT_CLICKED, nullptr);
    for (lv_obj_t* b : { stop, resume }) {
        lv_obj_set_flex_grow(b, 1);
        lv_obj_set_height(b, LV_PCT(100));
    }

    setView(false);
    fetchList();
}

void AccessoriesUI::openAddress() {
    if (_address.root) return;
    _address = make_screen("By address", [](lv_event_t* e) {
        AccessoriesUI* ui = (AccessoriesUI*)lv_event_get_user_data(e);
        ui->_pendingQueryAddr = 0;
        close_screen(ui->_address.root);
    }, this);
    lv_obj_t* body = _address.body;
    _lastState = -1;

    // --- Address ---
    lv_obj_t* addr_lbl = lv_label_create(body);
    lv_label_set_text(addr_lbl, "Turnout address:");
    lv_obj_set_width(addr_lbl, LV_PCT(100));

    _textarea = lv_textarea_create(body);
    lv_obj_set_width(_textarea, LV_PCT(100));
    lv_textarea_set_one_line(_textarea, true);
    lv_textarea_set_placeholder_text(_textarea, "1 - 2044");
    lv_textarea_set_accepted_chars(_textarea, "0123456789");
    lv_textarea_set_max_length(_textarea, 4);
    lv_obj_add_event_cb(_textarea, textarea_event_cb, LV_EVENT_CLICKED, this);

    // --- Recents ---
    lv_obj_t* rec_lbl = lv_label_create(body);
    lv_label_set_text(rec_lbl, "Recent:");
    lv_obj_set_width(rec_lbl, LV_PCT(100));

    _recents_cont = lv_obj_create(body);
    lv_obj_set_width(_recents_cont, LV_PCT(100));
    lv_obj_set_height(_recents_cont, us(30));
    lv_obj_set_style_pad_all(_recents_cont, 0, 0);
    lv_obj_set_style_border_width(_recents_cont, 0, 0);
    lv_obj_set_style_bg_opa(_recents_cont, 0, 0);
    lv_obj_set_flex_flow(_recents_cont, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(_recents_cont, us(4), 0);
    lv_obj_clear_flag(_recents_cont, LV_OBJ_FLAG_SCROLLABLE);
    allow_press_grow(_recents_cont);
    rebuildRecents();

    // --- Throw / Close ---
    lv_obj_t* action_cont = lv_obj_create(body);
    lv_obj_set_width(action_cont, LV_PCT(100));
    lv_obj_set_height(action_cont, us(38));
    lv_obj_set_style_pad_all(action_cont, 0, 0);
    lv_obj_set_style_border_width(action_cont, 0, 0);
    lv_obj_set_style_bg_opa(action_cont, 0, 0);
    lv_obj_set_flex_flow(action_cont, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(action_cont, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_clear_flag(action_cont, LV_OBJ_FLAG_SCROLLABLE);
    allow_press_grow(action_cont);

    _btn_throw = lv_btn_create(action_cont);
    lv_obj_set_flex_grow(_btn_throw, 1);
    lv_obj_set_height(_btn_throw, us(35));
    lv_obj_set_style_shadow_width(_btn_throw, 0, 0);
    lv_obj_t* throw_lbl = lv_label_create(_btn_throw);
    lv_label_set_text(throw_lbl, "Throw");
    lv_obj_center(throw_lbl);
    lv_obj_set_user_data(_btn_throw, (void*)1);
    lv_obj_add_event_cb(_btn_throw, action_event_cb, LV_EVENT_CLICKED, this);

    _btn_close = lv_btn_create(action_cont);
    lv_obj_set_flex_grow(_btn_close, 1);
    lv_obj_set_height(_btn_close, us(35));
    lv_obj_set_style_shadow_width(_btn_close, 0, 0);
    lv_obj_t* close_lbl = lv_label_create(_btn_close);
    lv_label_set_text(close_lbl, "Close");
    lv_obj_center(close_lbl);
    lv_obj_set_user_data(_btn_close, (void*)0);
    lv_obj_add_event_cb(_btn_close, action_event_cb, LV_EVENT_CLICKED, this);

    updateButtonStyles();

    // --- Status ---
    _status_lbl = lv_label_create(body);
    lv_label_set_text(_status_lbl, "--");
    lv_obj_set_style_text_font(_status_lbl, &overpass_13, 0);
    lv_obj_set_style_text_color(_status_lbl, tc(TC_TEXT_HINT), 0);
    lv_obj_set_width(_status_lbl, LV_PCT(100));
    lv_obj_set_style_text_align(_status_lbl, LV_TEXT_ALIGN_CENTER, 0);

}

AccessoriesUI::~AccessoriesUI() {
    if (_fetch) lv_timer_delete(_fetch);
    if (_routeFetch) lv_timer_delete(_routeFetch);
    if (_started) lv_timer_delete(_started);
    close_screen(_keypad);
    close_screen(_address.root);
    if (_container) lv_obj_del(_container);
}

void AccessoriesUI::sendCommand(bool thrown) {
    const char* txt = lv_textarea_get_text(_textarea);
    if (!txt || strlen(txt) == 0) return;
    uint16_t addr = (uint16_t)atoi(txt);
    if (addr < 1 || addr > 2044) return;

    if (thrown) _dccex.activateLinearAccessory(addr);
    else        _dccex.deactivateLinearAccessory(addr);

    _lastAddr  = addr;
    _lastState = thrown ? 1 : 0;
    addRecent(addr);
    updateStatus(thrown, addr);
    updateButtonStyles();
}

void AccessoriesUI::addRecent(uint16_t addr) {
    for (int i = 0; i < _recentCount; i++) {
        if (_recents[i] == addr) {
            for (int j = i; j < _recentCount - 1; j++) _recents[j] = _recents[j + 1];
            _recentCount--;
            break;
        }
    }
    if (_recentCount == MAX_RECENTS) _recentCount--;
    for (int i = _recentCount; i > 0; i--) _recents[i] = _recents[i - 1];
    _recents[0] = addr;
    _recentCount++;
    rebuildRecents();
}

void AccessoriesUI::rebuildRecents() {
    lv_obj_clean(_recents_cont);
    if (_recentCount == 0) {
        lv_obj_t* lbl = lv_label_create(_recents_cont);
        lv_label_set_text(lbl, "No recent addresses");
        lv_obj_set_style_text_font(lbl, &overpass_13, 0);
        lv_obj_set_style_text_color(lbl, tc(TC_TEXT_MUTED), 0);
        return;
    }
    for (int i = 0; i < _recentCount; i++) {
        lv_obj_t* chip = lv_btn_create(_recents_cont);
        lv_obj_set_size(chip, LV_SIZE_CONTENT, us(28));
        lv_obj_set_style_pad_hor(chip, us(10), 0);
        lv_obj_set_style_pad_ver(chip, 0, 0);
        lv_obj_set_style_bg_color(chip, tc(TC_SURFACE_RAISED), 0);
        lv_obj_set_style_shadow_width(chip, 0, 0);
        lv_obj_set_style_bg_color(chip, tc(TC_BORDER_STRONG), LV_STATE_PRESSED);
        lv_obj_t* lbl = lv_label_create(chip);
        lv_label_set_text_fmt(lbl, "%d", _recents[i]);
        lv_obj_set_style_text_font(lbl, &overpass_13, 0);
        lv_obj_center(lbl);
        lv_obj_set_user_data(chip, (void*)(uintptr_t)_recents[i]);
        lv_obj_add_event_cb(chip, chip_event_cb, LV_EVENT_CLICKED, this);
    }
}

void AccessoriesUI::updateStatus(bool thrown, uint16_t addr) {
    if (!_status_lbl) return;
    lv_label_set_text_fmt(_status_lbl, "%s  #%d", thrown ? "Thrown" : "Closed", addr);
    lv_obj_set_style_text_color(_status_lbl,
        tc(thrown ? TC_WARN : TC_ACCENT), 0);
}

void AccessoriesUI::updateButtonStyles() {
    bool thrown = (_lastState == 1);
    bool closed = (_lastState == 0);

    if (thrown) set_btn_tone(_btn_throw, TC_WARN);
    else        set_btn_color(_btn_throw, tc(TC_SURFACE_RAISED), tc(TC_TEXT_PRIMARY));
    if (closed) set_btn_tone(_btn_close, TC_ACCENT);
    else        set_btn_color(_btn_close, tc(TC_SURFACE_RAISED), tc(TC_TEXT_PRIMARY));
}

void AccessoriesUI::queryStatus(uint16_t addr) {
    _pendingQueryAddr = addr;
    fetchList();
}

// ── The Command Station's turnouts ───────────────────────────────────────────

// Name given to a turnout that the Command Station keeps hidden
static const char* const HIDDEN = "\x01";

static Turnout* firstUnnamed() {
    for (Turnout* t = Turnout::getFirst(); t; t = t->getNext())
        if (!t->getName()) return t;
    return nullptr;
}

void AccessoriesUI::setConnected(bool) {
    if (_fetch) lv_timer_delete(_fetch);
    _fetch = nullptr;
    _listReady = false; // turnouts may have moved while we were away
    if (_routeFetch) lv_timer_delete(_routeFetch);
    _routeFetch = nullptr;
    _routesReady = false;
    fetchList();
    if (_showRoutes) fetchRoutes();
}

// Gets the list once per connection. After that the library keeps it up to date.
void AccessoriesUI::fetchList() {
    if (_fetch) return;
    if (_listReady || !csIsConnected) { endFetch(_listReady); return; }
    _dccex.refreshTurnoutList(); // only clears it: getLists() does the asking
    _fetched = -1;
    _waits = 0;
    _loading = true;
    showList();
    _fetch = lv_timer_create([](lv_timer_t* t) { ((AccessoriesUI*)lv_timer_get_user_data(t))->fetchStep(); }, 50, this);
}

void AccessoriesUI::fetchStep() {
    _dccex.getLists(false, true, false, false);
    int named = 0;
    Turnout* extra = nullptr; // first one whose ID is already in the list
    for (Turnout* t = Turnout::getFirst(); t; t = t->getNext()) {
        if (!extra && Turnout::getById(t->getId()) != t) extra = t;
        if (t->getName()) named++;
    }
    if (!Turnout::getFirst()) {
        if (_dccex.receivedTurnoutList()) endFetch(true); // there are none
        else if (++_waits > 60) endFetch(false);          // 3 s with no reply
        return;
    }

    // The reply for a hidden turnout is <jT id X>, which the library takes for a
    // new list: it adds "id" and "X" as turnouts and stops asking for names.
    bool carryOn = false;
    if (extra) {
        const int hidden = extra->getId();
        while (extra) {
            Turnout* next = extra->getNext();
            delete extra; // also takes it out of the list
            extra = next;
        }
        if (Turnout* t = Turnout::getById(hidden)) t->setName(HIDDEN);
        carryOn = true;
    } else if (named != _fetched) {
        _fetched = named;
        _waits = 0;
    } else if (++_waits > 20) {
        // A second without a reply: show it by number instead
        if (Turnout* t = firstUnnamed()) t->setName("");
        carryOn = true;
    }

    Turnout* next = firstUnnamed();
    if (!next) { endFetch(true); return; }
    if (carryOn) {
        _waits = 0;
        char cmd[16];
        snprintf(cmd, sizeof(cmd), "J T %d", next->getId());
        _dccex.sendCommand(cmd);
    }
}

void AccessoriesUI::endFetch(bool ready) {
    if (_fetch) lv_timer_delete(_fetch);
    _fetch = nullptr;
    _listReady = ready;
    _loading = false;
    showList();

    if (_pendingQueryAddr == 0 || !_address.root) return;
    Turnout* t = ready ? Turnout::getById(_pendingQueryAddr) : nullptr;
    if (t) {
        receivedTurnoutAction(_pendingQueryAddr, t->getThrown());
    } else {
        lv_label_set_text(_status_lbl, "State not known");
        lv_obj_set_style_text_color(_status_lbl, tc(TC_TEXT_HINT), 0);
    }
}

void AccessoriesUI::setView(bool routes) {
    _showRoutes = routes;
    set_btn_tone(_viewBtn[routes], TC_ACCENT);
    set_btn_color(_viewBtn[!routes], tc(TC_SURFACE_RAISED), tc(TC_TEXT_PRIMARY));
    lv_obj_scroll_to_y(_list, 0, LV_ANIM_OFF);
    if (routes) fetchRoutes();
    else        showList();
}

void AccessoriesUI::clearList() {
    if (_started) lv_timer_delete(_started);
    _started = nullptr;
    _matrix = nullptr;
    lv_obj_clean(_list); // before the texts it uses are replaced
    _ids.clear();
    _texts.clear();
    _map.clear();
    _map2.clear();
    if (_showRoutes && csIsConnected) lv_obj_clear_flag(_footer, LV_OBJ_FLAG_HIDDEN);
    else                              lv_obj_add_flag(_footer, LV_OBJ_FLAG_HIDDEN);
}

void AccessoriesUI::addReload() {
    make_wide_btn(_list, "Reload list", [](lv_event_t* e) {
        AccessoriesUI* ui = (AccessoriesUI*)lv_event_get_user_data(e);
        // Later: reloading deletes this button
        lv_async_call([](void* p) { if (accUI.get() == p) accUI->reload(); }, ui);
    }, this);
}

// Buttons for some of _texts. One widget for them all, to save memory.
lv_obj_t* AccessoriesUI::addMatrix(std::vector<const char*>& map, size_t first, size_t count, int columns, int height) {
    const int rows = (count + columns - 1) / columns;
    for (int i = 0; i < rows * columns; i++) {
        if (i && i % columns == 0) map.push_back("\n");
        map.push_back(i < (int)count ? _texts[first + i].c_str() : " ");
    }
    map.push_back("");

    lv_obj_t* m = lv_buttonmatrix_create(_list);
    lv_obj_set_size(m, LV_PCT(100), rows * height + (rows - 1) * SCREEN_GAP);
    lv_obj_set_style_bg_opa(m, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(m, 0, 0);
    lv_obj_set_style_pad_all(m, 0, 0);
    lv_obj_set_style_pad_gap(m, SCREEN_GAP, 0);
    style_key_matrix(m, TC_SURFACE_RAISED);
    lv_obj_set_style_text_align(m, LV_TEXT_ALIGN_CENTER, LV_PART_ITEMS);
    lv_obj_set_style_text_font(m, ui_font_default(), LV_PART_ITEMS);
    lv_buttonmatrix_set_map(m, map.data());
    // On release, so that scrolling the list can't work one
    lv_buttonmatrix_set_button_ctrl_all(m, (lv_buttonmatrix_ctrl_t)(LV_BUTTONMATRIX_CTRL_CLICK_TRIG | LV_BUTTONMATRIX_CTRL_NO_REPEAT));
    for (int i = count; i < rows * columns; i++) lv_buttonmatrix_set_button_ctrl(m, i, LV_BUTTONMATRIX_CTRL_HIDDEN);
    return m;
}

void AccessoriesUI::showList() {
    if (_showRoutes) { showRouteList(); return; }
    clearList();
    if (!_listReady) {
        make_note(_list, !csIsConnected ? "Not connected to the Command Station."
                        : _loading ? "Getting the list..."
                        : "The Command Station didn't send its list.");
        if (csIsConnected && !_loading) addReload();
        return;
    }

    const int width = (TFT_WIDTH - 2 * SCREEN_MARGIN - SCREEN_GAP) / 2;
    for (Turnout* t = Turnout::getFirst(); t; t = t->getNext()) {
        String name = t->getName() ? t->getName() : "";
        if (name == HIDDEN) continue;
        if (name.isEmpty()) name = "Turnout " + String(t->getId());
        _ids.push_back(t->getId());
        _texts.push_back(fit_text(name, ui_font_default(), width - 8) + (t->getThrown() ? "\nThrown" : "\nClosed"));
    }
    if (_ids.empty()) {
        make_note(_list, "The Command Station has no turnouts set up. You can still work them by address.");
        addReload();
        return;
    }

    _matrix = addMatrix(_map, 0, _ids.size(), 2, SCREEN_ROW + 10);
    const lv_style_selector_t ON = (lv_style_selector_t)LV_PART_ITEMS | LV_STATE_CHECKED;
    lv_obj_set_style_bg_color(_matrix, tc_tint(TC_WARN), ON);
    lv_obj_set_style_border_color(_matrix, tc(TC_WARN), ON);
    lv_obj_set_style_text_color(_matrix, tc(TC_WARN), ON);
    for (Turnout* t = Turnout::getFirst(); t; t = t->getNext()) showTurnout(t->getId(), t->getThrown());

    lv_obj_add_event_cb(_matrix, [](lv_event_t* e) {
        // Letting go at the end of a scroll also counts as a click here
        if (lv_indev_get_scroll_obj(lv_indev_active())) return;
        AccessoriesUI* ui = (AccessoriesUI*)lv_event_get_user_data(e);
        const uint32_t i = lv_buttonmatrix_get_selected_button((lv_obj_t*)lv_event_get_current_target(e));
        if (i >= ui->_ids.size()) return;
        Turnout* t = Turnout::getById(ui->_ids[i]);
        if (!t) return;
        // The button changes when the Command Station confirms it
        if (t->getThrown()) ui->_dccex.closeTurnout(t->getId());
        else                ui->_dccex.throwTurnout(t->getId());
    }, LV_EVENT_VALUE_CHANGED, this);
    addReload();
}

void AccessoriesUI::reload() {
    if (_showRoutes) {
        _routesReady = false;
        fetchRoutes();
        return;
    }
    if (_fetch) return;
    _listReady = false;
    fetchList();
}

void AccessoriesUI::showTurnout(int id, bool thrown) {
    if (!_matrix) return;
    for (size_t i = 0; i < _ids.size(); i++) {
        if (_ids[i] != id) continue;
        // Same length, so the matrix's pointer to the text stays good
        String& text = _texts[i];
        const char* state = thrown ? "Thrown" : "Closed";
        for (int c = 0; c < 6; c++) text.setCharAt(text.length() - 6 + c, state[c]);
        if (thrown) lv_buttonmatrix_set_button_ctrl(_matrix, i, LV_BUTTONMATRIX_CTRL_CHECKED);
        else        lv_buttonmatrix_clear_button_ctrl(_matrix, i, LV_BUTTONMATRIX_CTRL_CHECKED);
        lv_obj_invalidate(_matrix);
    }
}

// ── Routes and automations ───────────────────────────────────────────────────

static Route* unnamedRoute() {
    for (Route* r = Route::getFirst(); r; r = r->getNext())
        if (!r->getName()) return r;
    return nullptr;
}

void AccessoriesUI::fetchRoutes() {
    if (_routeFetch) return;
    if (_routesReady || !csIsConnected) { showList(); return; }
    _dccex.refreshRouteList(); // only clears it
    // Not getLists(), which would wait for the turnouts first
    _dccex.sendCommand("J A");
    _routeNamed = -1;
    _routeWaits = 0;
    _routeFetch = lv_timer_create([](lv_timer_t* t) { ((AccessoriesUI*)lv_timer_get_user_data(t))->routeStep(); }, 50, this);
    showList();
}

void AccessoriesUI::routeStep() {
    if (!Route::getFirst()) {
        if (_dccex.receivedRouteList()) endRoutes(true); // there are none
        else if (++_routeWaits > 60) endRoutes(false);   // 3 s with no reply
        return;
    }
    Route* next = unnamedRoute();
    if (!next) { endRoutes(true); return; }

    int named = 0;
    for (Route* r = Route::getFirst(); r; r = r->getNext()) if (r->getName()) named++;
    if (named != _routeNamed) {
        _routeNamed = named;
        _routeWaits = 0;
    } else if (++_routeWaits > 20) {
        // A second without a reply: show it by number, and carry on
        _routeWaits = 0;
        next->setName("");
        next = unnamedRoute();
        if (!next) return;
        char cmd[16];
        snprintf(cmd, sizeof(cmd), "J A %d", next->getId());
        _dccex.sendCommand(cmd);
    }
}

void AccessoriesUI::endRoutes(bool ready) {
    lv_timer_delete(_routeFetch);
    _routeFetch = nullptr;
    _routesReady = ready;
    showList();
}

void AccessoriesUI::showRouteList() {
    clearList();
    if (!_routesReady) {
        make_note(_list, !csIsConnected ? "Not connected to the Command Station."
                         : _routeFetch ? "Getting the list..."
                         : "The Command Station didn't send its list.");
        if (csIsConnected && !_routeFetch) addReload();
        return;
    }

    size_t routes = 0;
    for (bool automations : { false, true }) {
        for (Route* r = Route::getFirst(); r; r = r->getNext()) {
            if ((r->getType() == RouteTypeAutomation) != automations) continue;
            String name = r->getName() ? r->getName() : "";
            if (name.isEmpty()) name = "Route " + String(r->getId());
            _ids.push_back(r->getId());
            _texts.push_back(fit_text(name, ui_font_default(), TFT_WIDTH - 2 * SCREEN_MARGIN - 16));
        }
        if (!automations) routes = _ids.size();
    }
    _routeCount = routes;
    if (_ids.empty()) {
        make_note(_list, "The Command Station has no routes. They are set up in its EX-RAIL file, myAutomation.h.");
        addReload();
        return;
    }
    if (routes) {
        make_heading(_list, "Routes");
        lv_obj_add_event_cb(addMatrix(_map, 0, routes, 1, SCREEN_ROW), [](lv_event_t* e) {
            ((AccessoriesUI*)lv_event_get_user_data(e))->tapRoute((lv_obj_t*)lv_event_get_current_target(e), 0);
        }, LV_EVENT_VALUE_CHANGED, this);
    }
    if (routes < _ids.size()) {
        make_heading(_list, "Automations: these drive a loco");
        lv_obj_add_event_cb(addMatrix(_map2, routes, _ids.size() - routes, 1, SCREEN_ROW), [](lv_event_t* e) {
            AccessoriesUI* ui = (AccessoriesUI*)lv_event_get_user_data(e);
            ui->tapRoute((lv_obj_t*)lv_event_get_current_target(e), ui->_routeCount);
        }, LV_EVENT_VALUE_CHANGED, this);
    }
    addReload();
}

void AccessoriesUI::tapRoute(lv_obj_t* matrix, size_t first) {
    // Letting go at the end of a scroll also counts as a click here
    if (lv_indev_get_scroll_obj(lv_indev_active())) return;
    const uint32_t button = lv_buttonmatrix_get_selected_button(matrix);
    if (first + button >= _ids.size()) return;
    Route* r = Route::getById(_ids[first + button]);
    if (!r) return;
    const String& name = _texts[first + button];

    if (r->getType() == RouteTypeAutomation) {
        const uint16_t loco = locoUI ? locoUI->address() : 0;
        if (loco == 0) {
            Popup p = make_popup("Pick a loco first", (name + " drives a loco by itself. Select one on the Loco tab, then come back.").c_str());
            popup_button(p, "OK", TC_TEXT_PRIMARY, nullptr, nullptr);
            return;
        }
        _runId = r->getId();
        _runLoco = loco;
        const String title = "Run with loco " + String(loco) + "?";
        Popup p = make_popup(title.c_str(), (name + " will drive it by itself. To end that, use Stop scripts: STOP only stops the loco until the script moves it again.").c_str());
        popup_button(p, "Cancel", TC_TEXT_PRIMARY, nullptr, nullptr);
        popup_button(p, "Run", TC_ACCENT, [](lv_event_t*) {
            if (accUI) accUI->_dccex.handOffLoco(accUI->_runLoco, accUI->_runId);
        }, nullptr);
        return;
    }

    _dccex.startRoute(r->getId());
    // Lit for a moment, to show that it was sent
    if (_started) lv_timer_delete(_started);
    lv_buttonmatrix_clear_button_ctrl_all(matrix, LV_BUTTONMATRIX_CTRL_CHECKED);
    lv_buttonmatrix_set_button_ctrl(matrix, button, LV_BUTTONMATRIX_CTRL_CHECKED);
    _startedMatrix = matrix;
    _started = lv_timer_create([](lv_timer_t* t) {
        AccessoriesUI* ui = (AccessoriesUI*)lv_timer_get_user_data(t);
        lv_buttonmatrix_clear_button_ctrl_all(ui->_startedMatrix, LV_BUTTONMATRIX_CTRL_CHECKED);
        lv_timer_delete(t);
        ui->_started = nullptr;
    }, 1500, this);
}

// ── By address ───────────────────────────────────────────────────────────────

void AccessoriesUI::textarea_event_cb(lv_event_t* e) {
    AccessoriesUI* ui = (AccessoriesUI*)lv_event_get_user_data(e);
    if (ui->_keypad) return;
    ui->_keypad = open_keypad("Turnout", "Turnout address", 1, 2044,
        [ui](uint32_t addr) { ui->_keypad = nullptr; ui->selectAddress(addr); },
        [ui]() { ui->_keypad = nullptr; });
    lv_obj_clear_state(ui->_textarea, LV_STATE_FOCUSED);
}

void AccessoriesUI::selectAddress(uint16_t addr) {
    char buf[8];
    snprintf(buf, sizeof(buf), "%d", addr);
    lv_textarea_set_text(_textarea, buf);
    _lastState = -1;
    updateButtonStyles();
    queryStatus(addr);
}

void AccessoriesUI::action_event_cb(lv_event_t* e) {
    AccessoriesUI* ui = (AccessoriesUI*)lv_event_get_user_data(e);
    int action = (int)(uintptr_t)lv_obj_get_user_data((lv_obj_t*)lv_event_get_current_target(e));
    ui->sendCommand(action == 1);
}

void AccessoriesUI::chip_event_cb(lv_event_t* e) {
    AccessoriesUI* ui = (AccessoriesUI*)lv_event_get_user_data(e);
    uint16_t addr = (uint16_t)(uintptr_t)lv_obj_get_user_data((lv_obj_t*)lv_event_get_current_target(e));
    ui->selectAddress(addr);
}

void AccessoriesUI::receivedTurnoutAction(int id, bool thrown) {
    showTurnout(id, thrown);
    if (id != _pendingQueryAddr || !_address.root) return;
    _lastState = thrown ? 1 : 0;
    _lastAddr  = (uint16_t)id;
    updateButtonStyles();
    updateStatus(thrown, (uint16_t)id);
}
