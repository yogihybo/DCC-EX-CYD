#include "ConsistUI.h"
#include "Theme.h"
#include <Settings.h>
#include <StreamUtils.h>

// ── helpers ──────────────────────────────────────────────────────────────────

String ConsistUI::_consistPath(int leadAddr) {
    char buf[32];
    snprintf(buf, sizeof(buf), "/consists/%d.json", leadAddr);
    return String(buf);
}

// Looks up a loco name from the roster, returns empty string if not found.
static String locoName(int address) {
    char path[32];
    snprintf(path, sizeof(path), "/locos/%d.json", address);
    fs::FS& fs = Settings.getFS();
    if (fs.exists(path)) {
        fs::File f = fs.open(path);
        StaticJsonDocument<128> doc;
        ReadBufferingStream buffered(f, 64);
        if (deserializeJson(doc, buffered) == DeserializationError::Ok && doc.containsKey("name"))
            return doc["name"].as<const char*>();
        f.close();
    }
    return String();
}

// ── constructor / destructor ──────────────────────────────────────────────────

ConsistUI::ConsistUI(DCCEXProtocol& dccex, DriveCallback onDrive, std::function<void()> onBack)
    : _dccex(dccex), _onDrive(std::move(onDrive)), _onBack(std::move(onBack)) {
    _showList();
}

ConsistUI::~ConsistUI() {
    close_screen(_popup);
    close_screen(_screen.root);
}

// ── state renderers ───────────────────────────────────────────────────────────

void ConsistUI::_showList() {
    close_screen(_screen.root);
    _editLeadAddr = -1;
    _members.clear();
    _editName = "";
    _changed = false;

    _screen = make_screen("By consist", list_back_cb, this);
    lv_obj_t* new_btn = make_wide_btn(_screen.body, "+ New consist", new_consist_cb, this);
    set_btn_tone(new_btn, TC_ACCENT);

    // Saved consists
    fs::FS& fs = Settings.getFS();
    if (!fs.exists("/consists")) fs.mkdir("/consists");
    fs::File dir = fs.open("/consists");
    if (dir && dir.isDirectory()) {
        while (fs::File f = dir.openNextFile()) {
            if (!f.isDirectory() && String(f.name()).endsWith(".json")) {
                StaticJsonDocument<512> doc;
                ReadBufferingStream buffered(f, 64);
                if (deserializeJson(doc, buffered) == DeserializationError::Ok) {
                    String name = doc["name"] | String(f.name());
                    int memberCount = doc["members"].size();

                    lv_obj_t* row = make_ui_panel(_screen.body);
                    lv_obj_set_size(row, LV_PCT(100), SCREEN_ROW + 6);
                    lv_obj_set_style_pad_left(row, 10, 0);
                    lv_obj_set_style_pad_right(row, 3, 0);
                    lv_obj_set_style_pad_column(row, 5, 0);
                    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
                    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

                    lv_obj_t* lbl = lv_label_create(row);
                    lv_label_set_text(lbl, name.c_str());
                    lv_label_set_long_mode(lbl, LV_LABEL_LONG_DOT);
                    lv_obj_set_height(lbl, lv_font_get_line_height(ui_font_default())); // one line
                    lv_obj_set_flex_grow(lbl, 1);

                    // Separate label, so a long name can't push the count out
                    lv_obj_t* count_lbl = lv_label_create(row);
                    lv_label_set_text_fmt(count_lbl, "(%d)", memberCount);
                    lv_obj_set_style_text_color(count_lbl, tc(TC_TEXT_SECONDARY), 0);

                    // Store lead address from first member
                    int leadAddr = doc["members"][0]["address"] | -1;

                    auto add_btn = [&](const char* icon, lv_event_cb_t cb) {
                        lv_obj_t* btn = make_ui_btn(row, icon, &icons_ui_16);
                        lv_obj_set_size(btn, SCREEN_ROW, SCREEN_ROW);
                        lv_obj_set_user_data(btn, (void*)(intptr_t)leadAddr);
                        lv_obj_add_event_cb(btn, cb, LV_EVENT_CLICKED, this);
                        return btn;
                    };
                    add_btn(LV_SYMBOL_SETTINGS, consist_item_cb);
                    lv_obj_t* drv_btn = add_btn("\xEF\x98\xA5", consist_drive_cb); // speedo icon (U+F625)
                    if (memberCount < 2) lv_obj_add_state(drv_btn, LV_STATE_DISABLED);
                    else                 set_btn_tone(drv_btn, TC_ACCENT);
                }
                f.close();
            }
        }
        dir.close();
    }
}

