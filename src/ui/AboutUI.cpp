#include "AboutUI.h"
#include "Screens.h"
#include <Version.h>
#include <WiFi.h>
#include <Settings.h>
#include <SD.h>

// Definition of extern declared in AboutUI.h
CSInfo csInfo;

AboutUI::AboutUI(lv_event_cb_t onBack, void* user) {
  Screen screen = make_screen("About", onBack, user);
  _root = screen.root;
  lv_obj_t* content = screen.body;
  lv_obj_set_style_pad_row(content, us(2), 0);
  lv_obj_set_style_text_font(content, &lv_font_montserrat_12, 0);

  auto add_heading = [&](const char* text) { make_heading(content, text); };

  // --- Throttle ---
  add_heading("Throttle");

  String version("Version: ");
  version += T3_VERSION_MAJOR; version += "."; version += T3_VERSION_MINOR; version += "."; version += T3_VERSION_PATCH;
  lv_obj_t* t3_ver = lv_label_create(content);
  lv_label_set_text(t3_ver, version.c_str());

  lv_obj_t* platform_lbl = lv_label_create(content);
  lv_label_set_text_fmt(platform_lbl, "Chip: %s", ESP.getChipModel());

  _memLbl = lv_label_create(content);
  lv_label_set_text_fmt(_memLbl, "Free RAM: %d KB", ESP.getFreeHeap() / 1024);

  // --- Connection ---
  add_heading("Connection");

  _wifiStat = lv_label_create(content);
  if (WiFi.status() == WL_CONNECTED) {
      lv_label_set_text_fmt(_wifiStat, "WiFi: Connected\nIP: %s\nmDNS: dcc-ex-cyd.local", WiFi.localIP().toString().c_str());
  } else {
      lv_label_set_text(_wifiStat, "WiFi: Disconnected");
  }

  lv_obj_t* apStat = lv_label_create(content);
  lv_label_set_text_fmt(apStat, "Access Point: %s\nAP Name: %s\nAP Password: %s",
                        Settings.AP.enabled ? "On" : "Off",
                        Settings.AP.SSID.c_str(),
                        Settings.AP.password.c_str());

  // --- SD Card ---
  add_heading("SD Card");

  _sdStat = lv_label_create(content);
  uint8_t cardType = SD.cardType();
  if (cardType == CARD_NONE) {
      lv_label_set_text(_sdStat, "Status: Not Attached");
  } else {
      const char* typeStr = "UNKNOWN";
      if (cardType == CARD_MMC)  typeStr = "MMC";
      else if (cardType == CARD_SD)   typeStr = "SDSC";
      else if (cardType == CARD_SDHC) typeStr = "SDHC";
      uint64_t cardSize = SD.cardSize() / (1024 * 1024);
      lv_label_set_text_fmt(_sdStat, "Status: Mounted\nFormat: %s\nCapacity: %llu MB", typeStr, cardSize);
  }

  // --- DCC-EX Command Station ---
  add_heading("DCC-EX Command Station");

  _csConnected = lv_label_create(content);
  lv_label_set_text(_csConnected, csInfo.connected ? "Status: Connected" : "Status: Not Connected");

  _csVersion = lv_label_create(content);
  lv_label_set_text_fmt(_csVersion, "Version: %s", csInfo.version.isEmpty() ? "Unknown" : csInfo.version.c_str());
  _csBoard = lv_label_create(content);
  lv_label_set_text_fmt(_csBoard, "Board: %s", csInfo.board.isEmpty() ? "Unknown" : csInfo.board.c_str());
  _csShield = lv_label_create(content);
  lv_label_set_text_fmt(_csShield, "Shield: %s", csInfo.shield.isEmpty() ? "Unknown" : csInfo.shield.c_str());
  _csBuild = lv_label_create(content);
  lv_label_set_text_fmt(_csBuild, "Build: %s", csInfo.build.isEmpty() ? "Unknown" : csInfo.build.c_str());

  _updateTimer = lv_timer_create(update_timer_cb, 2000, this);
}

AboutUI::~AboutUI() {
  if (_updateTimer) lv_timer_del(_updateTimer);
  close_screen(_root);
}

void AboutUI::update_timer_cb(lv_timer_t* timer) {
  AboutUI* ui = (AboutUI*)lv_timer_get_user_data(timer);
  if (!ui) return;

  if (ui->_memLbl)
      lv_label_set_text_fmt(ui->_memLbl, "Free RAM: %d KB", ESP.getFreeHeap() / 1024);

  if (ui->_wifiStat) {
      if (WiFi.status() == WL_CONNECTED)
          lv_label_set_text_fmt(ui->_wifiStat, "WiFi: Connected\nIP: %s\nmDNS: dcc-ex-cyd.local", WiFi.localIP().toString().c_str());
      else
          lv_label_set_text(ui->_wifiStat, "WiFi: Disconnected");
  }

  if (ui->_sdStat) {
      uint8_t cardType = SD.cardType();
      if (cardType == CARD_NONE) {
          lv_label_set_text(ui->_sdStat, "Status: Not Attached");
      } else {
          const char* typeStr = "UNKNOWN";
          if (cardType == CARD_MMC)  typeStr = "MMC";
          else if (cardType == CARD_SD)   typeStr = "SDSC";
          else if (cardType == CARD_SDHC) typeStr = "SDHC";
          uint64_t cardSize = SD.cardSize() / (1024 * 1024);
          lv_label_set_text_fmt(ui->_sdStat, "Status: Mounted\nFormat: %s\nCapacity: %llu MB", typeStr, cardSize);
      }
  }

  // Update CS info from global struct (populated by AppDelegate on connect)
  if (ui->_csConnected)
      lv_label_set_text(ui->_csConnected, csInfo.connected ? "Status: Connected" : "Status: Not Connected");
  if (ui->_csVersion)
      lv_label_set_text_fmt(ui->_csVersion, "Version: %s", csInfo.version.isEmpty() ? "Unknown" : csInfo.version.c_str());
  if (ui->_csBoard)
      lv_label_set_text_fmt(ui->_csBoard, "Board: %s", csInfo.board.isEmpty() ? "Unknown" : csInfo.board.c_str());
  if (ui->_csShield)
      lv_label_set_text_fmt(ui->_csShield, "Shield: %s", csInfo.shield.isEmpty() ? "Unknown" : csInfo.shield.c_str());
  if (ui->_csBuild)
      lv_label_set_text_fmt(ui->_csBuild, "Build: %s", csInfo.build.isEmpty() ? "Unknown" : csInfo.build.c_str());
}
