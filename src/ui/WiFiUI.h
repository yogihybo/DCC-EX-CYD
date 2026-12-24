#pragma once

#include <LVGL_CYD.h>
#include <Settings.h>
#include <WiFi.h>

#include "Screens.h"

class WiFiUI : public UIView {
  private:
    enum Field { NAME, PASSWORD, SERVER, PORT };

    Screen _screen;
    lv_obj_t* _keypad = nullptr;  // open while the port is being entered
    lv_obj_t* _fields[4];
    lv_obj_t* _labelIP;
    lv_timer_t* _ipTimer;

    void showIP();
    void save(int field, const char* text);
    void editPort();

  public:
    WiFiUI(lv_event_cb_t onBack, void* user);
    ~WiFiUI() override;
};
