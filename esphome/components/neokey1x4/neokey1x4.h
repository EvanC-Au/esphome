#pragma once

#include <cstddef>
#include <cstdint>

#include "esphome/components/i2c/i2c.h"
#include "esphome/core/component.h"
#include "esphome/core/defines.h"
#include "esphome/core/gpio.h"
#include "esphome/core/helpers.h"

namespace esphome::neokey1x4 {

static constexpr uint8_t NUM_KEYS = 4;
static constexpr uint8_t BYTES_PER_PIXEL = 3;

// A template on the sensor type keeps binary_sensor.h out of this hub header
template<typename T> inline void publish_key(T *sensor, uint8_t pressed, uint8_t channel) {
  sensor->publish_state((pressed >> channel) & 1);
}

/// Adafruit NeoKey 1x4: four key switches and four NeoPixels behind a "seesaw" I2C co-processor.
class NeoKey1x4Component final : public Component, public i2c::I2CDevice {
 public:
#ifdef USE_NEOKEY1X4_KEYS_PUBLISHER
  HUB_PUBLISHER(keys, uint8_t)
#endif
  void setup() override;
  void loop() override;
  void dump_config() override;

  /// Optional: with the module's INT pin connected, the keys are read when it signals a change instead of on every
  /// loop.
  void set_interrupt_pin(InternalGPIOPin *interrupt_pin) { this->interrupt_pin_ = interrupt_pin; }

  /// Buffer the color of one LED; the next loop() sends all four together.
  void set_pixel(uint8_t channel, uint8_t red, uint8_t green, uint8_t blue);

 protected:
  void finish_setup_();
  bool configure_keys_();
  bool configure_pixels_();
  /// Read the keys into the low four bits of `pressed`, 1 meaning pressed.
  bool read_keys_(uint8_t *pressed);
  bool write_pixels_();

  bool write_seesaw_(uint16_t reg, const uint8_t *data, size_t len);
  bool read_seesaw_(uint16_t reg, uint8_t *data, size_t len);

  InternalGPIOPin *interrupt_pin_{nullptr};
  uint8_t pixels_[NUM_KEYS * BYTES_PER_PIXEL]{};  // In the order the LEDs expect: green, red, blue
  uint8_t hardware_id_{0};
  bool keys_due_{true};      // Read the keys even without an interrupt; only used with an interrupt pin
  bool pixels_dirty_{true};  // Starts true so that LEDs left on before a reboot are cleared
};

}  // namespace esphome::neokey1x4
