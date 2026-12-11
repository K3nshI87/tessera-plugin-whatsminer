#include "whatsminer_card.h"
#include "logic.h"
#include "esphome/core/hal.h"
#include <algorithm>
#include <cstdio>

namespace esphome::whatsminer_card {
namespace ui = tessera::ui;
using tessera::Font;
using tessera::Tone;
using tessera::Text;
static constexpr const char *KEYS[ENTITY_COUNT] = {
    "hashrate", "power", "temp_min", "temp_max", "status", "errors", "start", "stop", "clear", "reboot",
    "power_profile", "hashrate_profile"};

static std::string plain(const Text &s) { return roomy::plain(s); }
static void visible(lv_obj_t *obj, bool show) {
  if (!obj) return;
  if (show) lv_obj_remove_flag(obj, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
}
static void box(lv_obj_t *obj, int x, int y, int w, int h) {
  lv_obj_set_pos(obj, x, y);
  lv_obj_set_size(obj, std::max(1, w), std::max(1, h));
}
static void fit(lv_obj_t *label, const std::string &text, int w, int h, Font largest = Font::VALUE) {
  Font chosen = Font::BODY;
  for (Font f : {Font::VALUE, Font::HEADLINE, Font::TITLE, Font::BODY}) {
    if (static_cast<int>(f) < static_cast<int>(largest)) continue;
    if (ui::text_width(text, f) <= w && ui::line_height(f) <= h) { chosen = f; break; }
  }
  ui::set_font(label, chosen);
  lv_obj_set_size(label, std::max(1, w), std::max(1, h));
  ui::set_text(label, ui::covers(text, chosen) ? text : "-");
}

struct Key {
  lv_obj_t *block{}, *label{};
  int x = 0, y = 0, w = 0, h = 0;
  bool enabled = false, shown = false;
  void create(lv_obj_t *parent) {
    block = ui::block(parent, theme::TRACK);
    ui::takes_taps(block);
    label = ui::label(block, Font::BODY, theme::INK);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    ui::marquee(label);
  }
  void place(int left, int top, int width, int height) {
    x = left; y = top; w = width; h = height;
    shown = true;
    visible(block, true);
    box(block, x, y, w, h);
  }
  void hide() { shown = false; visible(block, false); }
  void paint(const std::string &text, bool active, bool selected = false) {
    enabled = active;
    ui::set_fill(block, selected && active ? Tone::ACCENT : Tone::NORMAL, theme::TRACK);
    ui::set_color(label, selected && active ? theme::ON_ACCENT : active ? theme::INK : theme::MUTED);
    fit(label, text, std::max(1, w - ui::px(8)), h, Font::BODY);
    lv_obj_set_pos(label, ui::px(4), (h - ui::line_height(Font::BODY)) / 2);
    lv_obj_set_height(label, ui::line_height(Font::BODY));
  }
  bool hit(tessera::Point p) const {
    return shown && enabled && p.x >= x && p.x < x + w && p.y >= y && p.y < y + h;
  }
};

struct State {
  Text values[4], status;
  Text numbers[4], units[4];
  bool buttons[4]{};
  bool selects[2]{};
  Text current[2];
  tessera::List<Text> profiles[2], errors;
  int error_count = -1;

  void take(JsonObjectConst data, bool primary_errors = false) {
    JsonObjectConst entities = data["entities"];
    for (int i = 0; i < 4; ++i) {
      JsonObjectConst e = entities[KEYS[i]];
      const char *s = e["state"] | "";
      std::string value = numeric(s) ? s : "-";
      const char *unit = e["attributes"]["unit_of_measurement"] | "";
      numbers[i] = numeric(s) ? s : "-";
      units[i] = numeric(s) ? unit : "";
      if (value != "-" && *unit) value += std::string(" ") + unit;
      values[i] = value.c_str();
      buttons[i] = button_available(entities[KEYS[6 + i]]["state"] | "") &&
                   (entities[KEYS[6 + i]]["wait"] | "")[0] == '\0';
    }
    status = entities["status"]["state"] | "unknown";
    const bool primary_available = primary_errors && known(data["state"] | "") &&
                                   (data["wait"] | "")[0] == '\0';
    JsonObjectConst e = primary_available ? data : entities["errors"].as<JsonObjectConst>();
    errors.clear();
    int count = -1;
    bool empty = false;
    if (known(e["state"] | "") && (e["wait"] | "")[0] == '\0') {
      JsonVariantConst c = e["attributes"]["error_count"];
      if (c.is<int>() && c.as<int>() >= 0) count = c.as<int>();
      JsonArrayConst list = e["attributes"]["errors"];
      empty = !list.isNull() && list.size() == 0;
      for (JsonObjectConst item : list) {
        if (errors.size() >= 16) break;
        std::string line = item["code"].is<const char *>() ? item["code"].as<const char *>() :
                           item["code"].is<int>() ? std::to_string(item["code"].as<int>()) : "";
        const char *reason = item["reason"] | "";
        if (*reason) { if (!line.empty()) line += ": "; line += reason; }
        const char *stamp = item["timestamp"] | "";
        if (*stamp) { if (!line.empty()) line += " · "; line += stamp; }
        else if (item["timestamp"].is<uint32_t>()) {
          if (!line.empty()) line += " · ";
          line += std::to_string(item["timestamp"].as<uint32_t>());
        }
        if (!line.empty()) errors.push_back(Text(line.c_str()));
      }
      // Entity options cannot map fields or carry lists of objects. The tile's main
      // errors entity maps the first four details into scalar fields in the manifest.
      if (primary_available && errors.empty()) for (int i = 0; i < 4; ++i) {
        std::string line;
        for (const char *part : {"code", "reason", "timestamp"}) {
          const std::string key = "e" + std::to_string(i) + "_" + part;
          const char *value = e["attributes"][key.c_str()] | "";
          if (!*value) continue;
          if (!line.empty()) line += std::strcmp(part, "reason") == 0 ? ": " : " · ";
          line += value;
        }
        if (!line.empty()) errors.push_back(Text(line.c_str()));
      }
      // Do not infer zero from the sensor's state or from an absent attribute.
      error_count = error_total(count, std::max(static_cast<int>(list.size()), static_cast<int>(errors.size())), empty);
    } else error_count = -1;
    for (int i = 0; i < 2; ++i) {
      JsonObjectConst select = entities[KEYS[10 + i]];
      const char *s = select["state"] | "";
      current[i] = s;
      selects[i] = known(s) && (select["wait"] | "")[0] == '\0';
      profiles[i].clear();
      for (JsonVariantConst v : select["attributes"]["options"].as<JsonArrayConst>()) {
        const char *option = v | "";
        // A 48-byte cut can leave only 45 bytes when the next UTF-8 character is four bytes.
        // Keep a full character's margin: never send a potentially cut HA option.
        if (!*option || std::strlen(option) > 44 || profiles[i].size() >= 48) continue;
        const Text value(option);
        if (std::find(profiles[i].begin(), profiles[i].end(), value) == profiles[i].end())
          profiles[i].push_back(value);
      }
    }
  }
};

static const char *status_key(const Text &s) {
  for (const char *key : {"running", "stopped", "starting", "idle", "suspended", "tuning", "unavailable"})
    if (s == key) return key;
  return "unknown";
}
static Tone status_tone(const State &s) {
  if (s.error_count > 0) return Tone::ALERT;
  if (s.status == "running") return Tone::GOOD;
  if (s.status == "stopped" || s.status == "idle" || s.status == "suspended" || s.status == "starting")
    return Tone::BUSY;
  if (s.status == "tuning") return Tone::ACCENT;
  return Tone::NORMAL;
}
static std::string error_text(const tessera::Plugin *p, const State &s) {
  return s.error_count < 0 ? p->text("unknown") : s.error_count == 0 ? p->text("no_errors") :
         tessera::format(p->text("error_count"), s.error_count);
}

class RebootPopup : public tessera::Popup {
 public:
  RebootPopup(WhatsminerCard *plugin, const Text &entity) : plugin_(plugin), entity_(entity) {}
  void open(const tessera::PopupContext &c) override {
    title_ = ui::label(c.parent, Font::TITLE, theme::INK);
    box(title_, 0, 0, c.width - c.corner, c.key);
    ui::marquee(title_);
    note_ = ui::label(c.parent, Font::BODY, theme::INK_SOFT);
    box(note_, 0, c.key + ui::px(4), c.width, ui::line_height(Font::BODY));
    ui::marquee(note_);
    const int gap = ui::px(6), h = std::max(ui::mm(8), ui::line_height(Font::BODY) + gap);
    const int y = c.key + ui::line_height(Font::BODY) + gap * 2;
    yes_.create(c.parent); no_.create(c.parent);
    yes_.place(0, y, (c.width - gap) / 2, h);
    no_.place((c.width + gap) / 2, y, (c.width - gap) / 2, h);
    paint();
  }
  void on_state(JsonObjectConst data) override {
    allowed_ = button_available(data["entities"]["reboot"]["state"] | "") &&
               (data["entities"]["reboot"]["wait"] | "")[0] == '\0';
    paint();
  }
  void on_theme() override { paint(); }
  void on_tap() override {
    const auto point = tessera::tap_point();
    if (no_.hit(point)) { tessera::close_popup(plugin_); return; }
    if (yes_.hit(point) && !entity_.empty()) {
      if (plugin_->press(entity_)) { tessera::close_popup(plugin_); return; }
      failed_ = true;
      paint();
    }
  }
 private:
  void paint() {
    if (!title_) return;
    ui::set_text(title_, plugin_->text("reboot_question"));
    ui::set_color(title_, theme::INK);
    ui::set_color(note_, theme::INK_SOFT);
    ui::set_text(note_, plugin_->text(failed_ ? "failed" : "reboot_hint"));
    yes_.paint(plugin_->text("confirm"), allowed_, true);
    no_.paint(plugin_->text("cancel"), true);
  }
  WhatsminerCard *plugin_;
  Text entity_;
  bool allowed_ = false, failed_ = false;
  lv_obj_t *title_{}, *note_{};
  Key yes_, no_;
};

// One drawing shared by the tile and the enlarged card. All objects are created once.
// On small cards tabs give controls, errors and arbitrarily long profile lists their own room.
class Drawing {
 public:
  explicit Drawing(WhatsminerCard *plugin) : plugin_(plugin) {}
  void create(lv_obj_t *parent, int w, int h, const Config &config, bool detail, bool image_entity) {
    config_ = config; width_ = w; height_ = h; detail_ = detail;
    gap_ = ui::px(6); line_ = ui::line_height(Font::BODY);
    key_h_ = std::max(ui::mm(7), line_ + gap_);
    title_ = ui::label(parent, Font::TITLE, theme::INK);
    ui::marquee(title_);
    status_ = ui::label(parent, Font::BODY, theme::INK);
    dot_ = ui::block(parent, theme::TRACK);
    note_ = ui::label(parent, Font::BODY, theme::INK_SOFT);
    for (int i = 0; i < 4; ++i) {
      panels_[i] = ui::block(parent, theme::TRACK);
      labels_[i] = ui::label(panels_[i], Font::BODY, theme::INK_SOFT);
      values_[i] = ui::label(panels_[i], Font::VALUE, theme::INK);
      units_[i] = ui::label(panels_[i], Font::BODY, theme::INK_SOFT);
      controls_[i].create(parent);
      if (detail_) tabs_[i].create(parent);
    }
    if (detail_) {
      group_.create(parent); prev_.create(parent); next_.create(parent);
      current_ = ui::label(parent, Font::BODY, theme::INK);
      ui::marquee(current_);
      for (int i = 0; i < ROWS; ++i) {
        rows_[i].create(parent);
        error_rows_[i] = ui::label(parent, Font::BODY, theme::INK);
        ui::marquee(error_rows_[i]);
      }
    }
    if (config.image && image_entity && ui::pictures()) {
      picture_ = ui::picture(parent, tessera::Placeholder::NONE);
    }
    layout();
    paint();
  }
  void take(JsonObjectConst data) {
    feedback_.clear();
    const bool primary_errors = !config_.primary_entity.empty() &&
        (config_.entities[5].empty() || config_.entities[5] == config_.primary_entity);
    state_.take(data, primary_errors);
    layout(); paint();
  }
  void theme() { paint(); }
  bool tap() {
    const auto point = tessera::tap_point();
    if (detail_) {
      for (int i = 0; i < 4; ++i) if (tabs_[i].hit(point)) {
        page_ = i; offset_ = 0; layout(); paint(); return true;
      }
      if (page_ == 2 && group_.hit(point)) {
        group_index_ = 1 - group_index_; offset_ = 0; layout(); paint(); return true;
      }
      if ((page_ == 2 || page_ == 3) && prev_.hit(point)) {
        offset_ = std::max(0, offset_ - capacity_); layout(); paint(); return true;
      }
      if ((page_ == 2 || page_ == 3) && next_.hit(point)) {
        offset_ += capacity_; layout(); paint(); return true;
      }
      if (page_ == 2) for (int i = 0; i < capacity_; ++i) if (rows_[i].hit(point)) {
        const int index = offset_ + i;
        if (index >= static_cast<int>(state_.profiles[group_index_].size())) return true;
        const auto &value = state_.profiles[group_index_][index];
        const auto &entity = config_.entities[10 + group_index_];
        if (value == state_.current[group_index_]) return true;
        // No local change to the chosen profile. Tessera's on_state supplies and reconciles the wish.
        const bool ok = tessera::wish(plain(entity), tessera::Wish::OPTION, plain(value));
        feedback_ = ok ? "sent" : "failed";
        paint(); return true;
      }
    }
    for (int i = 0; i < 4; ++i) if (controls_[i].hit(point)) {
      const auto &entity = config_.entities[6 + i];
      if (i == 3) tessera::show_popup(plugin_, [this, entity]() { return new RebootPopup(plugin_, entity); });
      else { feedback_ = plugin_->press(entity) ? "sent" : "failed"; paint(); }
      return true;
    }
    return false;
  }
 private:
  static constexpr int ROWS = 6;
  void layout() {
    for (int i = 0; i < 4; ++i) {
      visible(panels_[i], false); controls_[i].hide();
    }
    visible(picture_, false);
    int y = 0;
    if (detail_) {
      const int tw = (width_ - gap_ * 3) / 4;
      for (int i = 0; i < 4; ++i) tabs_[i].place(i * (tw + gap_), 0, tw, key_h_);
      y = key_h_ + gap_;
      group_.hide(); prev_.hide(); next_.hide(); visible(current_, false);
      for (int i = 0; i < ROWS; ++i) { rows_[i].hide(); visible(error_rows_[i], false); }
    }
    int title_h = ui::line_height(Font::TITLE), space = gap_;
    if (!detail_ && height_ < title_h + 2 * line_ + 2 * space) {
      title_h = line_; space = 0;
    }
    const bool title_shown = !detail_ && height_ >= title_h + 2 * line_;
    ui::set_font(title_, title_h == line_ ? Font::BODY : Font::TITLE);
    box(title_, 0, y, width_, title_h);
    visible(title_, title_shown);
    if (title_shown) y += title_h + space;
    const int dot_size = ui::px(5), dot_room = dot_size + ui::px(5);
    box(dot_, 0, y + (line_ - dot_size) / 2, dot_size, dot_size);
    box(status_, dot_room, y, width_ - dot_room, line_);
    y += line_ + space;
    const int footer = height_ - line_;
    box(note_, 0, footer, width_, line_);
    visible(note_, true);
    if (detail_ && (page_ == 2 || page_ == 3)) {
      visible(status_, false);
      visible(dot_, false);
      y -= line_ + gap_;
      if (page_ == 2) {
        group_.place(0, y, width_, key_h_);
        y += key_h_ + gap_;
        // The group key includes the current value on the smallest glass.
        current_shown_ = height_ >= 4 * key_h_ + 5 * gap_ + 2 * line_;
        if (current_shown_) {
          box(current_, 0, y, width_, line_); visible(current_, true); y += line_ + gap_;
        }
      }
      const bool footer_shown = height_ >= 4 * key_h_ + 5 * gap_ + 2 * line_;
      visible(note_, footer_shown);
      const int end = footer_shown ? footer - gap_ : height_;
      capacity_ = std::max(1, std::min(ROWS, (end - gap_ - key_h_ - y) / (key_h_ + gap_)));
      const int count = page_ == 2 ? static_cast<int>(state_.profiles[group_index_].size()) : static_cast<int>(state_.errors.size());
      if (offset_ >= count) offset_ = count ? (count - 1) / capacity_ * capacity_ : 0;
      for (int i = 0; i < capacity_ && offset_ + i < count; ++i) {
        if (page_ == 2) rows_[i].place(0, y, width_, key_h_);
        else { box(error_rows_[i], 0, y, width_, line_); visible(error_rows_[i], true); }
        y += key_h_ + gap_;
      }
      if (count == 0) {
        box(error_rows_[0], 0, y, width_, line_);
        visible(error_rows_[0], true);
      }
      const int py = end - key_h_;
      prev_.place(0, py, (width_ - gap_) / 2, key_h_);
      next_.place((width_ + gap_) / 2, py, (width_ - gap_) / 2, key_h_);
      return;
    }
    visible(status_, true);
    visible(dot_, true);
    if (detail_ && page_ == 1) {
      // Two columns and two rows on every supported glass.
      const int kh = std::min(key_h_, (footer - y - gap_ * 2) / 2);
      for (int i = 0; i < 4; ++i)
        controls_[i].place((i % 2) * ((width_ + gap_) / 2), y + (i / 2) * (kh + gap_),
                           (width_ - gap_) / 2, kh);
      return;
    }
    const int minimum_row = line_ * 2 + gap_ * 3;
    const bool buttons = !detail_ && width_ >= ui::mm(62) && footer - y >= minimum_row * 2 + key_h_ + gap_ * 3;
    const int bottom = footer - gap_ - (buttons ? key_h_ + gap_ : 0);
    int available = bottom - y;
    if (picture_ && width_ >= ui::mm(65) && available >= minimum_row * 2 + ui::mm(18)) {
      const int ph = std::min(ui::mm(28), available - minimum_row * 2 - gap_);
      box(picture_, 0, y, width_, ph); visible(picture_, true); y += ph + gap_; available -= ph + gap_;
    }
    const int count = available >= minimum_row * 2 ? 4 : available >= minimum_row ? 2 : 0;
    const int cell_w = (width_ - gap_) / 2;
    const int row_h = count == 4 ? available / 2 : available;
    split_units_ = row_h >= 4 * line_ + 4 * gap_;
    const int pad = split_units_ ? gap_ : std::max(1, ui::px(2));
    metric_width_ = std::max(1, cell_w - 2 * pad);
    value_height_ = std::max(line_, row_h - line_ - gap_ - 2 * pad - (split_units_ ? line_ + gap_ : 0));
    for (int i = 0; i < count; ++i) {
      const int x = (i % 2) * (cell_w + gap_), top = y + (i / 2) * row_h;
      box(panels_[i], x, top, cell_w, row_h - gap_);
      box(labels_[i], pad, pad, metric_width_, line_);
      const int vh = split_units_ ? std::min(value_height_, ui::line_height(Font::DIGITS)) : value_height_;
      const int vy = split_units_ ? line_ + gap_ + (value_height_ - vh) / 2 : line_ + pad;
      box(values_[i], pad, vy, metric_width_, vh);
      box(units_[i], pad, vy + vh + gap_, metric_width_, line_);
      visible(units_[i], split_units_);
      visible(panels_[i], true);
    }
    if (buttons) for (int i = 0; i < 4; ++i)
      controls_[i].place(i * ((width_ + gap_) / 4), footer - key_h_ - gap_,
                         (width_ - gap_ * 3) / 4, key_h_);
  }
  void paint() {
    if (!title_) return;
    ui::set_text(title_, config_.name.empty() ? plugin_->text(config_.model.c_str()) : plain(config_.name));
    ui::set_color(title_, theme::INK);
    ui::set_text(status_, plugin_->text(status_key(state_.status)));
    ui::set_color(status_, theme::INK);
    ui::set_fill(dot_, status_tone(state_), theme::MUTED);
    std::string note = error_text(plugin_, state_);
    if (!feedback_.empty() && state_.error_count <= 0) note = plugin_->text(feedback_.c_str());
    if (detail_ && page_ == 2 && state_.profiles[group_index_].empty()) note = plugin_->text("no_profiles");
    if (detail_ && page_ == 3 && state_.error_count > 0 && state_.errors.empty()) note = plugin_->text("details_missing");
    fit(note_, note, width_, line_, Font::BODY);
    ui::set_tone(note_, state_.error_count > 0 ? Tone::ALERT : Tone::NORMAL, theme::INK_SOFT);
    for (int i = 0; i < 4; ++i) {
      fit(labels_[i], plugin_->text(KEYS[i]), metric_width_, line_, Font::BODY);
      ui::set_color(labels_[i], theme::INK_SOFT);
      ui::set_fill(panels_[i], Tone::NORMAL, theme::TRACK);
      const std::string number = state_.numbers[i].empty() ? "-" : plain(state_.numbers[i]);
      if (split_units_ && ui::covers(number, Font::DIGITS) && ui::text_width(number, Font::DIGITS) <= metric_width_ &&
          ui::line_height(Font::DIGITS) <= value_height_) {
        ui::set_font(values_[i], Font::DIGITS);
        ui::set_text(values_[i], number);
      } else {
        fit(values_[i], split_units_ ? number : state_.values[i].empty() ? "-" : plain(state_.values[i]),
            metric_width_, std::min(value_height_, split_units_ ? ui::line_height(Font::DIGITS) : value_height_));
      }
      ui::set_color(values_[i], theme::INK);
      ui::set_text(units_[i], plain(state_.units[i]));
      ui::set_color(units_[i], theme::INK_SOFT);
      controls_[i].paint(plugin_->text(KEYS[6 + i]), state_.buttons[i] && !config_.entities[6 + i].empty(), i == 0);
      if (detail_) tabs_[i].paint(plugin_->text(i == 0 ? "overview" : i == 1 ? "controls" : i == 2 ? "profiles" : "errors"), true, page_ == i);
    }
    if (detail_ && (page_ == 2 || page_ == 3)) {
      const auto &list = state_.profiles[group_index_];
      const auto &current = state_.current[group_index_];
      const std::string current_text = current == "not_selected" ? plugin_->text("not_selected") : known(current.c_str()) ? plain(current) : plugin_->text("unknown");
      std::string group_text = plugin_->text(KEYS[10 + group_index_]);
      if (!current_shown_) group_text += ": " + current_text;
      group_.paint(group_text, true);
      ui::set_text(current_, current_text);
      ui::set_color(current_, theme::INK);
      const int count = page_ == 2 ? static_cast<int>(list.size()) : static_cast<int>(state_.errors.size());
      if (count == 0) {
        ui::set_text(error_rows_[0], page_ == 2 ? plugin_->text("no_profiles") :
                     state_.error_count > 0 ? plugin_->text("details_missing") : error_text(plugin_, state_));
        ui::set_color(error_rows_[0], theme::INK);
      }
      prev_.paint(plugin_->text("previous"), offset_ > 0);
      next_.paint(plugin_->text("next"), offset_ + capacity_ < count);
      for (int i = 0; i < capacity_ && offset_ + i < count; ++i) {
        const int index = offset_ + i;
        if (page_ == 2) rows_[i].paint(list[index] == "not_selected" ? plugin_->text("not_selected") : plain(list[index]),
                                      state_.selects[group_index_] && !config_.entities[10 + group_index_].empty(), list[index] == current);
        else { ui::set_text(error_rows_[i], plain(state_.errors[index])); ui::set_color(error_rows_[i], theme::INK); }
      }
    }
    if (picture_) {
      const char *path = config_.model == "m50s" ? "/local/whatsminer/m50s.png" :
                         config_.model == "m30spp" ? "/local/whatsminer/m30s++.png" :
                         config_.model == "m30sp" ? "/local/whatsminer/m30s+.png" :
                         config_.model == "m61" ? "/local/whatsminer/m61.png" : "";
      ui::set_picture(picture_, path, tessera::Fit::CONTAIN);
    }
  }
  WhatsminerCard *plugin_;
  Config config_;
  State state_;
  Text feedback_;
  int width_ = 0, height_ = 0, gap_ = 0, line_ = 0, key_h_ = 0;
  int metric_width_ = 1, value_height_ = 1;
  int page_ = 0, group_index_ = 0, offset_ = 0, capacity_ = 1;
  bool detail_ = false, current_shown_ = false, split_units_ = false;
  lv_obj_t *title_{}, *status_{}, *dot_{}, *note_{}, *picture_{}, *current_{};
  lv_obj_t *panels_[4]{}, *labels_[4]{}, *values_[4]{}, *units_[4]{}, *error_rows_[ROWS]{};
  Key controls_[4], tabs_[4], group_, prev_, next_, rows_[ROWS];
};

class MinerTile : public tessera::Tile {
 public:
  explicit MinerTile(WhatsminerCard *plugin) : plugin_(plugin), drawing_(plugin) {}
  ~MinerTile() override { plugin_->unbind(&config_); }
  void create(const tessera::TileContext &c) override {
    tile_ = c.tile; entity_ = c.entity ? c.entity : "";
    config_.primary_entity = entity_;
    config_.name = c.options["miner_name"] | "";
    if (config_.name.empty()) config_.name = c.name ? c.name : "";
    config_.model = c.options["model"] | "other";
    config_.image = c.options["show_image"] | false;
    for (int i = 0; i < ENTITY_COUNT; ++i) config_.entities[i] = c.options[KEYS[i]] | "";
    plugin_->bind(tile_, &config_);
    drawing_.create(c.parent, c.width, c.height, config_, false, !entity_.empty());
  }
  void on_state(JsonObjectConst data) override { drawing_.take(data); }
  void on_theme() override { drawing_.theme(); }
  void on_tap() override {
    if (!drawing_.tap()) tessera::open_card(plugin_->plugin_id(), "detail", plain(entity_), tile_, plain(config_.name));
  }
 private:
  WhatsminerCard *plugin_;
  Config config_;
  Drawing drawing_;
  Text entity_;
  int tile_ = -1;
};

class MinerDetail : public tessera::Card {
 public:
  explicit MinerDetail(WhatsminerCard *plugin) : plugin_(plugin), drawing_(plugin) {}
  void open(const tessera::CardContext &c) override {
    drawing_.create(c.parent, c.width, c.height, plugin_->config(c.tile), true, c.entity && *c.entity);
  }
  void on_state(JsonObjectConst data) override { drawing_.take(data); }
  void on_theme() override { drawing_.theme(); }
  void on_tap() override { drawing_.tap(); }
 private:
  WhatsminerCard *plugin_;
  Drawing drawing_;
};

void WhatsminerCard::bind(int tile, const Config *config) {
  unbind(config);
  bindings_.push_back({tile, config});
}
void WhatsminerCard::unbind(const Config *config) {
  bindings_.erase(std::remove_if(bindings_.begin(), bindings_.end(),
                               [config](const Binding &b) { return b.config == config; }), bindings_.end());
}
Config WhatsminerCard::config(int tile) const {
  for (const auto &b : bindings_) if (b.tile == tile) return *b.config;
  return {};
}
bool WhatsminerCard::press(const Text &entity) {
  if (entity.empty() || plain(entity).rfind("button.", 0) != 0) return false;
  const uint32_t now = millis();
  for (const auto &p : presses_) if (p.entity == entity && cooling_down(now, p.at, true)) return false;
  if (!tessera::action("button.press", plain(entity))) return false;
  presses_.erase(std::remove_if(presses_.begin(), presses_.end(),
                              [now](const Press &p) { return !cooling_down(now, p.at, true); }), presses_.end());
  if (presses_.size() >= 16) presses_.erase(presses_.begin());
  presses_.push_back({entity, now});
  return true;
}
void WhatsminerCard::setup() {
  add_tile("card", [this]() { return new MinerTile(this); });
  add_card("detail", [this]() { return new MinerDetail(this); }, true);
}
}  // namespace esphome::whatsminer_card
