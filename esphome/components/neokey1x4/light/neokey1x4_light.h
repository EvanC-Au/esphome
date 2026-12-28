#pragma once

#include "esphome/components/light/light_output.h"
#include "esphome/components/neokey1x4/neokey1x4.h"

namespace esphome::neokey1x4 {

/// The LED under one key, as an RGB light of its own.
class NeoKey1x4Light final : public light::LightOutput {
 public:
  NeoKey1x4Light(NeoKey1x4Component *parent, uint8_t channel) : parent_(parent), channel_(channel) {}

  light::LightTraits get_traits() override {
    auto traits = light::LightTraits();
    traits.set_supported_color_modes({light::ColorMode::RGB});
    return traits;
  }

  void write_state(light::LightState *state) override {
    float red, green, blue;
    state->current_values_as_rgb(&red, &green, &blue);
    this->parent_->set_pixel(this->channel_, light::to_uint8_scale(red), light::to_uint8_scale(green),
                             light::to_uint8_scale(blue));
  }

 protected:
  NeoKey1x4Component *parent_;
  uint8_t channel_;
};

}  // namespace esphome::neokey1x4
