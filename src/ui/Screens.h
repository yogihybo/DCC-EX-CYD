#pragma once
// The building blocks every sub-menu is made from, so they all look and behave alike:
//   Screen — anything you open: fills the space below the status bar, with a back
//            arrow, a title and optionally one button on the right.
//   Popup  — a short question or message over whatever is open.
//   Keypad — the one screen for entering a number.
#include <LVGL_CYD.h>
#include <functional>
#include "LVGL_Layouts.h"
#include "Theme.h"

struct Screen {
    lv_obj_t* root = nullptr; // delete this to close the screen
    lv_obj_t* body = nullptr; // scrolling column for the content
};

// Shared geometry, in pixels
#if TFT_HEIGHT >= 480
static constexpr int SCREEN_MARGIN = 10, SCREEN_HEAD = 46, SCREEN_GAP = 6, SCREEN_ROW = 46, SCREEN_ACTION_W = 72;
#else
static constexpr int SCREEN_MARGIN = 6,  SCREEN_HEAD = 36, SCREEN_GAP = 4, SCREEN_ROW = 34, SCREEN_ACTION_W = 54;
#endif
static constexpr int STATUS_BAR_H = 30;
static constexpr int SCREEN_BODY_Y = SCREEN_HEAD + 2 * SCREEN_MARGIN;
static constexpr int SCREEN_BODY_H = TFT_HEIGHT - STATUS_BAR_H - SCREEN_BODY_Y;

Screen make_screen(const char* title, lv_event_cb_t onBack, void* user);
// The button at the right of the title
lv_obj_t* screen_action(const Screen& s, const char* text, lv_event_cb_t cb, void* user);
// Full-width row: text on the left, and on the right a value or (if null) an arrow
lv_obj_t* make_list_row(lv_obj_t* parent, const char* text, const char* value, lv_event_cb_t cb, void* user);
// Full-width button with centred text
lv_obj_t* make_wide_btn(lv_obj_t* parent, const char* text, lv_event_cb_t cb, void* user);
// Section heading and small note, as on the Settings tab
lv_obj_t* make_heading(lv_obj_t* parent, const char* text);
lv_obj_t* make_note(lv_obj_t* parent, const char* text);
// Shortened with ".." if it's wider than maxW
String fit_text(String text, const lv_font_t* font, int maxW);
// Row for side-by-side buttons; give them flex_grow
lv_obj_t* make_btn_row(lv_obj_t* parent, int height);
// Shows a letter keyboard while a text field on the screen is being edited. The
// field gets LV_EVENT_READY, _CANCEL or _DEFOCUSED when editing ends.
void screen_text_input(const Screen& s, lv_obj_t* textarea);
// Safe to call from an event of something on the screen; clears the pointer
void close_screen(lv_obj_t*& root);

struct Popup {
    lv_obj_t* root = nullptr;
    lv_obj_t* panel = nullptr;
    lv_obj_t* buttons = nullptr;
};
Popup make_popup(const char* title, const char* text, ThemeColor titleColor = TC_TEXT_PRIMARY);
// Any tap on a button closes the popup, then calls cb (which may be null).
// tone: TC_TEXT_PRIMARY for a plain grey button, else as set_btn_tone()
lv_obj_t* popup_button(Popup& p, const char* text, ThemeColor tone, lv_event_cb_t cb, void* user);

// OK is only offered between min and max. Closes itself, then calls done or back.
lv_obj_t* open_keypad(const char* title, const char* what, uint32_t min, uint32_t max,
                      std::function<void(uint32_t)> done, std::function<void()> back = nullptr);
