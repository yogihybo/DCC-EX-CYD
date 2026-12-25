// LocoUI core: loco state, driving, STOP, connection handling and the layout of
// the Loco tab. The dial, functions and selection menu have their own files.
#include "LocoUI.h"
#include "Theme.h"
#include "Screens.h"
#include <Settings.h>
#include <WiFi.h>

extern volatile bool csIsConnected;

// Whether we've had a connection since power-on; decides which offline message fits
static bool everConnected = false;
static uint32_t offlineSince = 0; // power-on, or when the connection was lost

LocoUI::LocoUI(DCCEXProtocol& dccex, Locos& locos, lv_obj_t* parent)
    : _dccex(dccex), _locos(locos), _connected(csIsConnected) {

    everConnected |= _connected;

    _container = lv_obj_create(parent);
    lv_obj_set_size(_container, LV_PCT(100), LV_PCT(100));
    lv_obj_align(_container, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_pad_all(_container, 0, 0);
    lv_obj_set_style_border_width(_container, 0, 0);
    lv_obj_set_style_radius(_container, 0, 0);
    lv_obj_clear_flag(_container, LV_OBJ_FLAG_SCROLLABLE);

    _offlineTimer = lv_timer_create([](lv_timer_t* t) {
        LocoUI* ui = (LocoUI*)lv_timer_get_user_data(t);
        if (!ui->_offlinePanel || offlineReason() == ui->_offlineShown) return;
        lv_obj_del(ui->_offlinePanel);
        ui->_offlinePanel = nullptr;
        ui->showOfflinePanel();
    }, 1000, this);
    _sendTimer = lv_timer_create([](lv_timer_t* t) {
        ((LocoUI*)lv_timer_get_user_data(t))->sendSpeed();
    }, 20, this);

    refresh();
}

LocoUI::~LocoUI() {
    if (_speedUnsent) sendNow(_loco.speed);
    lv_timer_delete(_offlineTimer);
    lv_timer_delete(_sendTimer);
    closeFunctionGrid();
    closeMenu();
    delete _consistUI;
    delete _activeLoco;
    _activeLoco = nullptr;
    if (_container) lv_obj_del(_container);
}

// Rebuilds the tab for whichever loco or consist is now current.
void LocoUI::refresh() {
    closeFunctionGrid();
    releaseHeldFunction();
    _heldFn = -1;

    // Pass on a speed change made just before switching away
    if (_speedUnsent) sendNow(_loco.speed);
    _lastLocalSpeedMs = 0;

    closeMenu();
    lv_obj_clean(_container);
    _fnButtons.clear();
    _fns.clear();
    _speedArc = _speedScale = _speedLabel = _stateLabel = nullptr;
    _dirBtn[0] = _dirBtn[1] = _stopBtn = _fnBadge = _toast = _offlinePanel = nullptr;
    _shownState = -1;
    _groupsDoc.reset();

    uint16_t newAddr = (uint16_t)_locos;

    if (_activeConsist && newAddr != _loco.address) {
        // Navigated away — stop and release the consist
        sendNow(0);
        _dccex.deleteCSConsist(_activeConsist);
        _activeConsist = nullptr;
    }

    if (_loco.address != newAddr) {
        _loco = {};
        _loco.address = newAddr;
        _stopped = false;
    }

    delete _activeLoco;
    _activeLoco = nullptr;
    // Also for a consist's lead loco: the library only reports locos it has a record of
    if (_loco.address != 0)
        _activeLoco = new Loco(_loco.address, LocoSourceEntry);

    buildControlScreen();

    if (_loco.address != 0) {
        Serial.printf("[DCC] %s (%d) acquired\n", _locoName.c_str(), _loco.address);
        requestState();
    }
}

// ── State from the command station ───────────────────────────────────────────

// Asks for the loco's current speed, direction and functions. This only reads:
// taking over (or coming back to) a moving loco must never change its speed.
void LocoUI::requestState() {
    if (!_connected || _loco.address == 0) return;
    char cmd[12];
    snprintf(cmd, sizeof(cmd), "t %d", _loco.address);
    _dccex.sendCommand(cmd);
    _lastLocalSpeedMs = 0;
    _awaitStateSince = millis() | 1;
}

void LocoUI::onLocoUpdate(Loco* loco) {
    if (!loco || loco->getAddress() != _loco.address) return;
    _awaitStateSince = 0;

    // Ignore stale echoes while the user is actively changing speed
    bool localHold = _lastLocalSpeedMs && (millis() - _lastLocalSpeedMs) < SPEED_LOCAL_HOLD_MS;
    bool forward = (loco->getDirection() == Direction::Forward);
    int speed = localHold ? _loco.speed : loco->getSpeed();

    if (speed != _loco.speed || forward != _loco.direction) {
        _loco.speed = speed;
        _loco.direction = forward;
        if (speed != 0) _stopped = false;
        showSpeed();
    }

    for (int i = 0; i < (int)_fns.size(); i++) {
        uint8_t fn = _fns[i].fn;
        if (fn > 28) continue; // broadcasts only carry F0-F28
        bool on = loco->isFunctionOn(fn);
        if (_loco.functions.test(fn) == on) continue;
        _loco.functions.set(fn, on);
        for (int j = i; j < (int)_fns.size(); j++)
            if (_fns[j].fn == fn) showFunction(j);
    }
}

void LocoUI::onConsistUpdate(int leadLoco, CSConsist* consist) {
    if (!_activeConsist || _activeConsist != consist) return;
    if (_lastLocalSpeedMs && (millis() - _lastLocalSpeedMs) < SPEED_LOCAL_HOLD_MS) return;
    int speed = consist->getSpeed();
    if (speed == _loco.speed) return;
    _loco.speed = speed;
    if (speed != 0) _stopped = false;
    showSpeed();
}

void LocoUI::setConnected(bool connected) {
    if (connected == _connected) return;
    _connected = connected;
    if (connected) {
        everConnected = true;
        if (_offlinePanel) { lv_obj_del(_offlinePanel); _offlinePanel = nullptr; }
        releaseHeldFunction(); // a horn held as the link dropped must not stay on
        requestState();
    } else {
        offlineSince = millis();
        _speedUnsent = false;
        closeFunctionGrid();
        closeMenu(); // so the warning can be seen
        showOfflinePanel();
    }
}

// ── Driving ──────────────────────────────────────────────────────────────────

// False while there is nothing to drive, or until we know how fast the loco is
// already going (otherwise the first nudge would jump it from 80 to 1).
bool LocoUI::canDrive() {
    if (_loco.address == 0 || !_connected) return false;
    if (_awaitStateSince && millis() - _awaitStateSince < STATE_TIMEOUT_MS) return false;
    _awaitStateSince = 0;
    return true;
}

void LocoUI::setSpeed(int speed) {
    _loco.speed = constrain(speed, 0, 126);
    if (_loco.speed != 0) _stopped = false;
    _lastLocalSpeedMs = millis() | 1;

    _speedUnsent = true;
    sendSpeed();
    showSpeed();
}

// Sends the dial's speed, at most every SEND_GAP_MS. Used instead of the
// library's setThrottle(), which drops a change back to the speed it last heard
// from the Command Station: a quick 0-5-0 left the train running at 5.
void LocoUI::sendSpeed() {
    if (_speedUnsent && millis() - _lastSentMs >= SEND_GAP_MS) sendNow(_loco.speed);
}

// Sends a throttle command immediately. For a consist this goes to the lead loco.
// Speed -1 is a DCC emergency stop.
void LocoUI::sendNow(int speed) {
    if (!_connected || _loco.address == 0) return;
    char cmd[20];
    snprintf(cmd, sizeof(cmd), "t %d %d %d", _loco.address, speed, _loco.direction ? 1 : 0);
    _dccex.sendCommand(cmd);
    _speedUnsent = false;
    _lastSentMs = millis();
}

void LocoUI::nudgeSpeed(int delta) {
    if (!canDrive()) return;
    setSpeed(_loco.speed + delta);
}

void LocoUI::stopLoco() {
    if (_loco.address == 0 || !_connected) return;
    _awaitStateSince = 0;
    sendNow(-1);
    // Speed 0 follows shortly after, in place of any higher speed not yet sent
    _stopped = true;
    setSpeed(0);
}

void LocoUI::stopAll() {
    if (!_connected) return;
    _dccex.emergencyStop();
    Serial.println("[DCC] Emergency stop: all locos");
    showToast("All trains stopped");
}

// ── Display updates ──────────────────────────────────────────────────────────

void LocoUI::showSpeed() {
    set_header_loco(_loco.address, _loco.speed, _loco.direction);
    if (!_speedArc) return;

    lv_arc_set_value(_speedArc, _loco.speed);
    moveNeedle();
    if (_loco.address == 0) return;

    lv_label_set_text_fmt(_speedLabel, "%d", _loco.speed);

    // The rest rarely changes. Redrawing it at every step makes dragging jerky.
    const int shown = (_stopped ? 1 : 0) | (_loco.speed ? 2 : 0) | (_loco.direction ? 4 : 0);
    if (shown == _shownState) return;
    _shownState = shown;

    const char* state = _loco.speed ? (_loco.direction ? "Forward" : "Reverse")
                                    : (_stopped ? "Stopped" : "Ready");
    lv_label_set_text(_stateLabel, state);
    ThemeColor color = _stopped ? TC_DANGER_TEXT
                     : (_loco.speed && !_loco.direction) ? TC_WARN : TC_TEXT_SECONDARY;
    lv_obj_set_style_text_color(_stateLabel, tc(color), 0);

    // STOP becomes an outline once pressed
    lv_obj_set_style_bg_color(_stopBtn, tc(_stopped ? TC_DANGER_BG : TC_DANGER), 0);
    lv_obj_set_style_border_width(_stopBtn, _stopped ? 2 : 0, 0);
    lv_obj_set_style_text_color(_stopBtn, _stopped ? tc(TC_DANGER_TEXT) : lv_color_white(), 0);

    showDirection();
}

void LocoUI::showDirection() {
    for (int i = 0; i < 2; i++) {
        bool selected = (_loco.direction == (i == 1));
        lv_obj_set_style_bg_opa(_dirBtn[i], selected ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
        set_btn_tone(_dirBtn[i], i ? TC_ACCENT : TC_WARN);
        lv_obj_set_style_border_width(_dirBtn[i], selected ? 1 : 0, 0);
        // The other direction is greyed while moving: it can't be chosen
        if (!selected)
            lv_obj_set_style_text_color(_dirBtn[i], tc(_loco.speed ? TC_TEXT_MUTED : TC_TEXT_PRIMARY), 0);
    }
}

void LocoUI::showToast(const char* text) {
    if (_toast) lv_obj_del(_toast);
    lv_obj_t* parent = _gridScreen ? _gridScreen : _container;
    _toast = lv_label_create(parent);
    lv_label_set_text(_toast, text);
    lv_obj_set_style_text_font(_toast, &overpass_13, 0);
    lv_obj_set_style_text_color(_toast, tc(TC_BG), 0);
    lv_obj_set_style_bg_color(_toast, tc(TC_TEXT_PRIMARY), 0);
    lv_obj_set_style_bg_opa(_toast, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(_toast, 10, 0);
    lv_obj_set_style_pad_all(_toast, 10, 0);
    lv_obj_align(_toast, LV_ALIGN_BOTTOM_MID, 0, -(LAYOUT.barH + LAYOUT.barPad + LAYOUT.gap));
    lv_obj_add_event_cb(_toast, [](lv_event_t* e) {
        ((LocoUI*)lv_event_get_user_data(e))->_toast = nullptr;
    }, LV_EVENT_DELETE, this);
    lv_obj_delete_delayed(_toast, 1800);
}

LocoUI::Offline LocoUI::offlineReason() {
    if (!Settings.CS.valid()) return Offline::NO_SETUP;
    if (millis() - offlineSince < OFFLINE_TIMEOUT_MS) return Offline::WAITING;
    return WiFi.status() == WL_CONNECTED ? Offline::NO_ANSWER : Offline::NO_WIFI;
}

void LocoUI::showOfflinePanel() {
    if (_connected || _offlinePanel || _loco.address == 0) return;
    _offlineShown = offlineReason();

    // Covers the tab, so nothing underneath can be pressed
    _offlinePanel = lv_obj_create(_container);
    lv_obj_set_size(_offlinePanel, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_opa(_offlinePanel, LV_OPA_70, 0);
    lv_obj_set_style_border_width(_offlinePanel, 0, 0);
    lv_obj_set_style_radius(_offlinePanel, 0, 0);
    lv_obj_set_style_pad_all(_offlinePanel, 0, 0);
    lv_obj_clear_flag(_offlinePanel, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* card = make_ui_panel(_offlinePanel);
    lv_obj_set_width(card, LV_PCT(88));
    lv_obj_set_height(card, LV_SIZE_CONTENT);
    lv_obj_center(card);
    lv_obj_set_style_bg_color(card, tc(TC_DANGER_BG), 0);
    lv_obj_set_style_border_color(card, tc(TC_DANGER), 0);
    lv_obj_set_style_border_width(card, 2, 0);
    lv_obj_set_style_pad_all(card, 14, 0);
    lv_obj_set_style_pad_row(card, 10, 0);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);

    auto addLine = [card](const char* text, const lv_font_t* font, ThemeColor color) {
        lv_obj_t* lbl = lv_label_create(card);
        lv_obj_set_width(lbl, LV_PCT(100));
        lv_label_set_text(lbl, text);
        lv_obj_set_style_text_font(lbl, font, 0);
        lv_obj_set_style_text_color(lbl, tc(color), 0);
        lv_obj_set_style_text_align(lbl, LV_TEXT_ALIGN_CENTER, 0);
    };
    if (everConnected) {
        addLine(LV_SYMBOL_WARNING "  Connection lost", ui_font_default(), TC_DANGER_TEXT);
        addLine("Your train may still be moving. This throttle can't stop it.",
                &overpass_13, TC_TEXT_PRIMARY);
    } else {
        addLine("Not connected", ui_font_default(), TC_DANGER_TEXT);
    }

    const char* reason = everConnected ? "Reconnecting..." : "Waiting for the command station...";
    switch (_offlineShown) {
        case Offline::WAITING:   break;
        case Offline::NO_SETUP:  reason = "WiFi isn't set up. Open Set, then WiFi setup."; break;
        case Offline::NO_WIFI:   reason = "Can't join the WiFi network. Still trying."; break;
        case Offline::NO_ANSWER: reason = "The command station isn't answering. Still trying."; break;
    }
    addLine(reason, &overpass_13, everConnected ? TC_TEXT_SECONDARY : TC_TEXT_PRIMARY);

    // Waited long enough: offer a way out
    if (_offlineShown != Offline::WAITING)
        make_wide_btn(card, _activeConsist ? "Release consist" : "Release loco", [](lv_event_t* e) {
            ((LocoUI*)lv_event_get_user_data(e))->releaseLoco();
        }, this);
}

// ── Layout ───────────────────────────────────────────────────────────────────

void LocoUI::buildControlScreen() {
    const bool haveLoco = _loco.address != 0;
    const int W = lv_display_get_horizontal_resolution(lv_display_get_default());
    const int midX = LAYOUT.margin + LAYOUT.btn + LAYOUT.gap;
    const int midW = W - 2 * midX;

    {
        // Only needed while reading; freed before most of the widgets are built
        DynamicJsonDocument locoDoc(0);
        char path[32];
        snprintf(path, sizeof(path), "/locos/%d.json", _loco.address);
        fs::FS& fs = Settings.getFS();
        if (haveLoco && fs.exists(path)) loadFunctionJson(locoDoc, fs, path);
        if (_activeConsist) _locoName = _consistName;
        else                _locoName = locoDoc["name"] | "Unknown loco";
        loadFunctions(locoDoc);
    }

    // ── Address box, with prev / next either side ──
    lv_obj_t* addrBtn = make_ui_btn(_container, "", ui_font_default());
    lv_obj_set_size(addrBtn, midW, LAYOUT.addrH);
    lv_obj_set_pos(addrBtn, midX, LAYOUT.addrY);
    lv_obj_set_style_bg_color(addrBtn, tc(TC_SURFACE), 0);
    lv_obj_add_event_cb(addrBtn, [](lv_event_t* e) {
        ((LocoUI*)lv_event_get_user_data(e))->openSelect();
    }, LV_EVENT_CLICKED, this);
    lv_obj_t* addrLabel = lv_obj_get_child(addrBtn, 0);

    if (!haveLoco) {
        lv_label_set_text(addrLabel, "Select loco");
        lv_obj_set_style_border_width(addrBtn, 1, 0);
        lv_obj_set_style_border_color(addrBtn, tc(TC_ACCENT), 0);
    } else {
        lv_obj_t* nameLabel = lv_label_create(addrBtn);
        lv_obj_set_style_text_font(nameLabel, &overpass_13, 0);
        lv_obj_set_style_text_color(nameLabel, tc(TC_TEXT_SECONDARY), 0);
        lv_obj_set_style_text_align(nameLabel, LV_TEXT_ALIGN_CENTER, 0);
        lv_label_set_long_mode(nameLabel, LV_LABEL_LONG_DOT);
        lv_obj_set_size(nameLabel, midW - 12, lv_font_get_line_height(&overpass_13));
        lv_label_set_text(nameLabel, _locoName.c_str());
        lv_obj_align(nameLabel, LV_ALIGN_TOP_MID, 0, LAYOUT.addrH >= 56 ? 7 : 2);

        if (_activeConsist) {
            // Lead address in blue, the rest in the normal text colour
            String text;
            for (CSConsistMember* m = _activeConsist->getFirstMember(); m; m = m->next) {
                if (text.length()) text += " + " + String(m->address);
                else               {
                    char lead[20]; // the lead loco, in the accent colour
                    lv_color_t blue = tc(TC_ACCENT);
                    snprintf(lead, sizeof(lead), "#%02x%02x%02x %d#", blue.red, blue.green, blue.blue, (int)m->address);
                    text = lead;
                }
            }
            lv_label_set_recolor(addrLabel, true);
            lv_label_set_long_mode(addrLabel, LV_LABEL_LONG_SCROLL_CIRCULAR);
            lv_obj_set_width(addrLabel, midW - 12);
            lv_obj_set_style_text_font(addrLabel, &overpass_17, 0);
            lv_label_set_text(addrLabel, text.c_str());
            lv_obj_align(addrLabel, LV_ALIGN_BOTTOM_MID, 0, -7);
        } else {
            lv_obj_set_style_text_font(addrLabel, &overpass_29, 0);
            lv_label_set_text_fmt(addrLabel, "%d", _loco.address);
            lv_obj_align(addrLabel, LV_ALIGN_BOTTOM_MID, 0, LAYOUT.addrH >= 56 ? -3 : 0);
        }
    }

    if (_locos.count() > 1) {
        for (int i = 0; i < 2; i++) {
            lv_obj_t* nav = make_ui_btn(_container, i ? LV_SYMBOL_RIGHT : LV_SYMBOL_LEFT, &icons_ui_16);
            lv_obj_set_size(nav, LAYOUT.btn, LAYOUT.addrH);
            lv_obj_set_pos(nav, i ? W - LAYOUT.margin - LAYOUT.btn : LAYOUT.margin, LAYOUT.addrY);
            lv_obj_set_user_data(nav, (void*)(intptr_t)i);
            lv_obj_add_event_cb(nav, nav_btn_event_cb, LV_EVENT_CLICKED, this);
        }
    }

    buildGauge();
    buildFunctionButtons();

    // ── Bottom bar: all functions | direction | STOP ──
    lv_obj_t* allBtn = make_ui_btn(_container, LV_SYMBOL_LIST, &icons_ui_16);
    lv_obj_set_size(allBtn, LAYOUT.btn, LAYOUT.barH);
    lv_obj_align(allBtn, LV_ALIGN_BOTTOM_LEFT, LAYOUT.margin, -LAYOUT.barPad);
    lv_obj_add_event_cb(allBtn, [](lv_event_t* e) {
        ((LocoUI*)lv_event_get_user_data(e))->openFunctionGrid();
    }, LV_EVENT_CLICKED, this);

    // Counts functions that are on but have no button on this screen
    _fnBadge = lv_label_create(_container);
    lv_obj_set_style_text_font(_fnBadge, &overpass_11, 0);
    lv_obj_set_style_text_color(_fnBadge, lv_color_white(), 0);
    lv_obj_set_style_text_align(_fnBadge, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_bg_color(_fnBadge, tc(TC_FN_ON), 0);
    lv_obj_set_style_bg_opa(_fnBadge, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(_fnBadge, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_pad_top(_fnBadge, 3, 0);
    lv_obj_set_size(_fnBadge, 18, 18);
    lv_obj_align_to(_fnBadge, allBtn, LV_ALIGN_TOP_RIGHT, 6, -5);
    showFunctionBadge();

    const int dirW = midW + LAYOUT.gap + LAYOUT.btn - LAYOUT.stopW - LAYOUT.gap;
    lv_obj_t* dirPanel = make_ui_panel(_container);
    lv_obj_set_size(dirPanel, dirW, LAYOUT.barH);
    lv_obj_align(dirPanel, LV_ALIGN_BOTTOM_LEFT, midX, -LAYOUT.barPad);
    for (int i = 0; i < 2; i++) {
        _dirBtn[i] = make_ui_btn(dirPanel, i ? "FWD" : "REV", &overpass_11);
        lv_obj_set_size(_dirBtn[i], (dirW - 6) / 2, LAYOUT.barH - 6);
        lv_obj_align(_dirBtn[i], i ? LV_ALIGN_RIGHT_MID : LV_ALIGN_LEFT_MID, i ? -3 : 3, 0);
        lv_obj_set_style_radius(_dirBtn[i], 8, 0);
        lv_obj_set_user_data(_dirBtn[i], (void*)(intptr_t)i);
        lv_obj_add_event_cb(_dirBtn[i], dir_btn_event_cb, LV_EVENT_CLICKED, this);
    }

    _stopBtn = make_ui_btn(_container, "STOP", &overpass_13);
    lv_obj_set_size(_stopBtn, LAYOUT.stopW, LAYOUT.barH);
    lv_obj_align(_stopBtn, LV_ALIGN_BOTTOM_RIGHT, -LAYOUT.margin, -LAYOUT.barPad);
    lv_obj_set_style_border_color(_stopBtn, tc(TC_DANGER), 0);
    lv_obj_add_event_cb(_stopBtn, stop_btn_event_cb, LV_EVENT_PRESSED, this);
    lv_obj_add_event_cb(_stopBtn, stop_btn_event_cb, LV_EVENT_LONG_PRESSED, this);

    if (!haveLoco) {
        lv_obj_add_state(allBtn, LV_STATE_DISABLED);
        lv_obj_add_state(_dirBtn[0], LV_STATE_DISABLED);
        lv_obj_add_state(_dirBtn[1], LV_STATE_DISABLED);
        // STOP stays live: holding it still stops the whole layout
        lv_obj_set_style_bg_color(_stopBtn, tc(TC_DANGER), 0);
        lv_obj_set_style_text_color(_stopBtn, lv_color_white(), 0);
    }

    showSpeed();
    showOfflinePanel();
}

// ── Events ───────────────────────────────────────────────────────────────────

void LocoUI::nav_btn_event_cb(lv_event_t * e) {
    LocoUI* ui = (LocoUI*)lv_event_get_user_data(e);
    intptr_t action = (intptr_t)lv_obj_get_user_data((lv_obj_t*)lv_event_get_target(e));
    if (action == 0) ui->_locos.prev();
    else             ui->_locos.next();
    // Deferred: refresh() deletes the button this event came from
    lv_async_call([](void* user_data) { ((LocoUI*)user_data)->refresh(); }, ui);
}

void LocoUI::dir_btn_event_cb(lv_event_t * e) {
    LocoUI* ui = (LocoUI*)lv_event_get_user_data(e);
    bool forward = (intptr_t)lv_obj_get_user_data((lv_obj_t*)lv_event_get_current_target(e)) == 1;
    if (forward == ui->_loco.direction || !ui->canDrive()) return;
    if (ui->_loco.speed != 0) {
        ui->showToast("Stop the train to change direction");
        return;
    }
    ui->_loco.direction = forward;
    ui->setSpeed(0);
}

void LocoUI::stop_btn_event_cb(lv_event_t * e) {
    LocoUI* ui = (LocoUI*)lv_event_get_user_data(e);
    // Acts on press, not release: a stop shouldn't wait for the finger to lift
    if (lv_event_get_code(e) == LV_EVENT_PRESSED) ui->stopLoco();
    else                                          ui->stopAll();
}
