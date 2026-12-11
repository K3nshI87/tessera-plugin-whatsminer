#include "../components/whatsminer_card/logic.h"
#include <cassert>
#include <iostream>

using namespace esphome::whatsminer_card;
int main() {
  assert(numeric("126.4") && numeric("0") && numeric("-12.5"));
  for (const char *s : {"", "unknown", "unavailable", "nan", "inf", "12 W", "12bad"}) assert(!numeric(s));
  assert(!known(nullptr) && !known("unknown") && known("not_selected"));
  assert(button_available("unknown"));  // a never-pressed button is usable
  assert(button_available("2026-12-11T12:00:00"));
  assert(!button_available("") && !button_available("unavailable") && !button_available(nullptr));
  assert(error_total(-1, 0, false) == -1);  // omitted/truncated errors are not healthy
  assert(error_total(0, 0, false) == 0);
  assert(error_total(-1, 0, true) == 0);
  assert(error_total(0, 2, false) == 2);  // contradictory zero cannot hide errors
  assert(error_total(7, 2, false) == 7);  // shortened list retains total
  assert(error_total(7, 0, true) == 7);
  assert(!cooling_down(0, 0, false));
  assert(cooling_down(1100, 1000, true));
  assert(!cooling_down(3000, 1000, true));
  assert(cooling_down(100, UINT32_MAX - 100, true));  // millis rollover
  assert(!cooling_down(2100, UINT32_MAX - 100, true));
  std::cout << "Whatsminer state and command regression tests passed\n";
}
