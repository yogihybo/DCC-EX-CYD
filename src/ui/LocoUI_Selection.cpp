// LocoUI selection — choosing a loco by address, name, group or consist.
#include "LocoUI.h"
#include "Screens.h"
#include <FileSystems.h>
#include <Settings.h>
#include <StreamUtils.h>

static constexpr uint16_t MAX_ADDRESS = 10239; // highest DCC long address

// Calls a LocoUI method from a button
#define ON_CLICK(call) [](lv_event_t* e) { LocoUI* ui = (LocoUI*)lv_event_get_user_data(e); ui->call; }

static uintptr_t buttonData(lv_event_t* e) {
    return (uintptr_t)lv_obj_get_user_data((lv_obj_t*)lv_event_get_current_target(e));
}

void LocoUI::closeMenu() {
    close_screen(_menu);
    _groupsDoc.reset();
}

// Deferred: refresh() deletes the button this was called from
void LocoUI::refreshSoon() {
    lv_async_call([](void* ui) { ((LocoUI*)ui)->refresh(); }, this);
}

void LocoUI::selectLoco(uint16_t address) {
    if (address == 0 || address > MAX_ADDRESS) return;
    _locos.add(address);
    Settings.pushRecentLoco(address);
    refreshSoon();
}

// ── Select loco ──────────────────────────────────────────────────────────────

void LocoUI::openSelect() {
    closeMenu();
    Screen s = make_screen("Select loco", ON_CLICK(closeMenu()), this);
    _menu = s.root;

    make_list_row(s.body, "By address", nullptr, ON_CLICK(openAddress()), this);
    make_list_row(s.body, "By name",    nullptr, ON_CLICK(openNames()), this);
    make_list_row(s.body, "By group",   nullptr, ON_CLICK(openGroups()), this);
    make_list_row(s.body, "By consist", nullptr, ON_CLICK(openConsists()), this);

    if (Settings.recentLocoCount > 0) {
        make_heading(s.body, "Recent");
        lv_obj_t* row = make_btn_row(s.body, LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW_WRAP);
        lv_obj_set_style_pad_row(row, SCREEN_GAP, 0);
        for (uint8_t i = 0; i < Settings.recentLocoCount; i++) {
            char text[8];
            snprintf(text, sizeof(text), "%u", Settings.recentLocos[i]);
            lv_obj_t* chip = make_ui_btn(row, text, &overpass_13);
            lv_obj_set_size(chip, LV_SIZE_CONTENT, us(28));
            lv_obj_set_style_pad_hor(chip, us(9), 0);
            lv_obj_set_user_data(chip, (void*)(uintptr_t)Settings.recentLocos[i]);
            lv_obj_add_event_cb(chip, ON_CLICK(selectLoco(buttonData(e))), LV_EVENT_CLICKED, this);
        }
    }

    if (_loco.address != 0) {
        lv_obj_t* rel = make_wide_btn(s.body, _activeConsist ? "Release consist" : "Release loco",
                                      ON_CLICK(releaseLoco()), this);
        set_btn_tone(rel, TC_DANGER_TEXT);
        lv_obj_set_style_margin_top(rel, us(5), 0);
    }
}

void LocoUI::openAddress() {
    closeMenu();
    _menu = open_keypad("By address", "Loco address", 1, MAX_ADDRESS,
        [this](uint32_t address) { _menu = nullptr; selectLoco(address); },
        [this]() { _menu = nullptr; openSelect(); });
}

void LocoUI::openConsists() {
    closeMenu();
    if (_consistUI) return;
    // Deletes itself on Back or Drive
    _consistUI = new ConsistUI(_dccex, [this](CSConsist* consist, const String& name) {
        _consistUI = nullptr;
        if (_speedUnsent) sendNow(_loco.speed); // for the loco being left
        _activeConsist = consist;
        delete _activeLoco;
        _activeLoco = nullptr;
        _loco = {};
        _stopped = false;
        _lastLocalSpeedMs = 0;
        _consistName = name;
        _locoName = name;
        CSConsistMember* lead = consist->getFirstMember();
        _loco.address = lead ? lead->address : 0;
        _locos.add(_loco.address);
        Serial.printf("[DCC] Consist '%s' acquired (lead %d)\n", name.c_str(), _loco.address);
        refreshSoon();
    }, [this]() { _consistUI = nullptr; openSelect(); });
}

// ── Lists ────────────────────────────────────────────────────────────────────

