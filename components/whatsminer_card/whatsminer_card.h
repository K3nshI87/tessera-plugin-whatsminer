#pragma once
#include "esphome/core/component.h"
#include "esphome/components/smart_display/plugin_api.h"

namespace esphome::whatsminer_card {
constexpr int ENTITY_COUNT = 12;
struct Config {
  tessera::Text name, model, primary_entity;
  tessera::Text entities[ENTITY_COUNT];
  bool image = false;
};
class WhatsminerCard : public Component, public tessera::Plugin {
 public:
  void setup() override;
  float get_setup_priority() const override { return setup_priority::DATA; }
  void bind(int tile, const Config *config);
  void unbind(const Config *config);
  Config config(int tile) const;
  bool press(const tessera::Text &entity);
 private:
  struct Binding { int tile; const Config *config; };
  struct Press { tessera::Text entity; uint32_t at; };
  tessera::List<Binding> bindings_;
  tessera::List<Press> presses_;
};
}  // namespace esphome::whatsminer_card
