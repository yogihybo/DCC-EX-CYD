#pragma once

#include <LVGL_CYD.h>
#include <DCCEXProtocol.h>
#include <Locos.h>
#include <ArduinoJson.h>
#include <FS.h>
#include <bitset>
#include <memory>
#include <vector>
#include "LVGL_Layouts.h"
#include "ConsistUI.h"

// Loco tab geometry, in pixels. Function columns, address box and bottom bar all
// share the same margin and button width, so everything lines up on one grid.
struct LocoLayout {
    int margin;      // screen edge to controls
    int btn;         // function / prev / next button width
    int gap;         // between controls on a row
    int addrY, addrH;
    int fnTop, fnGap, fnRows;
    int barH, barPad, stopW;
    int dialR, arcW; // dial centre-line radius and ring width
};

#if TFT_HEIGHT >= 480
static constexpr LocoLayout LAYOUT = { 10, 54, 8,  8, 56,  76, 13, 4,  56, 10, 72,  82, 7 };
#else
static constexpr LocoLayout LAYOUT = {  6, 38, 6,  4, 46,  58,  9, 3,  44,  6, 54,  62, 5 };
#endif
// Functions with a fixed button on the Loco tab; the rest are on the All
// functions screen.
static constexpr int MAIN_FN_COUNT = LAYOUT.fnRows * 2;

class LocoUI : public UIView {
  private:
    DCCEXProtocol& _dccex;
    Locos& _locos;

    struct LocoState {
        uint16_t address = 0;
        int speed = 0;
        bool direction = true; // true = FWD
        std::bitset<32> functions;
    } _loco;

    struct FnDef {
        uint8_t  fn;
        bool     latching;
        uint16_t idleIcon;
        uint16_t pressedIcon;
        String   name;
    };

    Loco* _activeLoco = nullptr;
    CSConsist* _activeConsist = nullptr;
    String _consistName;
    String _locoName;

    bool _connected = false;
    bool _stopped   = false;           // STOP was pressed and speed is still 0
    uint32_t _lastLocalSpeedMs = 0;
    bool     _speedUnsent = false;     // the dial has moved since the last throttle command
    uint32_t _lastSentMs = 0;
    uint32_t _awaitStateSince = 0;     // non-zero while waiting for the loco's real speed
    static constexpr uint32_t SPEED_LOCAL_HOLD_MS = 400;
    static constexpr uint32_t STATE_TIMEOUT_MS = 1000;
    static constexpr uint32_t SEND_GAP_MS = 100; // shortest time between speed changes sent

    lv_obj_t* _container = nullptr;
    ConsistUI* _consistUI = nullptr;   // the consist screens, if open
    lv_obj_t* _menu = nullptr;         // the open Select loco screen, if any

    lv_obj_t* _speedArc = nullptr;     // ring, and the touch target for setting speed
    lv_obj_t* _speedScale = nullptr;   // ticks, numbers and needle
    lv_obj_t* _speedLabel = nullptr;
    lv_obj_t* _stateLabel = nullptr;
    lv_obj_t* _dirBtn[2] = { nullptr, nullptr }; // 0 = REV, 1 = FWD
    lv_obj_t* _stopBtn = nullptr;
    int _shownSpeed = 0;               // where the needle was last drawn
    int _shownState = -1;              // stopped, moving and direction, as last drawn
    lv_obj_t* _fnBadge = nullptr;
    lv_obj_t* _toast = nullptr;
    lv_obj_t* _offlinePanel = nullptr;
    lv_timer_t* _offlineTimer = nullptr; // keeps the offline message up to date
    lv_timer_t* _sendTimer = nullptr;    // sends speed changes held back by SEND_GAP_MS

    enum class Offline { WAITING, NO_SETUP, NO_WIFI, NO_ANSWER } _offlineShown = Offline::WAITING;
    static constexpr uint32_t OFFLINE_TIMEOUT_MS = 15000;
    static Offline offlineReason();

    std::vector<FnDef> _fns;
    std::vector<lv_obj_t*> _fnButtons; // the first MAIN_FN_COUNT of _fns
    int _heldFn = -1;                  // momentary function currently held on

    // All functions screen; exists only while open
    lv_obj_t* _gridScreen = nullptr;
    lv_obj_t* _grid = nullptr;
    std::vector<String> _gridText;
    std::vector<const char*> _gridMap;
    int _gridDown = -1;

    std::unique_ptr<DynamicJsonDocument> _groupsDoc;

    void refresh();
    void buildControlScreen();
    void buildGauge();
    void moveNeedle();
    void loadFunctions(DynamicJsonDocument& locoDoc);
    void buildFunctionButtons();
    // Loads name + functions from a file, growing doc until everything fits.
    static bool loadFunctionJson(DynamicJsonDocument& doc, fs::FS& fs, const String& path);

    // Speed / direction
    bool canDrive();
    void setSpeed(int speed);
    void sendNow(int speed);
    void sendSpeed();
    void requestState();
    void showSpeed();
    void showDirection();
    void showToast(const char* text);
    void showOfflinePanel();

    // Functions
    void setFunction(int idx, bool on);
    void showFunction(int idx);
    void showFunctionBadge();
    void holdFunction(int idx);
    void releaseHeldFunction();
    void openFunctionGrid();
    void closeFunctionGrid();

    // Selection (LocoUI_Selection.cpp). One screen at a time; Back goes up a level.
    void openSelect();
    void openAddress();
    void openNames();
    void openGroups();
    void openGroup(int index);
    void openConsists();
    void closeMenu();
    void releaseLoco();
    void refreshSoon();
    void addLocoRow(lv_obj_t* list, uint16_t address, const char* name);

    static void nav_btn_event_cb(lv_event_t * e);
    static void dir_btn_event_cb(lv_event_t * e);
    static void gauge_draw_cb(lv_event_t * e);
    static void speed_arc_event_cb(lv_event_t * e);
    static void stop_btn_event_cb(lv_event_t * e);
    static void fn_btn_event_cb(lv_event_t * e);
    static void fn_grid_event_cb(lv_event_t * e);

  public:
    LocoUI(DCCEXProtocol& dccex, Locos& locos, lv_obj_t* parent);
    ~LocoUI() override;

    void stopLoco();   // emergency-stops the current loco or consist
    void stopAll();    // emergency-stops every train
    void selectLoco(uint16_t address);
    uint16_t address() const { return _loco.address; } // 0 if none is selected

    void nudgeSpeed(int delta);
    void onLocoUpdate(Loco* loco);
    void onConsistUpdate(int leadLoco, CSConsist* consist);
    // Call with the LVGL mutex held when the command station link changes.
    void setConnected(bool connected);
};
