#pragma once
// The locos saved on this throttle: one /locos/<address>.json each, as written by
// the web editor. Everything else in the file (functions) is kept.
#include <Arduino.h>

namespace SavedLocos {
    bool exists(uint16_t address);
    String name(uint16_t address);                      // "" if not saved
    bool save(uint16_t address, const char* name);      // adds it, or renames it
    bool move(uint16_t from, uint16_t to);              // also in the groups
}
