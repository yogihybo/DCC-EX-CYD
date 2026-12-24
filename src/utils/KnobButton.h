#pragma once
#include <stdint.h>

// Turns readings of the knob's push button into a press, then a hold. Since a
// press stops a train, it ignores contact bounce and electrical noise, and does
// nothing until it has seen the button steadily released, so one that is
// unwired or stuck down when switched on is ignored.
class KnobButton {
  public:
    enum class Event : uint8_t { NONE, PRESS, HOLD };

    static constexpr uint32_t ARM_MS = 1000;
    static constexpr uint32_t PRESS_MS = 40;

    void reset() { _armed = _pressed = _held = _wasDown = false; _since = 0; _started = false; }

    // Call often, every 20 ms or so
    Event update(bool down, uint32_t now, uint32_t holdMs) {
        if (!_started || down != _wasDown) {
            _started = true;
            _wasDown = down;
            _since = now;
        }
        const uint32_t steady = now - _since;
        if (!down) {
            if (steady >= ARM_MS) _armed = true;
            if (steady >= PRESS_MS) _pressed = _held = false;
            return Event::NONE;
        }
        if (!_armed) return Event::NONE;
        if (!_pressed && steady >= PRESS_MS) { _pressed = true; return Event::PRESS; }
        if (_pressed && !_held && steady >= holdMs) { _held = true; return Event::HOLD; }
        return Event::NONE;
    }

  private:
    bool _started = false, _armed = false, _wasDown = false, _pressed = false, _held = false;
    uint32_t _since = 0;
};
