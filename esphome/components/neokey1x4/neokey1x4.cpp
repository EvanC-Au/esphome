#include "neokey1x4.h"

#include <cstring>

#include "esphome/core/hal.h"
#include "esphome/core/log.h"

namespace esphome::neokey1x4 {

ESPHOME_LOG_TAG(TAG, "neokey1x4");

// Seesaw registers: module in the high byte, function in the low byte. Values are big-endian.
static constexpr uint16_t REG_STATUS_HW_ID = 0x0001;
static constexpr uint16_t REG_STATUS_SWRST = 0x007F;
static constexpr uint16_t REG_GPIO_DIRCLR_BULK = 0x0103;
static constexpr uint16_t REG_GPIO_BULK = 0x0104;
static constexpr uint16_t REG_GPIO_BULK_SET = 0x0105;
static constexpr uint16_t REG_GPIO_INTENSET = 0x0108;
static constexpr uint16_t REG_GPIO_PULLENSET = 0x010B;
static constexpr uint16_t REG_NEOPIXEL_PIN = 0x0E01;
static constexpr uint16_t REG_NEOPIXEL_SPEED = 0x0E02;
static constexpr uint16_t REG_NEOPIXEL_BUF_LENGTH = 0x0E03;
static constexpr uint16_t REG_NEOPIXEL_BUF = 0x0E04;
static constexpr uint16_t REG_NEOPIXEL_SHOW = 0x0E05;

static constexpr uint8_t FIRST_KEY_PIN = 4;  // Keys are on pins 4 to 7
static constexpr uint8_t KEY_MASK = 0x0F << FIRST_KEY_PIN;
static constexpr uint8_t NEOPIXEL_PIN = 3;
static constexpr uint8_t NEOPIXEL_SPEED_800KHZ = 1;

static constexpr uint32_t RESET_TIME_MS = 500;
static constexpr uint32_t READ_DELAY_US = 250;
// With an interrupt pin, also read the keys this often: catches a missed interrupt or a disconnected module
static constexpr uint32_t BACKUP_READ_INTERVAL_MS = 1000;

void NeoKey1x4Component::setup() {
  this->disable_loop();
  const uint8_t reset = 0xFF;
  if (!this->setup_check(this->write_seesaw_(REG_STATUS_SWRST, &reset, 1)))
    return;
  this->set_timeout(RESET_TIME_MS, [this]() { this->finish_setup_(); });
}

void NeoKey1x4Component::finish_setup_() {
  if (!this->setup_check(this->read_seesaw_(REG_STATUS_HW_ID, &this->hardware_id_, 1) && this->configure_keys_() &&
                         this->configure_pixels_()))
    return;
  if (setup_wake_interrupt(this->interrupt_pin_, this, gpio::INTERRUPT_FALLING_EDGE)) {
    this->set_interval(BACKUP_READ_INTERVAL_MS, [this]() {
      this->keys_due_ = true;
      this->enable_loop();
    });
  }
  this->enable_loop();
}

bool NeoKey1x4Component::configure_keys_() {
  // Inputs with pull-ups; the output level selects the pull direction
  const uint8_t mask[4] = {0, 0, 0, KEY_MASK};
  return this->write_seesaw_(REG_GPIO_DIRCLR_BULK, mask, sizeof(mask)) &&
         this->write_seesaw_(REG_GPIO_PULLENSET, mask, sizeof(mask)) &&
         this->write_seesaw_(REG_GPIO_BULK_SET, mask, sizeof(mask)) &&
         (this->interrupt_pin_ == nullptr || this->write_seesaw_(REG_GPIO_INTENSET, mask, sizeof(mask)));
}

bool NeoKey1x4Component::configure_pixels_() {
  const uint8_t length[2] = {0, sizeof(this->pixels_)};
  return this->write_seesaw_(REG_NEOPIXEL_SPEED, &NEOPIXEL_SPEED_800KHZ, 1) &&
         this->write_seesaw_(REG_NEOPIXEL_BUF_LENGTH, length, sizeof(length)) &&
         this->write_seesaw_(REG_NEOPIXEL_PIN, &NEOPIXEL_PIN, 1);
}

void NeoKey1x4Component::loop() {
  bool ok = true;

#ifdef USE_NEOKEY1X4_KEYS_PUBLISHER
  // INT stays low from a press or release until the keys are read
  const bool read_keys = this->interrupt_pin_ == nullptr || this->keys_due_ || !this->interrupt_pin_->digital_read();
  if (this->keys_publisher_ != nullptr && read_keys) {
    uint8_t pressed;
    // On a failed read the keys keep their state instead of reporting a release
    ok = this->read_keys_(&pressed);
    this->keys_due_ = !ok;
    if (ok)
      this->keys_publisher_(pressed);
  }
#endif

  if (this->pixels_dirty_) {
    // Stays dirty after a failed write, so the next loop tries again
    this->pixels_dirty_ = !this->write_pixels_();
    ok = ok && !this->pixels_dirty_;
  }

  // Sleep until the next interrupt, color change or backup read
  if (this->status_comm_result(ok) && this->interrupt_pin_ != nullptr && this->interrupt_pin_->digital_read())
    this->disable_loop();
}

void NeoKey1x4Component::dump_config() {
  ESP_LOGCONFIG(TAG,
                "NeoKey 1x4:\n"
                "  Hardware ID: 0x%02X",
                this->hardware_id_);
  LOG_I2C_DEVICE(this);
  LOG_PIN("  Interrupt Pin: ", this->interrupt_pin_);
}

void NeoKey1x4Component::set_pixel(uint8_t channel, uint8_t red, uint8_t green, uint8_t blue) {
  uint8_t *pixel = &this->pixels_[channel * BYTES_PER_PIXEL];
  pixel[0] = green;
  pixel[1] = red;
  pixel[2] = blue;
  // Already dirty means that loop() is still running, or that setup has not finished and will start it
  if (!this->pixels_dirty_)
    this->enable_loop();
  this->pixels_dirty_ = true;
}

bool NeoKey1x4Component::read_keys_(uint8_t *pressed) {
  uint8_t pins[4];
  if (!this->read_seesaw_(REG_GPIO_BULK, pins, sizeof(pins)))
    return false;
  // A pressed key pulls its pin low
  *pressed = static_cast<uint8_t>(~pins[3] & KEY_MASK) >> FIRST_KEY_PIN;
  return true;
}

bool NeoKey1x4Component::write_pixels_() {
  uint8_t data[2 + sizeof(this->pixels_)] = {0, 0};  // Starts with the 16-bit offset into the LED buffer
  std::memcpy(data + 2, this->pixels_, sizeof(this->pixels_));
  return this->write_seesaw_(REG_NEOPIXEL_BUF, data, sizeof(data)) &&
         this->write_seesaw_(REG_NEOPIXEL_SHOW, nullptr, 0);
}

bool NeoKey1x4Component::write_seesaw_(uint16_t reg, const uint8_t *data, size_t len) {
  return this->write_register16(reg, data, len) == i2c::ERROR_OK;
}

bool NeoKey1x4Component::read_seesaw_(uint16_t reg, uint8_t *data, size_t len) {
  // The seesaw needs time to prepare the answer, so this cannot be a combined write and read
  if (!this->write_seesaw_(reg, nullptr, 0))
    return false;
  delayMicroseconds(READ_DELAY_US);
  return this->read(data, len) == i2c::ERROR_OK;
}

}  // namespace esphome::neokey1x4
