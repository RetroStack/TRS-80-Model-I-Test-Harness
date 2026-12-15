#ifndef REFUSED_ROW_H
#define REFUSED_ROW_H

#include <stdint.h>

// The menu row whose action could not take the bus. Its value reads "No bus"
// (busRefusedRowValue(), BusRefusal.h) until the next press on a row: the
// harness sends this one no notification on a small panel
// (notifyIfShown(), Texts.h), and on any panel a notification is gone
// before the row is looked at again. A byte per menu.
class RefusedRow {
 public:
  RefusedRow() : _row(-1) {}
  void mark(uint8_t row) {
    _row = (int8_t)row;
  }
  void clear() {
    _row = -1;
  }
  bool is(uint8_t row) const {
    return _row == (int8_t)row;
  }
  bool any() const {
    return _row >= 0;
  }

 private:
  int8_t _row;  // the row that was refused, or -1
};

#endif  // REFUSED_ROW_H
