#include "WiFiUI.h"

WiFiUI::WiFiUI(lv_event_cb_t onBack, void* user) {
    _screen = make_screen("WiFi setup", onBack, user);
    lv_obj_t* body = _screen.body;

    auto add_field = [&](const char* label, const char* text, Field field) {
        make_note(body, label);
        lv_obj_t* ta = lv_textarea_create(body);
        lv_obj_set_width(ta, LV_PCT(100));
        lv_textarea_set_one_line(ta, true);
        lv_textarea_set_text(ta, text);
        lv_obj_set_user_data(ta, (void*)(uintptr_t)field);
        _fields[field] = ta;
        if (field == PORT) return;
        screen_text_input(_screen, ta);
        auto done = [](lv_event_t* e) {
            lv_obj_t* ta = (lv_obj_t*)lv_event_get_current_target(e);
            ((WiFiUI*)lv_event_get_user_data(e))->save((int)(uintptr_t)lv_obj_get_user_data(ta), lv_textarea_get_text(ta));
        };
        lv_obj_add_event_cb(ta, done, LV_EVENT_READY, this);
        lv_obj_add_event_cb(ta, done, LV_EVENT_CANCEL, this);
        lv_obj_add_event_cb(ta, done, LV_EVENT_DEFOCUSED, this);
    };

    make_heading(body, "Network");
    add_field("Name", Settings.CS.SSID().c_str(), NAME);
    add_field("Password", Settings.CS.password().c_str(), PASSWORD);
    lv_textarea_set_password_mode(_fields[PASSWORD], true);
    _labelIP = make_note(body, "");
    showIP();
    // Polled: the WiFi events arrive on another task, which must not touch the screen
    _ipTimer = lv_timer_create([](lv_timer_t* t) { ((WiFiUI*)lv_timer_get_user_data(t))->showIP(); }, 1000, this);

    make_heading(body, "Command station");
    add_field("Address", Settings.CS.server().c_str(), SERVER);
    char port[8];
    snprintf(port, sizeof(port), "%u", (unsigned)Settings.CS.port());
    add_field("Port", port, PORT);
    lv_obj_add_event_cb(_fields[PORT], [](lv_event_t* e) {
        ((WiFiUI*)lv_event_get_user_data(e))->editPort();
    }, LV_EVENT_CLICKED, this);

    make_heading(body, "Access point");
    lv_obj_t* ap = make_note(body, "");
    lv_label_set_text_fmt(ap, "Name: %s\nPassword: %s", Settings.AP.SSID.c_str(), Settings.AP.password.c_str());
}

WiFiUI::~WiFiUI() {
    lv_timer_delete(_ipTimer);
    close_screen(_keypad);
    close_screen(_screen.root);
}

void WiFiUI::showIP() {
    if (WiFi.isConnected()) lv_label_set_text_fmt(_labelIP, "Connected as %s", WiFi.localIP().toString().c_str());
    else                    lv_label_set_text(_labelIP, "Not connected");
}

void WiFiUI::editPort() {
    if (_keypad) return;
    _keypad = open_keypad("Port", "Command station port", 1, 65535,
        [this](uint32_t port) {
            _keypad = nullptr;
            char text[8];
            snprintf(text, sizeof(text), "%lu", (unsigned long)port);
            lv_textarea_set_text(_fields[PORT], text);
            save(PORT, text);
        },
        [this]() { _keypad = nullptr; });
    lv_obj_clear_state(_fields[PORT], LV_STATE_FOCUSED);
}

// Reconnects only if something really changed
void WiFiUI::save(int field, const char* text) {
    switch (field) {
        case NAME:     if (Settings.CS.SSID() == text)     return; Settings.CS.SSID(text);     break;
        case PASSWORD: if (Settings.CS.password() == text) return; Settings.CS.password(text); break;
        case SERVER:   if (Settings.CS.server() == text)   return; Settings.CS.server(text);   break;
        case PORT:     if (Settings.CS.port() == atoi(text)) return; Settings.CS.port(atoi(text)); break;
    }
    if (Settings.CS.valid()) {
        Settings.save();
        Settings.dispatchEvent(SettingsClass::Event::CS_CHANGE, reinterpret_cast<void*>(1));
    }
}
