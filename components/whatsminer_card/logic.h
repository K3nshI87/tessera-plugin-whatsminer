#pragma once
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <cstdint>

namespace esphome::whatsminer_card {
inline bool known(const char *s) {
  return s && *s && std::strcmp(s, "unknown") != 0 && std::strcmp(s, "unavailable") != 0;
}
// An HA button's state is its last press timestamp; "unknown" means never pressed.
inline bool button_available(const char *s) {
  return s && *s && std::strcmp(s, "unavailable") != 0;
}
inline bool numeric(const char *s) {
  if (!known(s)) return false;
  char *end = nullptr;
  const double n = std::strtod(s, &end);
  return end != s && *end == '\0' && std::isfinite(n);
}
inline bool cooling_down(uint32_t now, uint32_t last, bool sent) {
  return sent && uint32_t(now - last) < 2000;
}
// A shortened/missing list is not proof that there are no errors.
inline int error_total(int count, int received, bool complete_empty) {
  if (count > 0 || received > 0) return count > received ? count : received;
  return count == 0 || complete_empty ? 0 : -1;
}
}  // namespace esphome::whatsminer_card