void ConsistUI::_rebuildMemberRows(lv_obj_t* list) {
    // Delete all children tagged as member rows
    uint32_t childCount = lv_obj_get_child_count(list);
    for (int i = (int)childCount - 1; i >= 0; i--) {
        lv_obj_t* child = lv_obj_get_child(list, i);
        if (lv_obj_get_user_data(child) != nullptr)
            lv_obj_del(child);
    }

    for (int i = 0; i < (int)_members.size(); i++) {
        const MemberData& m = _members[i];
        String name = locoName(m.address);

        lv_obj_t* row = make_btn_row(list, SCREEN_ROW);
        lv_obj_set_user_data(row, (void*)(intptr_t)(i + 1)); // non-null tag

        // The lead loco comes first, and is in blue as on the Loco tab
        lv_obj_t* lbl = lv_label_create(row);
        if (name.isEmpty()) lv_label_set_text_fmt(lbl, "%d", m.address);
        else                lv_label_set_text_fmt(lbl, "%d  %s", m.address, name.c_str());
        lv_label_set_long_mode(lbl, LV_LABEL_LONG_DOT);
        lv_obj_set_height(lbl, lv_font_get_line_height(ui_font_default()));
        lv_obj_set_flex_grow(lbl, 1);
        if (i == 0) lv_obj_set_style_text_color(lbl, tc(TC_ACCENT), 0);

        lv_obj_t* dir_btn = make_ui_btn(row, m.reversed ? "REV" : "FWD", &lv_font_montserrat_10);
        lv_obj_set_size(dir_btn, us(38), SCREEN_ROW - 4);
        set_btn_tone(dir_btn, m.reversed ? TC_WARN : TC_ACCENT);
        lv_obj_set_user_data(dir_btn, (void*)(intptr_t)i);
        lv_obj_add_event_cb(dir_btn, toggle_reversed_cb, LV_EVENT_CLICKED, this);

        lv_obj_t* rem_btn = make_ui_btn(row, LV_SYMBOL_TRASH, &icons_ui_16);
        lv_obj_set_size(rem_btn, SCREEN_ROW - 4, SCREEN_ROW - 4);
        lv_obj_set_user_data(rem_btn, (void*)(intptr_t)i);
        lv_obj_add_event_cb(rem_btn, remove_member_cb, LV_EVENT_CLICKED, this);
        if (i == 0) lv_obj_add_state(rem_btn, LV_STATE_DISABLED); // lead can't be removed
        else        lv_obj_set_style_text_color(rem_btn, tc(TC_DANGER_TEXT), 0);
    }
}

