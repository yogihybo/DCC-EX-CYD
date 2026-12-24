#include "SettingsUI.h"
#include "Screens.h"
#include "WiFiUI.h"
#include "AboutUI.h"
#include "ProgramUI.h"
#include "../utils/Screenshot.h"
#include <SD.h>

// Static flag – readable by ThrottleServer to gate web access
bool SettingsUI::throttleProgrammingActive = false;

SettingsUI::SettingsUI(DCCEXProtocol& dccex, lv_obj_t* parent) : _dccex(dccex), _wifiUI(nullptr), _aboutUI(nullptr), _calibrationUI(nullptr), _programUI(nullptr) {
  _container = lv_obj_create(parent);
  lv_obj_set_size(_container, LV_PCT(100), LV_PCT(100));
  lv_obj_set_style_pad_all(_container, us(5), 0);
  lv_obj_set_style_pad_hor(_container, us(11), 0);
  lv_obj_set_style_pad_row(_container, us(3), 0);
  lv_obj_set_style_border_width(_container, 0, 0);
  lv_obj_set_flex_flow(_container, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(_container, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

  auto add_section = [this](const char* title) {
    lv_obj_t* lbl = lv_label_create(_container);
    lv_label_set_text(lbl, title);
    lv_obj_set_style_text_color(lbl, tc(TC_SECTION), 0);
    lv_obj_set_width(lbl, LV_PCT(100));
    lv_obj_set_style_pad_top(lbl, us(6), 0);
  };

  auto make_row = [this](lv_event_cb_t cb) -> lv_obj_t* {
    lv_obj_t* btn = lv_btn_create(_container);
    lv_obj_set_width(btn, LV_PCT(100));
    lv_obj_set_height(btn, us(32));
    lv_obj_set_style_pad_ver(btn, 0, 0);
    lv_obj_set_style_pad_hor(btn, us(7), 0);
    lv_obj_set_style_bg_color(btn, tc(TC_SURFACE_RAISED), 0);
    lv_obj_set_style_shadow_width(btn, 0, 0);
    lv_obj_set_flex_flow(btn, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(btn, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    if (cb) lv_obj_add_event_cb(btn, cb, LV_EVENT_CLICKED, this);
    return btn;
  };

  auto make_name = [](lv_obj_t* btn, const char* name) {
    lv_obj_t* lbl = lv_label_create(btn);
    lv_label_set_text(lbl, name);
    lv_obj_set_flex_grow(lbl, 1);
  };

  auto make_badge = [](lv_obj_t* btn, const char* val, lv_color_t bg, lv_color_t fg) -> lv_obj_t* {
    lv_obj_t* badge = lv_label_create(btn);
    lv_label_set_text(badge, val);
    lv_obj_set_style_bg_color(badge, bg, 0);
    lv_obj_set_style_bg_opa(badge, LV_OPA_COVER, 0);
    lv_obj_set_style_text_color(badge, fg, 0);
    lv_obj_set_style_pad_hor(badge, us(5), 0);
    lv_obj_set_style_pad_ver(badge, us(2), 0);
    lv_obj_set_style_radius(badge, us(3), 0);
    return badge;
  };

  auto make_chevron = [](lv_obj_t* btn) {
    lv_obj_t* ch = lv_label_create(btn);
    lv_label_set_text(ch, LV_SYMBOL_RIGHT);
    lv_obj_set_style_text_color(ch, tc(TC_TEXT_MUTED), 0);
  };

  const lv_color_t VAL_BG = tc(TC_BADGE_BG);
  const lv_color_t VAL_FG = tc(TC_BADGE_FG);
  const lv_color_t ERR_BG = tc(TC_DANGER_BG);
  const lv_color_t ERR_FG = tc(TC_DANGER_TEXT);
  static const char* rotLabels[] = { "USB Down", "USB Up" };
  static const char* accelLabels[] = { "Off", "Slow", "Med", "Fast" };

  lv_obj_t* b;
  char buf[16];

  // -------------------------------------------------------
  // PROGRAMMING
  // -------------------------------------------------------
  add_section("Programming");

  b = make_row(programming_setup_event_cb);
  make_name(b, "Loco programming");
  make_chevron(b);

  b = make_row(throttle_programming_event_cb);
  make_name(b, "Throttle programming");
  make_chevron(b);

  // -------------------------------------------------------
  // THROTTLE
  // -------------------------------------------------------
  add_section("Throttle");

  b = make_row(brightness_btn_event_cb);
  make_name(b, "Brightness");
  snprintf(buf, sizeof(buf), "%d%%", (Settings.brightness * 100) / 255);
  _brightnessLbl = make_badge(b, buf, VAL_BG, VAL_FG);

  b = make_row(auto_dim_event_cb);
  make_name(b, "Auto-dim screen");
  _autoDimLbl = make_badge(b, Settings.autoDim ? "On" : "Off", VAL_BG, VAL_FG);

  b = make_row(theme_event_cb);
  make_name(b, "Theme");
  _themeLbl = make_badge(b, Settings.theme == SettingsClass::Theme::DARK ? "Dark" : "Light", VAL_BG, VAL_FG);

  b = make_row(rotation_event_cb);
  make_name(b, "Rotation");
  _rotationLbl = make_badge(b, rotLabels[Settings.rotation], VAL_BG, VAL_FG);

  b = make_row(calibrate_event_cb);
  make_name(b, "Calibrate touch screen");
  make_chevron(b);

  b = make_row(speed_step_event_cb);
  make_name(b, "Encoder sensitivity");
  snprintf(buf, sizeof(buf), "%d", 1 << Settings.LocoUI.speedStep);
  _speedStepLbl = make_badge(b, buf, VAL_BG, VAL_FG);

  b = make_row(accel_event_cb);
  make_name(b, "Encoder acceleration");
  _accelLbl = make_badge(b, accelLabels[Settings.LocoUI.acceleration], VAL_BG, VAL_FG);

  b = make_row(knob_button_event_cb);
  make_name(b, "Knob button stops");
  _knobButtonLbl = make_badge(b, Settings.knobButton ? "On" : "Off", VAL_BG, VAL_FG);

  b = make_row(estop_delay_event_cb);
  make_name(b, "Knob hold: stop all");
  snprintf(buf, sizeof(buf), "%ds", Settings.emergencyStopDelay);
  _eStopDelayLbl = make_badge(b, buf, VAL_BG, VAL_FG);

  // -------------------------------------------------------
  // STORAGE
  // -------------------------------------------------------
  add_section("Storage");

  b = make_row(storage_mode_event_cb);
  make_name(b, "Storage location");
  _storageModeLbl = make_badge(b, Settings.storageMode == SettingsClass::StorageMode::SD_CARD ? "SD Card" : "Internal", VAL_BG, VAL_FG);

  b = make_row(sd_format_event_cb);
  make_name(b, "Format SD card");
  make_badge(b, "Erase", ERR_BG, ERR_FG);

  // -------------------------------------------------------
  // CONNECTIONS
  // -------------------------------------------------------
  add_section("Connections");

  b = make_row(wifi_setup_event_cb);
  make_name(b, "WiFi setup");
  make_chevron(b);

  b = make_row(ap_mode_event_cb);
  make_name(b, "Access point");
  _apModeLbl = make_badge(b,
    Settings.AP.enabled ? "ON" : "OFF",
    Settings.AP.enabled ? tc_tint(TC_OK) : tc(TC_SURFACE_DEEP),
    Settings.AP.enabled ? tc(TC_OK) : tc(TC_TEXT_MUTED));

  // -------------------------------------------------------
  // ABOUT
  // -------------------------------------------------------
  add_section("About");

  b = make_row(about_event_cb);
  make_name(b, "About DCC-EX-CYD");
  make_chevron(b);

  b = make_row(screenshot_event_cb);
  make_name(b, "Screenshot (3s delay)");
  make_chevron(b);

  // Demo mode button — uncomment block below + include DemoMode.h to re-enable
  // b = make_row(DemoMode::trigger); make_name(b, "Demo mode");
  // make_badge(b, "TEMP", lv_color_hex(0x3a2e14), lv_color_make(200, 150, 50)); make_chevron(b);
}

SettingsUI::~SettingsUI() {
  Settings.save();
  if (_wifiUI) delete _wifiUI;
  if (_aboutUI) delete _aboutUI;
  if (_calibrationUI) delete _calibrationUI;
  if (_programUI) delete _programUI;
  if (_container) lv_obj_del(_container);
}

void SettingsUI::speed_step_event_cb(lv_event_t * e) {
  SettingsUI* ui = (SettingsUI*)lv_event_get_user_data(e);
  if (++Settings.LocoUI.speedStep > 2) Settings.LocoUI.speedStep = 0;
  lv_label_set_text_fmt(ui->_speedStepLbl, "%d", 1 << Settings.LocoUI.speedStep);
  Settings.save();
}

void SettingsUI::accel_event_cb(lv_event_t * e) {
  static const char* accelLabels[] = { "Off", "Slow", "Med", "Fast" };
  SettingsUI* ui = (SettingsUI*)lv_event_get_user_data(e);
  if (++Settings.LocoUI.acceleration > 3) Settings.LocoUI.acceleration = 0;
  lv_label_set_text_fmt(ui->_accelLbl, "%s", accelLabels[Settings.LocoUI.acceleration]);
  Settings.save();
}

void SettingsUI::setKnobButton(bool on) {
  Settings.knobButton = on;
  lv_label_set_text(_knobButtonLbl, on ? "On" : "Off");
  Settings.save();
}

void SettingsUI::knob_button_event_cb(lv_event_t * e) {
  SettingsUI* ui = (SettingsUI*)lv_event_get_user_data(e);
  if (Settings.knobButton) { ui->setKnobButton(false); return; }
#ifdef ST7796_DRIVER
  Popup p = make_popup("Is the button wired?", "The knob's SW pin must go to GPIO 23. It shares that pin with the SD card, so it's "
                                               "ignored while a card is in use.");
#else
  Popup p = make_popup("Is the button wired?", "The knob's SW pin must go to GPIO 35, with a 10k resistor from SW to 3.3V. "
                                               "Without the resistor, trains can stop by themselves.");
#endif
  popup_button(p, "Cancel", TC_TEXT_PRIMARY, nullptr, nullptr);
  popup_button(p, "Turn on", TC_ACCENT, [](lv_event_t* e) {
      ((SettingsUI*)lv_event_get_user_data(e))->setKnobButton(true);
  }, ui);
}

void SettingsUI::estop_delay_event_cb(lv_event_t * e) {
  SettingsUI* ui = (SettingsUI*)lv_event_get_user_data(e);
  if (++Settings.emergencyStopDelay > 10) Settings.emergencyStopDelay = 1;
  lv_label_set_text_fmt(ui->_eStopDelayLbl, "%ds", Settings.emergencyStopDelay);
  Settings.save();
}

void SettingsUI::theme_event_cb(lv_event_t * e) {
  SettingsUI* ui = (SettingsUI*)lv_event_get_user_data(e);
  Settings.theme = (Settings.theme == SettingsClass::Theme::DARK) ? SettingsClass::Theme::LIGHT : SettingsClass::Theme::DARK;
  lv_label_set_text_fmt(ui->_themeLbl, "%s", Settings.theme == SettingsClass::Theme::DARK ? "Dark" : "Light");
  Settings.save();
  Settings.dispatchEvent(SettingsClass::Event::THEME_CHANGE);
}

void SettingsUI::auto_dim_event_cb(lv_event_t * e) {
  SettingsUI* ui = (SettingsUI*)lv_event_get_user_data(e);
  Settings.autoDim = !Settings.autoDim;
  lv_label_set_text(ui->_autoDimLbl, Settings.autoDim ? "On" : "Off");
  Settings.save();
}

void SettingsUI::rotation_event_cb(lv_event_t * e) {
  SettingsUI* ui = (SettingsUI*)lv_event_get_user_data(e);
  if (++Settings.rotation > 1) Settings.rotation = 0;
  static const char* rotLabels[] = { "USB Down", "USB Up" };
  lv_label_set_text(ui->_rotationLbl, rotLabels[Settings.rotation]);
  Settings.save();
  Settings.dispatchEvent(SettingsClass::Event::ROTATION_CHANGE);
}


void SettingsUI::storage_mode_event_cb(lv_event_t * e) {
  SettingsUI* ui = (SettingsUI*)lv_event_get_user_data(e);
  Settings.storageMode = Settings.storageMode == SettingsClass::StorageMode::SD_CARD ? SettingsClass::StorageMode::LITTLEFS : SettingsClass::StorageMode::SD_CARD;
  lv_label_set_text_fmt(ui->_storageModeLbl, "%s", Settings.storageMode == SettingsClass::StorageMode::SD_CARD ? "SD Card" : "Internal");
  Settings.save();
}

void SettingsUI::ap_mode_event_cb(lv_event_t * e) {
  SettingsUI* ui = (SettingsUI*)lv_event_get_user_data(e);
  Settings.AP.enabled = !Settings.AP.enabled;
  bool apOn = Settings.AP.enabled;
  lv_label_set_text(ui->_apModeLbl, apOn ? "ON" : "OFF");
  lv_obj_set_style_bg_color(ui->_apModeLbl, apOn ? tc_tint(TC_OK) : tc(TC_SURFACE_DEEP), 0);
  lv_obj_set_style_text_color(ui->_apModeLbl, apOn ? tc(TC_OK) : tc(TC_TEXT_MUTED), 0);
  Settings.save();
  // Dispatch CS_CHANGE to trigger network stack updates in main.cpp
  Settings.dispatchEvent(SettingsClass::Event::CS_CHANGE);
}

void SettingsUI::sd_format_event_cb(lv_event_t * e) {
    Popup p = make_popup("Format SD card?", "This erases everything on the SD card. The throttle then restarts.", TC_DANGER_TEXT);
    popup_button(p, "Cancel", TC_TEXT_PRIMARY, nullptr, nullptr);
    popup_button(p, "Format", TC_DANGER_TEXT, sd_format_confirm_event_cb, nullptr);
}

void SettingsUI::sd_format_confirm_event_cb(lv_event_t * e) {
    if (SD.begin(5, SPI, 4000000, "/sd", 3, true)) {
        ESP.restart();
    } else {
        Popup p = make_popup("Format failed", "Check that the SD card is in properly.", TC_DANGER_TEXT);
        popup_button(p, "OK", TC_TEXT_PRIMARY, nullptr, nullptr);
    }
}

void SettingsUI::brightness_btn_event_cb(lv_event_t * e) {
  SettingsUI* ui = (SettingsUI*)lv_event_get_user_data(e);
  Popup p = make_popup("Brightness", nullptr);

  lv_obj_t* slider = lv_slider_create(p.panel);
  lv_obj_set_size(slider, LV_PCT(90), 6);
  lv_obj_set_style_margin_ver(slider, us(10), 0);
  lv_obj_set_style_margin_left(slider, us(10), 0);
  lv_obj_set_style_bg_color(slider, tc(TC_BORDER_STRONG), LV_PART_MAIN);
  lv_obj_set_style_bg_opa(slider, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_set_style_bg_color(slider, tc(TC_ACCENT), LV_PART_INDICATOR);
  lv_obj_set_style_bg_color(slider, tc(TC_TEXT_PRIMARY), LV_PART_KNOB);
  lv_obj_set_style_pad_all(slider, us(6), LV_PART_KNOB);
  lv_slider_set_range(slider, 10, 255);
  lv_slider_set_value(slider, Settings.brightness, LV_ANIM_OFF);
  lv_obj_add_event_cb(slider, brightness_event_cb, LV_EVENT_VALUE_CHANGED, ui);

  popup_button(p, "Done", TC_TEXT_PRIMARY, nullptr, nullptr);
}

void SettingsUI::brightness_event_cb(lv_event_t * e) {
  SettingsUI* ui = (SettingsUI*)lv_event_get_user_data(e);
  lv_obj_t* slider = (lv_obj_t*)lv_event_get_target(e);
  Settings.brightness = lv_slider_get_value(slider);
  lv_label_set_text_fmt(ui->_brightnessLbl, "%d%%", (Settings.brightness * 100) / 255);
  Settings.save();
  Settings.dispatchEvent(SettingsClass::Event::BRIGHTNESS_CHANGE);
}

// Each of these is deleted on Back, to give its memory back. Deferred, because the
// Back button belongs to the screen being deleted.
template <typename T, T* SettingsUI::*VIEW>
void SettingsUI::closeView(lv_event_t* e) {
  ((SettingsUI*)lv_event_get_user_data(e))->closeViewSoon<T, VIEW>();
}

template <typename T, T* SettingsUI::*VIEW>
void SettingsUI::closeViewSoon() {
  lv_async_call([](void* user) {
      SettingsUI* ui = (SettingsUI*)user;
      delete (ui->*VIEW);
      ui->*VIEW = nullptr;
  }, this);
}

void SettingsUI::wifi_setup_event_cb(lv_event_t * e) {
  SettingsUI* ui = (SettingsUI*)lv_event_get_user_data(e);
  if (!ui->_wifiUI) ui->_wifiUI = new WiFiUI(closeView<WiFiUI, &SettingsUI::_wifiUI>, ui);
}

void SettingsUI::about_event_cb(lv_event_t * e) {
  SettingsUI* ui = (SettingsUI*)lv_event_get_user_data(e);
  if (!ui->_aboutUI) ui->_aboutUI = new AboutUI(closeView<AboutUI, &SettingsUI::_aboutUI>, ui);
}

void SettingsUI::programming_setup_event_cb(lv_event_t * e) {
  SettingsUI* ui = (SettingsUI*)lv_event_get_user_data(e);
  if (ui->_programUI) return;
  ui->_programUI = new ProgramUI(ui->_dccex, [ui](uint16_t address) {
      ui->closeViewSoon<ProgramUI, &SettingsUI::_programUI>();
      if (ui->onDrive) ui->onDrive(address);
  }, closeView<ProgramUI, &SettingsUI::_programUI>, ui);
}

void SettingsUI::calibrate_event_cb(lv_event_t * e) {
  Popup p = make_popup("Calibrate touch screen", "Tap each target as exactly as you can, with a stylus if you have one. "
                                                 "Careless taps can make the screen hard to use.");
  popup_button(p, "Cancel", TC_TEXT_PRIMARY, nullptr, nullptr);
  popup_button(p, "Start", TC_ACCENT, [](lv_event_t* e) {
      SettingsUI* ui = (SettingsUI*)lv_event_get_user_data(e);
      if (!ui->_calibrationUI) ui->_calibrationUI = new CalibrationUI();
      ui->_calibrationUI->show();
  }, lv_event_get_user_data(e));
}

static void screenshot_timer_cb(lv_timer_t* timer) {
  lv_timer_del(timer);
  
  static int counter = 1;
  char filename[32];
  snprintf(filename, sizeof(filename), "/screenshot_%d.bmp", counter);
  
  // Find the next available sequential filename
  while(SD.exists(filename)) {
      counter++;
      snprintf(filename, sizeof(filename), "/screenshot_%d.bmp", counter);
  }

  bool success = saveScreenshot(filename);
  
  Popup p = success ? make_popup("Screenshot saved", filename)
                    : make_popup("Screenshot failed", "Check the SD card.", TC_DANGER_TEXT);
  popup_button(p, "OK", TC_TEXT_PRIMARY, nullptr, nullptr);
}

void SettingsUI::screenshot_event_cb(lv_event_t * e) {
  lv_timer_create(screenshot_timer_cb, 3000, nullptr);
}

// ---------------------------------------------------------------------------
// Demo Mode — logic moved to src/utils/DemoMode.h / DemoMode.cpp
// To re-enable: uncomment the include below, the button row above,
//               and demoStep() in LocoUI.h/.cpp and PowerUI.h/.cpp
// ---------------------------------------------------------------------------
// #include "../utils/DemoMode.h"

// ---------------------------------------------------------------------------
// Throttle Programming Mode
// ---------------------------------------------------------------------------
void SettingsUI::throttle_programming_event_cb(lv_event_t * e) {
  // Mark programming mode active – ThrottleServer reads this flag to serve the full web UI
  throttleProgrammingActive = true;

  // Signal main.cpp to destroy all major UI objects to free heap for the web server
  Settings.dispatchEvent(SettingsClass::Event::THROTTLE_PROGRAM_ENTER);

  // NOTE: at this point our own SettingsUI (and its parent tabview) has been deleted
  // by main.cpp's event handler. We must not access 'this' after this point.
  // The screen below isn't part of the tabview, so it survives.

  Screen screen = make_screen("Throttle programming", [](lv_event_t* e) {
    // Runs twice if Back is tapped twice before the screen goes
    if (!SettingsUI::throttleProgrammingActive) return;
    SettingsUI::throttleProgrammingActive = false;
    lv_obj_delete_async((lv_obj_t*)lv_obj_get_parent((lv_obj_t*)lv_event_get_current_target(e)));
    // main.cpp builds the tabs and their contents again
    Settings.dispatchEvent(SettingsClass::Event::THROTTLE_PROGRAM_EXIT);
  }, nullptr);

  make_note(screen.body, "Edit your locos, functions and groups in a web browser. On a phone or computer on the same WiFi, open:");

  bool staConnected = WiFi.status() == WL_CONNECTED;
  String ip = staConnected ? WiFi.localIP().toString() : WiFi.softAPIP().toString();
  lv_obj_t* panel = make_ui_panel(screen.body);
  lv_obj_set_size(panel, LV_PCT(100), LV_SIZE_CONTENT);
  lv_obj_set_style_pad_all(panel, us(10), 0);
  lv_obj_t* ip_lbl = lv_label_create(panel);
  lv_label_set_text_fmt(ip_lbl, staConnected ? "http://%s\nhttp://dcc-ex-cyd.local" : "http://%s", ip.c_str());
  lv_obj_set_width(ip_lbl, LV_PCT(100));
  lv_obj_set_style_text_line_space(ip_lbl, us(5), 0);
  lv_obj_set_style_text_color(ip_lbl, tc(TC_ACCENT), 0);

  make_note(screen.body, "Trains can't be driven from here while this is open. Go back when you've finished.");
}
