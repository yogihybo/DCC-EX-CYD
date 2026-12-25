#pragma once
#include <stdint.h>

// Rides out a missed touch reading. A resistive screen now and then reads "not
// touched" while a finger slides across it, which would end a drag part way.
// The finger only counts as lifted after two such readings in a row.
class TouchHold {
  public:
    // Pass each reading. Returns whether the screen counts as touched; if a
    // reading was missed, x and y are set to the last good position.
    bool update(bool touched, int& x, int& y) {
        if (touched) {
            _down = true;
            _missed = 0;
            _x = x;
            _y = y;
        } else if (_down) {
            if (++_missed >= RELEASE_READS) _down = false;
            x = _x;
            y = _y;
        }
        return _down;
    }

  private:
    static constexpr int RELEASE_READS = 2;
    bool _down = false;
    int  _missed = 0, _x = 0, _y = 0;
};
