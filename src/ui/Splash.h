#pragma once
#include <LVGL_CYD.h>

// Start-up screen. Drawn in code, because a picture takes tens of KB of flash.
// Delete the returned object to clear it.
lv_obj_t* make_splash(lv_obj_t* parent);