void ConsistUI::_showEditor() {
    close_screen(_screen.root);
    _screen = make_screen(_editLeadAddr == -1 ? "New consist" : "Edit consist", editor_back_cb, this);
    lv_obj_clear_flag(_screen.body, LV_OBJ_FLAG_SCROLLABLE); // the member list scrolls instead

    _saveBtn = screen_action(_screen, "Save", save_btn_cb, this);
    if (_changed) set_btn_tone(_saveBtn, TC_ACCENT);

    if (_editName.isEmpty()) _editName = "New consist";
    lv_obj_t* name_ta = lv_textarea_create(_screen.body);
    lv_obj_set_width(name_ta, LV_PCT(100));
    lv_textarea_set_one_line(name_ta, true);
    lv_textarea_set_max_length(name_ta, 32);
    lv_textarea_set_text(name_ta, _editName.c_str());
    lv_obj_add_event_cb(name_ta, name_edit_cb, LV_EVENT_VALUE_CHANGED, this);
    screen_text_input(_screen, name_ta);

    lv_obj_t* rep_row = make_btn_row(_screen.body, us(26));
    lv_obj_t* rep_lbl = make_note(rep_row, "Functions work on every loco");
    lv_obj_set_flex_grow(rep_lbl, 1);
    lv_obj_t* rep_sw = lv_switch_create(rep_row);
    lv_obj_set_size(rep_sw, us(38), us(20));
    if (_replicateFunctions) lv_obj_add_state(rep_sw, LV_STATE_CHECKED);
    lv_obj_add_event_cb(rep_sw, replicate_fn_cb, LV_EVENT_VALUE_CHANGED, this);

    lv_obj_t* member_list = make_ui_panel(_screen.body);
    lv_obj_set_width(member_list, LV_PCT(100));
    lv_obj_set_flex_grow(member_list, 1);
    lv_obj_set_style_pad_left(member_list, 10, 0);
    lv_obj_set_style_pad_right(member_list, 5, 0);
    lv_obj_set_style_pad_ver(member_list, 3, 0);
    lv_obj_set_flex_flow(member_list, LV_FLEX_FLOW_COLUMN);
    lv_obj_add_flag(member_list, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(member_list, LV_DIR_VER);
    _rebuildMemberRows(member_list);

    lv_obj_t* row = make_btn_row(_screen.body, SCREEN_ROW);
    auto add_btn = [&](const char* text, lv_event_cb_t cb) {
        lv_obj_t* btn = make_ui_btn(row, text, nullptr);
        lv_obj_set_height(btn, SCREEN_ROW);
        lv_obj_set_flex_grow(btn, 1);
        lv_obj_add_event_cb(btn, cb, LV_EVENT_CLICKED, this);
        return btn;
    };
    add_btn("+ Loco", add_member_btn_cb);
    lv_obj_t* drive_btn = add_btn("Drive", drive_btn_cb);
    if (_members.size() < 2) lv_obj_add_state(drive_btn, LV_STATE_DISABLED);
    else                     set_btn_tone(drive_btn, TC_ACCENT);
    if (_editLeadAddr != -1) {
        lv_obj_t* del_btn = add_btn(LV_SYMBOL_TRASH, delete_btn_cb);
        lv_obj_set_flex_grow(del_btn, 0);
        lv_obj_set_width(del_btn, SCREEN_ROW);
        set_btn_tone(del_btn, TC_DANGER_TEXT);
    }
}

void ConsistUI::_showAddMember() {
    close_screen(_screen.root);
    const bool lead = _members.empty();
    _screen.root = open_keypad(lead ? "Lead loco" : "Add loco", "Loco address", 1, 10239,
        [this](uint32_t address) {
            _screen.root = nullptr;
            _members.push_back({ (int)address, false });
            _changed = true;
            _showEditor();
        },
        [this, lead]() {
            _screen.root = nullptr;
            if (lead) _showList();
            else      _showEditor();
        });
}

// ── persistence ───────────────────────────────────────────────────────────────

void ConsistUI::_saveConsist() {
    if (_members.empty()) return;
    fs::FS& fs = Settings.getFS();
    if (!fs.exists("/consists")) fs.mkdir("/consists");

    StaticJsonDocument<512> doc;
    doc["name"] = _editName.isEmpty() ? "Consist" : _editName;
    doc["replicateFunctions"] = _replicateFunctions;
    JsonArray arr = doc.createNestedArray("members");
    for (const MemberData& m : _members) {
        JsonObject obj = arr.createNestedObject();
        obj["address"]  = m.address;
        obj["reversed"] = m.reversed;
    }

    fs::File f = fs.open(_consistPath(_members[0].address), "w", true);
    if (f) { serializeJson(doc, f); f.close(); }
}

void ConsistUI::_deleteConsistFile() {
    if (_editLeadAddr == -1) return;
    Settings.getFS().remove(_consistPath(_editLeadAddr));
}

// ── event callbacks ───────────────────────────────────────────────────────────

void ConsistUI::list_back_cb(lv_event_t* e) {
    ConsistUI* ui = (ConsistUI*)lv_event_get_user_data(e);
    auto back = ui->_onBack;
    delete ui;
    if (back) back();
}

void ConsistUI::editor_back_cb(lv_event_t* e) {
    ConsistUI* ui = (ConsistUI*)lv_event_get_user_data(e);
    if (!ui->_changed) {
        ui->_showList();
        return;
    }
    Popup p = make_popup("Discard your changes?", "This consist has changes that aren't saved.");
    ui->_popup = p.root;
    popup_button(p, "Cancel", TC_TEXT_PRIMARY, [](lv_event_t* e) {
        ((ConsistUI*)lv_event_get_user_data(e))->_popup = nullptr;
    }, ui);
    popup_button(p, "Discard", TC_DANGER_TEXT, [](lv_event_t* e) {
        ConsistUI* ui = (ConsistUI*)lv_event_get_user_data(e);
        ui->_popup = nullptr;
        ui->_showList();
    }, ui);
}

void ConsistUI::new_consist_cb(lv_event_t* e) {
    ConsistUI* ui = (ConsistUI*)lv_event_get_user_data(e);
    ui->_members.clear();
    ui->_editName = "";
    ui->_editLeadAddr = -1;
    ui->_replicateFunctions = false;
    ui->_showAddMember(); // Start by picking the lead loco
}

void ConsistUI::consist_drive_cb(lv_event_t* e) {
    ConsistUI* ui = (ConsistUI*)lv_event_get_user_data(e);
    int leadAddr = (int)(intptr_t)lv_obj_get_user_data((lv_obj_t*)lv_event_get_current_target(e));

    String path = _consistPath(leadAddr);
    fs::File f = Settings.getFS().open(path);
    if (!f) return;

    StaticJsonDocument<512> doc;
    ReadBufferingStream buffered(f, 64);
    if (deserializeJson(doc, buffered) != DeserializationError::Ok) { f.close(); return; }
    f.close();

    String name = doc["name"] | String("Consist");
    bool repFn   = doc["replicateFunctions"] | false;
    JsonArray members = doc["members"].as<JsonArray>();
    if (members.size() < 2) return;

    CSConsist* consist = ui->_dccex.createCSConsist(
        members[0]["address"].as<int>(), members[0]["reversed"] | false, repFn);
    if (!consist) return;

    for (size_t i = 1; i < members.size(); i++)
        ui->_dccex.addCSConsistMember(consist, members[i]["address"].as<int>(), members[i]["reversed"] | false);

    if (ui->_onDrive) ui->_onDrive(consist, name);
    delete ui;
}

void ConsistUI::consist_item_cb(lv_event_t* e) {
    ConsistUI* ui = (ConsistUI*)lv_event_get_user_data(e);
    int leadAddr = (int)(intptr_t)lv_obj_get_user_data((lv_obj_t*)lv_event_get_current_target(e));

    String path = _consistPath(leadAddr);
    fs::File f = Settings.getFS().open(path);
    if (!f) return;

    StaticJsonDocument<512> doc;
    ReadBufferingStream buffered(f, 64);
    if (deserializeJson(doc, buffered) != DeserializationError::Ok) { f.close(); return; }
    f.close();

    ui->_editName = doc["name"] | String("Consist");
    ui->_replicateFunctions = doc["replicateFunctions"] | false;
    ui->_editLeadAddr = leadAddr;
    ui->_members.clear();
    for (JsonObject m : doc["members"].as<JsonArray>()) {
        ui->_members.push_back({ m["address"].as<int>(), m["reversed"] | false });
    }
    ui->_showEditor();
}

void ConsistUI::add_member_btn_cb(lv_event_t* e) {
    ConsistUI* ui = (ConsistUI*)lv_event_get_user_data(e);
    ui->_showAddMember();
}

void ConsistUI::remove_member_cb(lv_event_t* e) {
    ConsistUI* ui = (ConsistUI*)lv_event_get_user_data(e);
    int idx = (int)(intptr_t)lv_obj_get_user_data((lv_obj_t*)lv_event_get_current_target(e));
    if (idx > 0 && idx < (int)ui->_members.size())
        ui->_members.erase(ui->_members.begin() + idx);
    ui->_changed = true;
    ui->_showEditor();
}

void ConsistUI::toggle_reversed_cb(lv_event_t* e) {
    ConsistUI* ui = (ConsistUI*)lv_event_get_user_data(e);
    int idx = (int)(intptr_t)lv_obj_get_user_data((lv_obj_t*)lv_event_get_current_target(e));
    if (idx >= 0 && idx < (int)ui->_members.size())
        ui->_members[idx].reversed = !ui->_members[idx].reversed;
    ui->_changed = true;
    ui->_showEditor();
}

void ConsistUI::replicate_fn_cb(lv_event_t* e) {
    ConsistUI* ui = (ConsistUI*)lv_event_get_user_data(e);
    ui->_replicateFunctions = lv_obj_has_state((lv_obj_t*)lv_event_get_target(e), LV_STATE_CHECKED);
    ui->_markChanged();
}

void ConsistUI::name_edit_cb(lv_event_t* e) {
    ConsistUI* ui = (ConsistUI*)lv_event_get_user_data(e);
    ui->_editName = lv_textarea_get_text((lv_obj_t*)lv_event_get_target(e));
    ui->_markChanged();
}

void ConsistUI::drive_btn_cb(lv_event_t* e) {
    ConsistUI* ui = (ConsistUI*)lv_event_get_user_data(e);
    if (ui->_members.size() < 2) return;

    // Save before driving
    ui->_saveConsist();

    // Create CSConsist via DCCEXProtocol
    CSConsist* consist = ui->_dccex.createCSConsist(
        ui->_members[0].address, ui->_members[0].reversed, ui->_replicateFunctions);
    if (!consist) return;

    for (int i = 1; i < (int)ui->_members.size(); i++)
        ui->_dccex.addCSConsistMember(consist, ui->_members[i].address, ui->_members[i].reversed);

    String name = ui->_editName;
    if (ui->_onDrive) ui->_onDrive(consist, name);

    delete ui; // close overlay
}

void ConsistUI::save_btn_cb(lv_event_t* e) {
    ConsistUI* ui = (ConsistUI*)lv_event_get_user_data(e);
    ui->_saveConsist();
    ui->_showList();
}

void ConsistUI::delete_btn_cb(lv_event_t* e) {
    ConsistUI* ui = (ConsistUI*)lv_event_get_user_data(e);
    Popup p = make_popup("Delete this consist?", ui->_editName.c_str());
    ui->_popup = p.root;
    popup_button(p, "Cancel", TC_TEXT_PRIMARY, [](lv_event_t* e) {
        ((ConsistUI*)lv_event_get_user_data(e))->_popup = nullptr;
    }, ui);
    popup_button(p, "Delete", TC_DANGER_TEXT, [](lv_event_t* e) {
        ConsistUI* ui = (ConsistUI*)lv_event_get_user_data(e);
        ui->_popup = nullptr;
        ui->_deleteConsistFile();
        ui->_showList();
    }, ui);
}

// Lights up Save without rebuilding the screen
void ConsistUI::_markChanged() {
    _changed = true;
    set_btn_tone(_saveBtn, TC_ACCENT);
}
