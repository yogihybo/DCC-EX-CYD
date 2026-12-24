#include "ProgramUI.h"
#include "SavedLocos.h"
#include <Locos.h>

extern Locos locos;

struct SettingInfo { const char* name; const char* hint; uint8_t cv; };
static const SettingInfo SETTING[] = {
    { "Start speed",  "Higher starts faster", 2 },
    { "Middle speed", "0 for automatic",      6 },
    { "Top speed",    "0 for the maximum",    5 },
    { "Acceleration", "Higher is gentler",    3 },
    { "Braking",      "Higher is gentler",    4 },
};
static constexpr int MIDDLE = 1, TOP = 2;

// Bits of CV 29. The rest are kept: long address and speed table.
static const char* const OPTION[] = { "Run backwards", "28/128 speed steps", "Run on DC track" };
static constexpr int OPTION_BITS = 0x07;

static constexpr uint16_t MAX_ADDRESS = 10239;
static constexpr uint32_t REPLY_TIMEOUT_MS = 20000; // an address takes several reads

static const char* const NO_ACK =
    "Check it's the only loco on the programming track, and that the wheels and track are clean.";

#define UI_OF(e) ((ProgramUI*)lv_event_get_user_data(e))

static intptr_t tagOf(lv_event_t* e) {
    return (intptr_t)lv_obj_get_user_data((lv_obj_t*)lv_event_get_current_target(e));
}

// NMRA manufacturer numbers, from CV 8
static const char* makerName(int id) {
    switch (id) {
        case 11:  return "NCE";
        case 36:  return "DCCconcepts";
        case 38:  return "Broadway Limited";
        case 48:  return "Hornby";
        case 62:  return "Tams";
        case 78:  return "Train-O-Matic";
        case 85:  return "Uhlenbrock";
        case 97:  return "Doehler & Haass";
        case 99:  return "Lenz";
        case 101: return "Bachmann";
        case 109: return "Viessmann";
        case 113: return "QSI";
        case 129: return "Digitrax";
        case 131: return "Trix";
        case 134: return "LaisDCC";
        case 141: return "SoundTraxx";
        case 143: return "MRC";
        case 145: return "Zimo";
        case 151: return "ESU";
        case 153: return "TCS";
        case 155: return "Fleischmann";
        case 157: return "Kuehn";
        case 161: return "Roco";
        case 162: return "PIKO";
        default:  return nullptr;
    }
}

// ── Start ────────────────────────────────────────────────────────────────────

ProgramUI::ProgramUI(DCCEXProtocol& dccex, DriveCallback onDrive, lv_event_cb_t onBack, void* user)
    : _dccex(dccex), _onDrive(std::move(onDrive)) {
    _start = make_screen("Loco programming", onBack, user);
    lv_obj_t* body = _start.body;

    make_heading(body, "Programming track");
    make_note(body, "Put just the one loco on it.");
    lv_obj_t* read = make_wide_btn(body, "Read loco", [](lv_event_t* e) { UI_OF(e)->readLoco(); }, this);
    set_btn_tone(read, TC_ACCENT);

    make_heading(body, "Main track");
    const uint16_t current = locos;
    if (current) {
        String text = String(current) + "  " + SavedLocos::name(current);
        lv_obj_t* row = make_list_row(body, text.c_str(), nullptr,
                                      [](lv_event_t* e) { UI_OF(e)->openMain(tagOf(e)); }, this);
        lv_obj_set_user_data(row, (void*)(uintptr_t)current);
    } else {
        make_note(body, "Select a loco on the Loco tab first to change it here.");
    }

    make_heading(body, "Advanced");
    make_list_row(body, "Single CV", nullptr, [](lv_event_t* e) { UI_OF(e)->openCV(); }, this);
    make_list_row(body, "ACK settings", nullptr, [](lv_event_t* e) { UI_OF(e)->openAck(); }, this);
}

ProgramUI::~ProgramUI() {
    if (_timeout) lv_timer_delete(_timeout);
    closePopup();
    close_screen(_top);
    close_screen(_page.root);
    close_screen(_start.root);
}

// ── Jobs: a list of commands sent one at a time, each after the last reply ───

