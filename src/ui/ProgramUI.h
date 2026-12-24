#pragma once
// Loco programming. On the programming track: read the loco, change its settings,
// write what changed and check it. On the main track settings can only be sent.
#include <LVGL_CYD.h>
#include <DCCEXProtocol.h>
#include <functional>
#include <vector>
#include "Screens.h"

class ProgramUI : public UIView {
  public:
    using DriveCallback = std::function<void(uint16_t address)>;

    ProgramUI(DCCEXProtocol& dccex, DriveCallback onDrive, lv_event_cb_t onBack, void* user);
    ~ProgramUI() override;

    void receivedReadLoco(int address);
    void receivedWriteLoco(int address);
    void receivedReadCV(int cv, int value);
    void receivedWriteCV(int cv, int value);

  private:
    static constexpr int SETTINGS = 5;     // speed settings, one CV each
    static constexpr int UNKNOWN = -1;

    // One command to the command station, and what to do with the reply
    enum class Op : uint8_t { READ_ADDRESS, WRITE_ADDRESS, CHECK_ADDRESS, READ_CV, WRITE_CV, CHECK_CV };
    struct Command { Op op; uint16_t cv; uint8_t value; };
    enum class Job : uint8_t { NONE, READ_LOCO, WRITE_LOCO, READ_CV, WRITE_CV, RESET };

    DCCEXProtocol& _dccex;
    DriveCallback _onDrive;

    Screen _start;                 // always open, beneath the others
    Screen _page;                  // loco, main track, single CV or ACK page
    lv_obj_t* _top = nullptr;      // keypad or name screen, over the page
    lv_obj_t* _nameField = nullptr;
    Popup _popup;

    // Running job
    Job _job = Job::NONE;
    std::vector<Command> _commands;
    size_t _next = 0;
    bool _retried = false;
    bool _cancelled = false;
    lv_timer_t* _timeout = nullptr;
    lv_obj_t* _progressText = nullptr;
    lv_obj_t* _progressBar = nullptr;
    String _failed;                // names of settings that didn't take
    int _written = 0;

    // The loco being edited: as it is in the decoder, and as wanted
    bool _onMain = false;
    int _maker = UNKNOWN, _version = UNKNOWN;
    int _addressWas = 0, _address = 0;
    int _movedFrom = 0;            // old address of a saved loco, just changed
    int16_t _was[SETTINGS], _now[SETTINGS];
    int _cv29Was = UNKNOWN, _cv29 = UNKNOWN;

    // Loco page
    lv_obj_t* _action = nullptr;
    lv_obj_t* _addressRow = nullptr;
    lv_obj_t* _rows[SETTINGS] = {};
    lv_obj_t* _switches[3] = {};

    // Single CV page
    int _cv = 1, _cvValue = UNKNOWN, _cvInDecoder = UNKNOWN;
    lv_obj_t* _cvRow = nullptr;
    lv_obj_t* _valueRow = nullptr;
    lv_obj_t* _bits[8] = {};
    lv_obj_t* _writeBtn = nullptr;

    // Jobs
    void startJob(Job job, std::vector<Command> commands);
    void send();
    void showProgress();
    void reply(bool matches, int value);
    void endJob();
    void failJob(const char* title, const char* text);
    void readLoco();
    void writeLoco();
    void writeMain();

    // Screens
    void newPage(const char* title);
    void openLoco();
    void openMain(uint16_t address);
    void openCV();
    void openAck();
    void openName();
    void showLoco();
    void showCV();
    void editNumber(const char* title, const char* what, uint32_t min, uint32_t max, std::function<void(int)> done);
    void editSetting(int index);

    // Questions and results
    void newPopup(const char* title, const char* text, ThemeColor color = TC_TEXT_PRIMARY);
    lv_obj_t* addButton(const char* text, ThemeColor tone, void (*action)(ProgramUI*));
    void message(const char* title, const char* text, ThemeColor color = TC_TEXT_PRIMARY);
    void closePopup();
    void confirmWrite();
    void showWritten();
    void askDrive();
    void drive(bool join);
    std::function<void()> _afterDiscard;
    void unlessChanged(std::function<void()> next);

    int changes() const;
    bool speedTable() const { return _cv29Was != UNKNOWN && (_cv29Was & 0x10); }
};
