#pragma once

#include <LVGL_CYD.h>
#include <DCCEXProtocol.h>
#include <memory>
#include <vector>
#include "Screens.h"

class AccessoriesUI : public UIView {
  private:
    DCCEXProtocol& _dccex;

    lv_obj_t* _container;
    lv_obj_t* _list;             // scrolling area with the named turnouts
    Screen    _address;          // By address screen, if open; the next few belong to it
    lv_obj_t* _keypad = nullptr; // open while an address is being entered
    lv_obj_t* _textarea;
    lv_obj_t* _recents_cont;
    lv_obj_t* _btn_throw;
    lv_obj_t* _btn_close;
    lv_obj_t* _status_lbl;

    // The Command Station's own turnouts
    lv_obj_t* _matrix = nullptr;       // one widget for them all, to save memory
    std::vector<int> _ids;
    std::vector<String> _texts;        // used by the matrix directly
    std::vector<const char*> _map;
    lv_timer_t* _fetch = nullptr;      // runs while the list is arriving
    int  _fetched = -1;
    int  _waits = 0;
    bool _listReady = false;
    bool _loading = false;

    int      _lastState;       // -1 = unknown, 0 = closed, 1 = thrown
    uint16_t _lastAddr;
    uint16_t _pendingQueryAddr; // address whose state is shown

    static const int MAX_RECENTS = 5;
    uint16_t _recents[MAX_RECENTS];
    int      _recentCount;

    void openAddress();
    void sendCommand(bool thrown);
    void queryStatus(uint16_t addr);
    void fetchList();
    void fetchStep();
    void endFetch(bool ready);
    void showList();
    void showTurnout(int id, bool thrown);
    void selectAddress(uint16_t addr);
    void addRecent(uint16_t addr);
    void rebuildRecents();
    void updateStatus(bool thrown, uint16_t addr);
    void updateButtonStyles();

    static void textarea_event_cb(lv_event_t* e);
    static void action_event_cb(lv_event_t* e);
    static void chip_event_cb(lv_event_t* e);

  public:
    AccessoriesUI(DCCEXProtocol& dccex, lv_obj_t* parent);
    ~AccessoriesUI() override;

    void receivedTurnoutAction(int id, bool thrown);
    void setConnected(bool connected);
    void reload();
};