void ProgramUI::startJob(Job job, std::vector<Command> commands) {
    if (_job != Job::NONE) return;
    _job = job;
    _commands = std::move(commands);
    _next = 0;
    _retried = _cancelled = false;
    _failed = "";
    _written = 0;

    const bool writes = job == Job::WRITE_LOCO || job == Job::WRITE_CV || job == Job::RESET;
    newPopup(writes ? "Writing..." : "Reading loco...", "");
    _progressText = lv_obj_get_child(_popup.panel, 1);
    _progressBar = lv_bar_create(_popup.panel);
    lv_obj_set_size(_progressBar, LV_PCT(100), us(6));
    lv_obj_set_style_bg_color(_progressBar, tc(TC_BORDER_STRONG), 0);
    lv_obj_set_style_bg_opa(_progressBar, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(_progressBar, tc(TC_ACCENT), LV_PART_INDICATOR);
    lv_bar_set_range(_progressBar, 0, _commands.size());
    // Stopping part-way through a write would leave the loco half changed
    if (!writes) addButton("Cancel", TC_TEXT_PRIMARY, [](ProgramUI* ui) {
        // The command station is still busy with the last command
        ui->_cancelled = true;
        ui->newPopup("Stopping...", nullptr);
    });
    send();
}

void ProgramUI::showProgress() {
    if (!_progressText) return;
    const Command& c = _commands[_next];
    const char* name = "Address";
    char cvName[12];
    if (c.op == Op::READ_CV || c.op == Op::WRITE_CV || c.op == Op::CHECK_CV) {
        snprintf(cvName, sizeof(cvName), "CV %u", c.cv);
        name = cvName;
        if (_job == Job::READ_LOCO || _job == Job::WRITE_LOCO) {
            for (const SettingInfo& s : SETTING) if (s.cv == c.cv) name = s.name;
            if (c.cv == 29) name = "Options";
            if (c.cv == 7 || c.cv == 8) name = "Decoder";
        }
    }
    lv_label_set_text_fmt(_progressText, "%s, %u of %u", name, (unsigned)_next + 1, (unsigned)_commands.size());
    lv_bar_set_value(_progressBar, _next, LV_ANIM_OFF);
}

void ProgramUI::send() {
    showProgress();
    if (_timeout) lv_timer_delete(_timeout);
    _timeout = lv_timer_create([](lv_timer_t* t) {
        ProgramUI* ui = (ProgramUI*)lv_timer_get_user_data(t);
        ui->_timeout = nullptr; // runs once, then LVGL deletes it
        ui->failJob("No answer", "The command station didn't reply. Check that it's connected.");
    }, REPLY_TIMEOUT_MS, this);
    lv_timer_set_repeat_count(_timeout, 1);

    const Command& c = _commands[_next];
    switch (c.op) {
        case Op::READ_ADDRESS:
        case Op::CHECK_ADDRESS: _dccex.readLoco(); break;
        case Op::WRITE_ADDRESS: _dccex.writeLocoAddress(_address); break;
        case Op::READ_CV:
        case Op::CHECK_CV:      _dccex.readCV(c.cv); break;
        case Op::WRITE_CV:      _dccex.writeCV(c.cv, c.value); break;
    }
}

void ProgramUI::receivedReadLoco(int address) {
    if (_job == Job::NONE) return;
    const Op op = _commands[_next].op;
    reply(op == Op::READ_ADDRESS || op == Op::CHECK_ADDRESS, address);
}

void ProgramUI::receivedWriteLoco(int address) {
    if (_job == Job::NONE) return;
    reply(_commands[_next].op == Op::WRITE_ADDRESS, address);
}

void ProgramUI::receivedReadCV(int cv, int value) {
    if (_job == Job::NONE) return;
    const Command& c = _commands[_next];
    reply((c.op == Op::READ_CV || c.op == Op::CHECK_CV) && c.cv == cv, value);
}

void ProgramUI::receivedWriteCV(int cv, int value) {
    if (_job == Job::NONE) return;
    const Command& c = _commands[_next];
    reply(c.op == Op::WRITE_CV && c.cv == cv, value);
}

void ProgramUI::reply(bool matches, int value) {
    if (!matches) return; // another throttle's
    if (_timeout) lv_timer_delete(_timeout);
    _timeout = nullptr;

    if (_cancelled) {
        _job = Job::NONE;
        closePopup();
        return;
    }
    // One poor contact shouldn't spoil a whole read
    if (value < 0 && !_retried) {
        _retried = true;
        send();
        return;
    }
    _retried = false;

    const Command c = _commands[_next];
    switch (c.op) {
        case Op::READ_ADDRESS:
            if (value <= 0) { failJob("Couldn't read the loco", NO_ACK); return; }
            _addressWas = _address = value;
            break;
        case Op::WRITE_ADDRESS:
            if (value < 0) { failJob("Couldn't write the address", NO_ACK); return; }
            break;
        case Op::CHECK_ADDRESS:
            if (value != _address) { failJob("The address didn't change", NO_ACK); return; }
            if (SavedLocos::exists(_addressWas) && !SavedLocos::exists(_address)) _movedFrom = _addressWas;
            _addressWas = _address;
            _written++;
            break;
        case Op::READ_CV:
            if (_job == Job::READ_CV) { _cvValue = _cvInDecoder = value; break; }
            if (c.cv == 8) _maker = value;
            if (c.cv == 7) _version = value;
            if (c.cv == 29 && _job == Job::READ_LOCO) _cv29Was = _cv29 = value;
            if (c.cv == 29 && _job == Job::WRITE_LOCO) {
                // Writing the address can change other bits of CV 29, so start from what's there now
                if (value < 0) { failJob("Couldn't read the options", NO_ACK); return; }
                const uint8_t want = (value & ~OPTION_BITS) | (_cv29 & OPTION_BITS);
                for (Command& later : _commands) if (later.cv == 29) later.value = want;
                _cv29Was = value;
                _cv29 = want;
            }
            for (int i = 0; i < SETTINGS; i++) if (SETTING[i].cv == c.cv) _was[i] = _now[i] = value;
            break;
        case Op::WRITE_CV:
            break; // reading it back decides
        case Op::CHECK_CV: {
            const bool ok = value == c.value;
            const char* name = nullptr;
            if (_job == Job::WRITE_CV) {
                _cvInDecoder = value;
            } else if (c.cv == 29) {
                if (ok) _written += __builtin_popcount((_cv29Was ^ _cv29) & OPTION_BITS);
                if (value >= 0) _cv29Was = value;
                name = "Options";
            } else {
                for (int i = 0; i < SETTINGS; i++) {
                    if (SETTING[i].cv != c.cv) continue;
                    if (value >= 0) _was[i] = value;
                    if (ok) _written++;
                    name = SETTING[i].name;
                }
            }
            if (!ok) {
                if (_failed.length()) _failed += ", ";
                _failed += name ? name : "Value";
            }
            break;
        }
    }

    if (++_next < _commands.size()) send();
    else endJob();
}

void ProgramUI::failJob(const char* title, const char* text) {
    const Job job = _job;
    const bool cancelled = _cancelled;
    _job = Job::NONE;
    if (_timeout) lv_timer_delete(_timeout);
    _timeout = nullptr;
    if (cancelled) { closePopup(); return; }
    if (job == Job::WRITE_LOCO) showLoco();
    if (job == Job::READ_LOCO) {
        newPopup(title, text, TC_DANGER_TEXT);
        addButton("Cancel", TC_TEXT_PRIMARY, nullptr);
        addButton("Try again", TC_ACCENT, [](ProgramUI* ui) { ui->readLoco(); });
    } else {
        message(title, text, TC_DANGER_TEXT);
    }
}

void ProgramUI::endJob() {
    const Job job = _job;
    _job = Job::NONE;
    closePopup();
    switch (job) {
        case Job::READ_LOCO:
            openLoco();
            break;
        case Job::WRITE_LOCO:
            openLoco(); // the title and the saved name can have changed
            if (_movedFrom) {
                char title[32], text[100];
                snprintf(title, sizeof(title), "Loco %d is now %d", _movedFrom, _address);
                snprintf(text, sizeof(text), "Keep its name, functions and groups on this throttle under the new address?");
                newPopup(title, text);
                addButton("No", TC_TEXT_PRIMARY, [](ProgramUI* ui) { ui->_movedFrom = 0; ui->showWritten(); });
                addButton("Keep", TC_ACCENT, [](ProgramUI* ui) {
                    const bool ok = SavedLocos::move(ui->_movedFrom, ui->_address);
                    ui->_movedFrom = 0;
                    ui->openLoco();
                    if (ok) ui->showWritten();
                    else    ui->message("Not everything was kept", "The loco was changed, but its entry on this throttle "
                                        "couldn't be fully updated. Check it in the web editor.", TC_DANGER_TEXT);
                });
            } else {
                showWritten();
            }
            break;
        case Job::READ_CV:
            showCV();
            if (_cvInDecoder < 0) message("Couldn't read the CV",
                "The decoder may not have this CV. If others fail too, clean the wheels and track.", TC_DANGER_TEXT);
            break;
        case Job::WRITE_CV: {
            showCV();
            if (_failed.length()) { message("The value didn't change", "The decoder may not allow it, or the contact is poor.", TC_DANGER_TEXT); break; }
            char text[32]; snprintf(text, sizeof(text), "CV %d is now %d.", _cv, _cvInDecoder);
            message("Written and checked", text, TC_OK);
            break;
        }
        case Job::RESET:
            _cvValue = _cvInDecoder = UNKNOWN;
            showCV();
            message("Reset sent", "Most decoders go back to address 3. Lift the loco off the track for a moment, then read it to check.", TC_OK);
            break;
        case Job::NONE: break;
    }
}

void ProgramUI::readLoco() {
    _onMain = false;
    _movedFrom = 0;
    startJob(Job::READ_LOCO, {
        { Op::READ_ADDRESS, 0, 0 }, { Op::READ_CV, 8, 0 }, { Op::READ_CV, 7, 0 }, { Op::READ_CV, 29, 0 },
        { Op::READ_CV, 2, 0 }, { Op::READ_CV, 6, 0 }, { Op::READ_CV, 5, 0 }, { Op::READ_CV, 3, 0 }, { Op::READ_CV, 4, 0 },
    });
}

void ProgramUI::writeLoco() {
    std::vector<Command> commands;
    if (_address != _addressWas) {
        commands.push_back({ Op::WRITE_ADDRESS, 0, 0 });
        commands.push_back({ Op::CHECK_ADDRESS, 0, 0 });
    }
    if (_cv29 != _cv29Was) {
        commands.push_back({ Op::READ_CV, 29, 0 });
        commands.push_back({ Op::WRITE_CV, 29, (uint8_t)_cv29 });
        commands.push_back({ Op::CHECK_CV, 29, (uint8_t)_cv29 });
    }
    for (int i = 0; i < SETTINGS; i++) {
        if (_now[i] == _was[i]) continue;
        commands.push_back({ Op::WRITE_CV, SETTING[i].cv, (uint8_t)_now[i] });
        commands.push_back({ Op::CHECK_CV, SETTING[i].cv, (uint8_t)_now[i] });
    }
    if (!commands.empty()) startJob(Job::WRITE_LOCO, std::move(commands));
}

// No replies on the main track
void ProgramUI::writeMain() {
    for (int i = 0; i < SETTINGS; i++) {
        if (_now[i] == _was[i]) continue;
        _dccex.writeCVOnMain(_address, SETTING[i].cv, _now[i]);
        _was[i] = _now[i];
    }
    showLoco();
    message("Sent to the loco", "Replies aren't possible on the main track, so run the loco to check.", TC_OK);
}

// ── Loco and main track pages ────────────────────────────────────────────────

int ProgramUI::changes() const {
    int n = _address != _addressWas;
    for (int i = 0; i < SETTINGS; i++) n += _now[i] != _was[i];
    if (_cv29Was != UNKNOWN) n += __builtin_popcount((_cv29 ^ _cv29Was) & OPTION_BITS);
    return n;
}

void ProgramUI::unlessChanged(std::function<void()> next) {
    if (changes() == 0) { next(); return; }
    _afterDiscard = std::move(next);
    newPopup("Discard your changes?", "They haven't been written to the loco.");
    addButton("Cancel", TC_TEXT_PRIMARY, nullptr);
    addButton("Discard", TC_DANGER_TEXT, [](ProgramUI* ui) {
        ui->_address = ui->_addressWas;
        ui->_cv29 = ui->_cv29Was;
        memcpy(ui->_now, ui->_was, sizeof(ui->_now));
        auto next = std::move(ui->_afterDiscard);
        next();
    });
}

void ProgramUI::newPage(const char* title) {
    close_screen(_page.root);
    _action = _addressRow = _cvRow = _valueRow = _writeBtn = nullptr;
    _page = make_screen(title, [](lv_event_t* e) {
        ProgramUI* ui = UI_OF(e);
        ui->unlessChanged([ui]() { close_screen(ui->_page.root); });
    }, this);
}

void ProgramUI::openLoco() {
    char text[80];
    snprintf(text, sizeof(text), _onMain ? "%d on main" : "Loco %d", _addressWas);
    newPage(text);
    lv_obj_t* body = _page.body;
    _action = screen_action(_page, "Write", [](lv_event_t* e) { UI_OF(e)->confirmWrite(); }, this);

    const String name = SavedLocos::name(_addressWas);
    const bool saved = SavedLocos::exists(_addressWas);
    if (_onMain) {
        make_note(body, "Settings can be changed here but not read, so only the ones you set are written.");
    } else {
        if (name.length()) make_note(body, name.c_str());
        const char* maker = makerName(_maker);
        if (maker) snprintf(text, sizeof(text), "%s decoder", maker);
        else if (_maker >= 0) snprintf(text, sizeof(text), "Decoder maker no. %d", _maker);
        else strcpy(text, "Decoder maker not known");
        if (_version >= 0) snprintf(text + strlen(text), sizeof(text) - strlen(text), ", version %d", _version);
        make_note(body, text);

        _addressRow = make_list_row(body, "Address", "", [](lv_event_t* e) {
            ProgramUI* ui = UI_OF(e);
            ui->editNumber("Address", "Loco address", 1, MAX_ADDRESS, [ui](int n) { ui->_address = n; ui->showLoco(); });
        }, this);
    }

    make_heading(body, "Speed");
    for (int i = 0; i < SETTINGS; i++) {
        _rows[i] = make_list_row(body, SETTING[i].name, "", [](lv_event_t* e) { UI_OF(e)->editSetting(tagOf(e)); }, this);
        lv_obj_set_user_data(_rows[i], (void*)(intptr_t)i);
    }

    if (!_onMain) {
        make_heading(body, "Options");
        for (int i = 0; i < 3; i++) {
            lv_obj_t* row = make_ui_panel(body);
            lv_obj_set_size(row, LV_PCT(100), SCREEN_ROW);
            lv_obj_set_style_bg_color(row, tc(TC_SURFACE_RAISED), 0);
            lv_obj_set_style_pad_hor(row, 10, 0);
            lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
            lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
            lv_obj_t* lbl = lv_label_create(row);
            lv_label_set_text(lbl, OPTION[i]);
            lv_obj_set_flex_grow(lbl, 1);
            _switches[i] = lv_switch_create(row);
            lv_obj_set_size(_switches[i], us(38), us(20));
            lv_obj_set_user_data(_switches[i], (void*)(intptr_t)i);
            if (_cv29 == UNKNOWN) lv_obj_add_state(_switches[i], LV_STATE_DISABLED);
            lv_obj_add_event_cb(_switches[i], [](lv_event_t* e) {
                ProgramUI* ui = UI_OF(e);
                const int bit = 1 << tagOf(e);
                const bool on = lv_obj_has_state((lv_obj_t*)lv_event_get_current_target(e), LV_STATE_CHECKED);
                ui->_cv29 = on ? (ui->_cv29 | bit) : (ui->_cv29 & ~bit);
                ui->showLoco();
            }, LV_EVENT_VALUE_CHANGED, this);
        }

        lv_obj_t* add = make_wide_btn(body, saved ? "Rename on this throttle" : "Add to this throttle",
                                      [](lv_event_t* e) { UI_OF(e)->openName(); }, this);
        lv_obj_set_style_margin_top(add, us(8), 0);
        lv_obj_t* drive = make_wide_btn(body, "Drive", [](lv_event_t* e) {
            ProgramUI* ui = UI_OF(e);
            ui->unlessChanged([ui]() { ui->askDrive(); });
        }, this);
        set_btn_tone(drive, TC_ACCENT);
    }
    showLoco();
}

// Blue once it differs from what's in the decoder
static void show_row(lv_obj_t* row, const char* value, bool changed) {
    lv_obj_t* right = lv_obj_get_child(row, 1);
    lv_label_set_text(right, value);
    lv_obj_set_style_text_color(right, tc(changed ? TC_ACCENT : TC_TEXT_SECONDARY), 0);
    lv_obj_set_style_bg_color(row, changed ? tc_tint(TC_ACCENT) : tc(TC_SURFACE_RAISED), 0);
    lv_obj_set_style_border_width(row, changed ? 1 : 0, 0);
    lv_obj_set_style_border_color(row, tc(TC_ACCENT), 0);
}

void ProgramUI::showLoco() {
    if (!_action) return;
    char text[16];
    if (_addressRow) {
        snprintf(text, sizeof(text), "%d", _address);
        show_row(_addressRow, text, _address != _addressWas);
    }
    for (int i = 0; i < SETTINGS; i++) {
        const bool byTable = !_onMain && speedTable() && (i == MIDDLE || i == TOP);
        if (byTable)                  strcpy(text, "Speed table");
        else if (_now[i] == UNKNOWN)  strcpy(text, _onMain ? "Not set" : "Can't read");
        else                          snprintf(text, sizeof(text), "%d", _now[i]);
        show_row(_rows[i], text, _now[i] != _was[i]);
        if (byTable) lv_obj_add_state(_rows[i], LV_STATE_DISABLED);
    }
    if (!_onMain && _cv29 != UNKNOWN)
        for (int i = 0; i < 3; i++) {
            if (_cv29 & (1 << i)) lv_obj_add_state(_switches[i], LV_STATE_CHECKED);
            else                  lv_obj_remove_state(_switches[i], LV_STATE_CHECKED);
            lv_obj_t* row = lv_obj_get_parent(_switches[i]);
            const bool changed = (_cv29 ^ _cv29Was) & (1 << i);
            lv_obj_set_style_bg_color(row, changed ? tc_tint(TC_ACCENT) : tc(TC_SURFACE_RAISED), 0);
            lv_obj_set_style_border_width(row, changed ? 1 : 0, 0);
            lv_obj_set_style_border_color(row, tc(TC_ACCENT), 0);
        }

    if (changes()) {
        lv_obj_remove_state(_action, LV_STATE_DISABLED);
        set_btn_tone(_action, TC_ACCENT);
    } else {
        lv_obj_add_state(_action, LV_STATE_DISABLED);
        set_btn_color(_action, tc(TC_SURFACE), tc(TC_ICON_INACTIVE));
        lv_obj_set_style_border_width(_action, 0, 0);
    }
}

void ProgramUI::openMain(uint16_t address) {
    _onMain = true;
    _addressWas = _address = address;
    _cv29Was = _cv29 = UNKNOWN;
    for (int i = 0; i < SETTINGS; i++) _was[i] = _now[i] = UNKNOWN;
    openLoco();
}

void ProgramUI::editNumber(const char* title, const char* what, uint32_t min, uint32_t max, std::function<void(int)> done) {
    if (_top) return;
    _top = open_keypad(title, what, min, max,
        [this, done](uint32_t n) { _top = nullptr; done(n); },
        [this]() { _top = nullptr; });
}

void ProgramUI::editSetting(int i) {
    editNumber(SETTING[i].name, SETTING[i].hint, 0, 255, [this, i](int n) { _now[i] = n; showLoco(); });
}

void ProgramUI::confirmWrite() {
    const int n = changes();
    if (!n) return;
    String text;
    auto line = [&](const char* name, int was, int now) {
        if (text.length()) text += "\n";
        text += String(name) + ": ";
        if (was != UNKNOWN) text += String(was) + " to ";
        text += String(now);
    };
    if (_address != _addressWas) line("Address", _addressWas, _address);
    for (int i = 0; i < SETTINGS; i++) if (_now[i] != _was[i]) line(SETTING[i].name, _was[i], _now[i]);
    if (_cv29Was != UNKNOWN)
        for (int i = 0; i < 3; i++)
            if ((_cv29 ^ _cv29Was) & (1 << i)) {
                if (text.length()) text += "\n";
                text += String(OPTION[i]) + ((_cv29 & (1 << i)) ? ": on" : ": off");
            }

    char title[32];
    snprintf(title, sizeof(title), n == 1 ? "Write 1 change?" : "Write %d changes?", n);
    newPopup(title, text.c_str());
    addButton("Cancel", TC_TEXT_PRIMARY, nullptr);
    addButton("Write", TC_ACCENT, [](ProgramUI* ui) {
        if (ui->_onMain) ui->writeMain();
        else             ui->writeLoco();
    });
}

void ProgramUI::showWritten() {
    if (_failed.length()) {
        String text = "Didn't change: " + _failed + ". The decoder may not have the setting, or the contact is poor.";
        message(_written ? "Partly written" : "Nothing was written", text.c_str(), TC_DANGER_TEXT);
        return;
    }
    char title[32];
    snprintf(title, sizeof(title), _written == 1 ? "1 change written" : "%d changes written", _written);
    newPopup(title, "Read back and checked.", TC_OK);
    addButton("OK", TC_TEXT_PRIMARY, nullptr);
    addButton("Drive", TC_ACCENT, [](ProgramUI* ui) { ui->askDrive(); });
}

// ── Add to this throttle, and Drive ──────────────────────────────────────────

void ProgramUI::openName() {
    if (_top) return;
    const bool saved = SavedLocos::exists(_addressWas);
    Screen s = make_screen(saved ? "Rename loco" : "Add loco", [](lv_event_t* e) {
        close_screen(UI_OF(e)->_top);
    }, this);
    _top = s.root;
    lv_obj_t* save = screen_action(s, "Save", [](lv_event_t* e) {
        ProgramUI* ui = UI_OF(e);
        if (!ui->_top) return;
        String name = lv_textarea_get_text(ui->_nameField);
        name.trim();
        if (name.isEmpty()) return;
        const bool ok = SavedLocos::save(ui->_addressWas, name.c_str());
        close_screen(ui->_top);
        ui->openLoco();
        if (!ok) ui->message("Couldn't save", "The throttle's storage may be full or missing.", TC_DANGER_TEXT);
    }, this);
    set_btn_tone(save, TC_ACCENT);

    char text[40];
    snprintf(text, sizeof(text), "Name for loco %d", _addressWas);
    make_note(s.body, text);
    _nameField = lv_textarea_create(s.body);
    lv_obj_set_width(_nameField, LV_PCT(100));
    lv_textarea_set_one_line(_nameField, true);
    lv_textarea_set_max_length(_nameField, 32);
    lv_textarea_set_text(_nameField, SavedLocos::name(_addressWas).c_str());
    screen_text_input(s, _nameField);
    lv_obj_add_state(_nameField, LV_STATE_FOCUSED);
    lv_obj_send_event(_nameField, LV_EVENT_CLICKED, nullptr); // opens the keyboard
}

void ProgramUI::askDrive() {
    newPopup("Join the tracks?", "Joined, the loco can be driven from where it is. Or move it to the main track first. "
                                 "Joining turns on the power to both tracks.");
    addButton("Don't join", TC_TEXT_PRIMARY, [](ProgramUI* ui) { ui->drive(false); });
    addButton("Join", TC_WARN, [](ProgramUI* ui) { ui->drive(true); });
}

void ProgramUI::drive(bool join) {
    if (join) _dccex.joinProg();
    if (_onDrive) _onDrive(_addressWas);
}

// ── Single CV ────────────────────────────────────────────────────────────────

void ProgramUI::openCV() {
    // Nothing on this page counts as an unwritten change to a loco
    _address = _addressWas;
    _cvValue = _cvInDecoder = UNKNOWN;
    newPage("Single CV");
    lv_obj_t* body = _page.body;

    _cvRow = make_list_row(body, "CV number", "", [](lv_event_t* e) {
        ProgramUI* ui = UI_OF(e);
        ui->editNumber("CV number", "CV", 1, 1024, [ui](int n) {
            ui->_cv = n;
            ui->_cvValue = ui->_cvInDecoder = UNKNOWN;
            ui->showCV();
        });
    }, this);
    _valueRow = make_list_row(body, "Value", "", [](lv_event_t* e) {
        ProgramUI* ui = UI_OF(e);
        ui->editNumber("Value", "New value", 0, 255, [ui](int n) { ui->_cvValue = n; ui->showCV(); });
    }, this);

    make_note(body, "Or tap the bits, 7 to 0:");
    lv_obj_t* bits = make_btn_row(body, us(36));
    lv_obj_set_style_pad_column(bits, 3, 0);
    for (int i = 7; i >= 0; i--) {
        char text[2] = { (char)('0' + i), 0 };
        _bits[i] = make_ui_btn(bits, text, nullptr);
        lv_obj_set_height(_bits[i], us(36));
        lv_obj_set_flex_grow(_bits[i], 1);
        lv_obj_set_user_data(_bits[i], (void*)(intptr_t)i);
        lv_obj_add_event_cb(_bits[i], [](lv_event_t* e) {
            ProgramUI* ui = UI_OF(e);
            ui->_cvValue ^= 1 << tagOf(e);
            ui->showCV();
        }, LV_EVENT_CLICKED, this);
    }

    lv_obj_t* row = make_btn_row(body, SCREEN_ROW);
    auto button = [&](const char* text, lv_event_cb_t cb) {
        lv_obj_t* btn = make_ui_btn(row, text, nullptr);
        lv_obj_set_height(btn, SCREEN_ROW);
        lv_obj_set_flex_grow(btn, 1);
        lv_obj_add_event_cb(btn, cb, LV_EVENT_CLICKED, this);
        return btn;
    };
    button("Read", [](lv_event_t* e) {
        ProgramUI* ui = UI_OF(e);
        ui->startJob(Job::READ_CV, { { Op::READ_CV, (uint16_t)ui->_cv, 0 } });
    });
    _writeBtn = button("Write", [](lv_event_t* e) {
        ProgramUI* ui = UI_OF(e);
        char title[32];
        snprintf(title, sizeof(title), "Write CV %d = %d?", ui->_cv, ui->_cvValue);
        const bool address = ui->_cv == 1 || ui->_cv == 17 || ui->_cv == 18;
        ui->newPopup(title, address ? "This is part of the loco's address. It's safer to use Read loco and change Address there."
                                    : "Put just the one loco on the programming track.");
        ui->addButton("Cancel", TC_TEXT_PRIMARY, nullptr);
        ui->addButton("Write", TC_ACCENT, [](ProgramUI* ui) {
            const uint16_t cv = ui->_cv;
            const uint8_t value = ui->_cvValue;
            ui->startJob(Job::WRITE_CV, { { Op::WRITE_CV, cv, value }, { Op::CHECK_CV, cv, value } });
        });
    });

    make_heading(body, "Decoder");
    lv_obj_t* reset = make_wide_btn(body, "Factory reset", [](lv_event_t* e) {
        ProgramUI* ui = UI_OF(e);
        ui->newPopup("Reset the decoder?", "This puts back the maker's settings and loses yours, including the address. "
                                           "It can't be undone.", TC_DANGER_TEXT);
        ui->addButton("Cancel", TC_TEXT_PRIMARY, nullptr);
        ui->addButton("Reset", TC_DANGER_TEXT, [](ProgramUI* ui) {
            ui->startJob(Job::RESET, { { Op::WRITE_CV, 8, 8 } }); // what most makers use
        });
    }, this);
    set_btn_tone(reset, TC_DANGER_TEXT);
    showCV();
}

void ProgramUI::showCV() {
    if (!_cvRow) return;
    char text[8];
    snprintf(text, sizeof(text), "%d", _cv);
    show_row(_cvRow, text, false);
    const bool known = _cvValue != UNKNOWN;
    if (known) snprintf(text, sizeof(text), "%d", _cvValue);
    show_row(_valueRow, known ? text : "Not read", known && _cvValue != _cvInDecoder);

    for (int i = 0; i < 8; i++) {
        if (known) lv_obj_remove_state(_bits[i], LV_STATE_DISABLED);
        else       lv_obj_add_state(_bits[i], LV_STATE_DISABLED);
        if (known && (_cvValue & (1 << i))) {
            set_btn_tone(_bits[i], TC_ACCENT);
        } else {
            set_btn_color(_bits[i], tc(TC_SURFACE_RAISED), tc(TC_TEXT_PRIMARY));
            lv_obj_set_style_border_width(_bits[i], 0, 0);
        }
    }
    if (known) {
        lv_obj_remove_state(_writeBtn, LV_STATE_DISABLED);
        set_btn_tone(_writeBtn, TC_ACCENT);
    } else {
        lv_obj_add_state(_writeBtn, LV_STATE_DISABLED);
        set_btn_color(_writeBtn, tc(TC_SURFACE), tc(TC_ICON_INACTIVE));
        lv_obj_set_style_border_width(_writeBtn, 0, 0);
    }
}

// ── ACK settings ─────────────────────────────────────────────────────────────

void ProgramUI::openAck() {
    struct Ack { const char* name; const char* command; const char* unit; uint16_t max; };
    static const Ack ACK[] = {
        { "Limit",    "LIMIT", "Milliamps",    500 },
        { "Shortest", "MIN",   "Microseconds", 65535 },
        { "Longest",  "MAX",   "Microseconds", 65535 },
    };
    newPage("ACK settings");
    make_note(_page.body, "How the command station recognises a decoder's reply. Change these only if a loco with clean "
                          "wheels can't be read. They go back to normal when the command station restarts.");
    for (int i = 0; i < 3; i++) {
        lv_obj_t* row = make_list_row(_page.body, ACK[i].name, "Change", [](lv_event_t* e) {
            const Ack& ack = ACK[tagOf(e)];
            lv_obj_t* row = (lv_obj_t*)lv_event_get_current_target(e);
            ProgramUI* ui = UI_OF(e);
            ui->editNumber(ack.name, ack.unit, 1, ack.max, [ui, &ack, row](int n) {
                char text[32];
                snprintf(text, sizeof(text), "D ACK %s %d", ack.command, n);
                ui->_dccex.sendCommand(text);
                snprintf(text, sizeof(text), "%d", n);
                show_row(row, text, true);
            });
        }, this);
        lv_obj_set_user_data(row, (void*)(intptr_t)i);
    }
}

// ── Popups ───────────────────────────────────────────────────────────────────

void ProgramUI::closePopup() {
    _progressText = _progressBar = nullptr;
    close_screen(_popup.root);
}

void ProgramUI::newPopup(const char* title, const char* text, ThemeColor color) {
    closePopup();
    _popup = make_popup(title, text, color);
}

lv_obj_t* ProgramUI::addButton(const char* text, ThemeColor tone, void (*action)(ProgramUI*)) {
    // Tapping any popup button closes it, so forget it first
    lv_obj_t* btn = popup_button(_popup, text, tone, [](lv_event_t* e) {
        ProgramUI* ui = UI_OF(e);
        ui->_popup = {};
        ui->_progressText = ui->_progressBar = nullptr;
        auto action = (void (*)(ProgramUI*))lv_obj_get_user_data((lv_obj_t*)lv_event_get_current_target(e));
        if (action) action(ui);
    }, this);
    lv_obj_set_user_data(btn, (void*)action);
    return btn;
}

void ProgramUI::message(const char* title, const char* text, ThemeColor color) {
    newPopup(title, text, color);
    addButton("OK", TC_TEXT_PRIMARY, nullptr);
}