// Reads just the name, so a loco with many functions doesn't cost memory
static void readLocoName(fs::File& file, char* out, size_t size) {
    StaticJsonDocument<16> filter;
    filter["name"] = true;
    StaticJsonDocument<64> doc;
    ReadBufferingStream buffered(file, 64);
    deserializeJson(doc, buffered, DeserializationOption::Filter(filter));
    snprintf(out, size, "%s", doc["name"] | "Unknown");
}

void LocoUI::addLocoRow(lv_obj_t* list, uint16_t address, const char* name) {
    char number[8];
    snprintf(number, sizeof(number), "%u", address);
    lv_obj_t* row = make_list_row(list, name, number, ON_CLICK(selectLoco(buttonData(e))), this);
    lv_obj_set_user_data(row, (void*)(uintptr_t)address);
}

void LocoUI::openNames() {
    closeMenu();
    Screen s = make_screen("By name", ON_CLICK(openSelect()), this);
    _menu = s.root;

    File dir = Settings.getFS().open("/locos");
    if (dir) {
        while (File file = dir.openNextFile()) {
            if (!file.isDirectory()) {
                uint16_t address = strtoul(file.name(), nullptr, 10);
                char name[48];
                readLocoName(file, name, sizeof(name));
                addLocoRow(s.body, address, name);
            }
            file.close();
        }
        dir.close();
    }
    if (lv_obj_get_child_count(s.body) == 0)
        make_note(s.body, "No saved locos yet. Add them with the web editor: Set, then Throttle programming.");
}

void LocoUI::openGroups() {
    closeMenu();
    Screen s = make_screen("By group", ON_CLICK(openSelect()), this);
    _menu = s.root;

    fs::FS& fs = Settings.getFS();
    int count = 0;
    if (fs.exists("/groups.json")) {
        File file = fs.open("/groups.json");
        // Each address needs up to 8x its length in the file once parsed
        const size_t capacity = constrain(file.size() * 8, (size_t)512, (size_t)8192);
        _groupsDoc = std::make_unique<DynamicJsonDocument>(capacity);
        ReadBufferingStream buffered(file, 64);
        deserializeJson(*_groupsDoc, buffered);
        _groupsDoc->shrinkToFit();
        file.close();

        for (JsonObjectConst group : _groupsDoc->as<JsonArray>()) {
            lv_obj_t* row = make_list_row(s.body, group["name"] | "Unnamed group", nullptr,
                                          ON_CLICK(openGroup(buttonData(e))), this);
            lv_obj_set_user_data(row, (void*)(uintptr_t)count++);
        }
    }
    if (count == 0) make_note(s.body, "No groups yet. Add them with the web editor: Set, then Throttle programming.");
}

void LocoUI::openGroup(int index) {
    if (!_groupsDoc) return;
    JsonArray groups = _groupsDoc->as<JsonArray>();
    if (index < 0 || index >= (int)groups.size()) return;
    JsonObjectConst group = groups[index];

    close_screen(_menu); // not closeMenu(): the list of groups is still needed
    Screen s = make_screen(group["name"] | "Unnamed group", ON_CLICK(openGroups()), this);
    _menu = s.root;

    fs::FS& fs = Settings.getFS();
    for (uint16_t address : group["locos"].as<JsonArrayConst>()) {
        char path[32], name[48] = "Missing";
        snprintf(path, sizeof(path), "/locos/%u.json", address);
        if (fs.exists(path)) {
            File file = fs.open(path);
            readLocoName(file, name, sizeof(name));
            file.close();
        }
        addLocoRow(s.body, address, name);
    }
}

// ── Release ──────────────────────────────────────────────────────────────────

void LocoUI::releaseLoco() {
    if (_loco.address == 0) return;
    if (_activeConsist) {
        sendNow(0);
        _lastLocalSpeedMs = 0;
        _dccex.deleteCSConsist(_activeConsist);
        _activeConsist = nullptr;
        Serial.printf("[DCC] Consist '%s' released\n", _consistName.c_str());
    } else {
        if (_activeLoco) {
            sendNow(0);
            _lastLocalSpeedMs = 0;
            char cmd[16];
            snprintf(cmd, sizeof(cmd), "- %d", _loco.address);
            _dccex.sendCommand(cmd);
            delete _activeLoco;
            _activeLoco = nullptr;
        }
        Serial.printf("[DCC] %s (%d) released\n", _locoName.c_str(), _loco.address);
    }
    _locos.remove();
    refreshSoon();
}
