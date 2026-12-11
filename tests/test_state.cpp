// Compile against the bench's real ESPHome / ArduinoJson / LVGL headers.
// Unused drawing sections are discarded by the linker; this exercises the actual state parser.
#include "../components/whatsminer_card/whatsminer_card.cpp"
#include <cassert>
#include <iostream>

using namespace esphome::whatsminer_card;
int main() {
  JsonDocument doc;
  State s;
  s.take(doc.as<JsonObjectConst>());
  assert(s.values[0] == "-" && s.error_count == -1 && !s.buttons[0]);

  auto entities = doc["entities"].to<JsonObject>();
  entities["hashrate"]["state"] = "126.4";
  entities["hashrate"]["attributes"]["unit_of_measurement"] = "TH/s";
  entities["power"]["state"] = "unavailable";
  entities["start"]["state"] = "unknown";
  entities["stop"]["state"] = "unavailable";
  entities["errors"]["state"] = "0";
  s.take(doc.as<JsonObjectConst>());
  assert(s.values[0] == "126.4 TH/s" && s.values[1] == "-");
  assert(s.buttons[0] && !s.buttons[1]);
  assert(s.error_count == -1);  // no errors attribute was received

  entities["errors"]["attributes"]["error_count"] = 0;
  s.take(doc.as<JsonObjectConst>());
  assert(s.error_count == 0);
  auto error = entities["errors"]["attributes"]["errors"].to<JsonArray>().add<JsonObject>();
  error["code"] = 110;
  error["reason"] = "Fan speed";
  error["timestamp"] = "2026-12-11T12:00:00";
  s.take(doc.as<JsonObjectConst>());
  assert(s.error_count == 1 && s.errors.size() == 1);
  assert(plain(s.errors[0]).find("110: Fan speed") == 0);
  entities["errors"]["state"] = "unknown";
  s.take(doc.as<JsonObjectConst>());
  assert(s.error_count == -1 && s.errors.empty());  // stale attributes do not prove health

  doc["state"] = "1";
  doc["attributes"]["error_count"] = 1;
  doc["attributes"]["e0_code"] = "110";
  doc["attributes"]["e0_reason"] = "Fan speed";
  s.take(doc.as<JsonObjectConst>(), true);
  assert(s.error_count == 1 && s.errors.size() == 1 && s.errors[0] == "110: Fan speed");
  // The mapped main part can exceed its wire share; the independent count remains useful.
  doc["wait"] = "too_large";
  entities["errors"]["state"] = "7";
  entities["errors"]["attributes"]["error_count"] = 7;
  entities["errors"]["attributes"].remove("errors");
  s.take(doc.as<JsonObjectConst>(), true);
  assert(s.error_count == 7 && s.errors.empty());
  doc.remove("wait");
  entities["errors"]["state"] = "unknown";
  // An unrelated main entity's fields must not be used by the option-only path.
  s.take(doc.as<JsonObjectConst>(), false);
  assert(s.error_count == -1 && s.errors.empty());

  entities["power_profile"]["state"] = "not_selected";
  auto options = entities["power_profile"]["attributes"]["options"].to<JsonArray>();
  options.add("not_selected"); options.add("3300 W"); options.add("3300 W");
  options.add("This profile label is too long and could be truncated on the wire");
  options.add("123456789012345678901234567890123456789012345");  // 45 bytes: possibly UTF-8-truncated
  s.take(doc.as<JsonObjectConst>());
  assert(s.selects[0] && s.current[0] == "not_selected");
  assert(s.profiles[0].size() == 2 && s.profiles[0][1] == "3300 W");
  entities["power_profile"]["state"] = "unavailable";
  s.take(doc.as<JsonObjectConst>());
  assert(!s.selects[0]);
  entities["start"]["wait"] = "too_large";
  s.take(doc.as<JsonObjectConst>());
  assert(!s.buttons[0]);

  // Another tile has no relationship to this parser's saved state.
  State second;
  JsonDocument empty;
  second.take(empty.as<JsonObjectConst>());
  assert(second.profiles[0].empty() && second.values[0] == "-" && !second.buttons[0]);
  assert(s.values[0] == "126.4 TH/s");
  std::cout << "Actual HA state parser regression tests passed\n";
}
