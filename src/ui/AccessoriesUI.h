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

    // Routes and automations, fetched when first looked at
    bool _showRoutes = false;          // which list the tab shows
    lv_obj_t* _viewBtn[2];             // Turnouts, Routes
    lv_obj_t* _footer;                 // Stop scripts, Resume
    std::vector<const char*> _map2;
    lv_timer_t* _routeFetch = nullptr;
    lv_timer_t* _started = nullptr;    // clears the highlight of a route just started
    int  _routeNamed = -1;
    int  _routeWaits = 0;
    bool _routesReady = false;
    int  _runId = 0;                   // automation being asked about
    uint16_t _runLoco = 0;
    size_t _routeCount = 0;            // in _ids, before the automations
    lv_obj_t* _startedMatrix = nullptr;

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
    void setView(bool routes);
    void clearList();
    void addReload();
    lv_obj_t* addMatrix(std::vector<const char*>& map, size_t first, size_t count, int columns, int height);
    void fetchRoutes();
    void routeStep();
    void endRoutes(bool ready);
    void showRouteList();
    void tapRoute(lv_obj_t* matrix, size_t first);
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
