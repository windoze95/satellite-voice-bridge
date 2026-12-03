#pragma once

#include "driver/gpio.h"
#include "esp_pm.h"
#include "esp_sleep.h"
#include "esp_timer.h"
#include "esphome/components/i2c/i2c.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"
#include "freertos/FreeRTOS.h"

namespace sticks3_idle {

inline esp_pm_lock_handle_t active_lock{};
inline int64_t window_start_us{};
inline portMUX_TYPE counter_lock = portMUX_INITIALIZER_UNLOCKED;
inline uint32_t total_sleep_us{};
inline uint32_t previous_sleep_us{};

// The M5PM1 drives the green power-button LED. Preserve its charger and rail bits.
inline void keep_power_led_off(esphome::i2c::I2CDevice &pmic) {
  constexpr uint8_t power_config = 0x06;
  constexpr uint8_t led_enable = 1u << 4;
  for (unsigned attempt = 0; attempt < 4; ++attempt) {
    uint8_t config;
    if (pmic.read_byte(power_config, &config)) {
      if (!(config & led_enable)) {
        ESP_LOGD("power_led", "M5PM1 LED_EN=0 (read back)");
        return;
      }
      if (pmic.write_byte(power_config, config & ~led_enable)) {
        ESP_LOGD("power_led", "Cleared M5PM1 LED_EN");
      }
    }
    esphome::delay(5);  // A sleeping PMIC can NACK the first read.
  }
  ESP_LOGW("power_led", "Could not confirm LED_EN=0");
}

// Called in the IDF idle task. Only count sleep that actually produced a wake cause.
static esp_err_t IRAM_ATTR on_wake(int64_t duration_us, void *) {
  if (duration_us > 0 && esp_sleep_get_wakeup_cause() != ESP_SLEEP_WAKEUP_UNDEFINED) {
    portENTER_CRITICAL(&counter_lock);
    total_sleep_us += static_cast<uint32_t>(duration_us);
    portEXIT_CRITICAL(&counter_lock);
  }
  return ESP_OK;
}

inline bool succeeded(esp_err_t result, const char *operation) {
  if (result == ESP_OK) return true;
  ESP_LOGE("stick_idle", "%s failed: %s", operation, esp_err_to_name(result));
  return false;
}

inline uint32_t sleep_counter() {
  portENTER_CRITICAL(&counter_lock);
  const uint32_t total = total_sleep_us;
  portEXIT_CRITICAL(&counter_lock);
  return total;
}

inline void setup(uint8_t front_pin, uint8_t side_pin) {
  if (!succeeded(gpio_wakeup_enable(static_cast<gpio_num_t>(front_pin), GPIO_INTR_LOW_LEVEL), "Front wake") ||
      !succeeded(gpio_wakeup_enable(static_cast<gpio_num_t>(side_pin), GPIO_INTR_LOW_LEVEL), "Side wake") ||
      !succeeded(esp_sleep_enable_gpio_wakeup(), "GPIO wake")) return;

  esp_pm_lock_handle_t lock{};
  if (!succeeded(esp_pm_lock_create(ESP_PM_CPU_FREQ_MAX, 0, "sticks3_active", &lock), "Create active lock")) return;
  if (!succeeded(esp_pm_lock_acquire(lock), "Acquire active lock")) {
    esp_pm_lock_delete(lock);
    return;
  }
  esp_pm_config_t config{};
  config.max_freq_mhz = CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ;
  config.min_freq_mhz = 40;
  config.light_sleep_enable = true;
  if (!succeeded(esp_pm_configure(&config), "Configure automatic light sleep")) {
    esp_pm_lock_release(lock);
    esp_pm_lock_delete(lock);
    return;
  }
  active_lock = lock;
  esp_pm_sleep_cbs_register_config_t callbacks{};
  callbacks.exit_cb = on_wake;
  succeeded(esp_pm_light_sleep_register_cbs(&callbacks), "Register sleep counter");
}

// Sample with the existing battery poll and once more when the user wakes the screen.
inline void report() {
  if (!window_start_us) return;
  const int64_t now = esp_timer_get_time();
  const uint32_t total = sleep_counter();
  ESP_LOGD("stick_idle", "Light sleep %u ms in %lld ms idle",
           static_cast<unsigned>((total - previous_sleep_us) / 1000), (now - window_start_us) / 1000);
  window_start_us = now;
  previous_sleep_us = total;
}

inline void allow_sleep() {
  if (active_lock == nullptr || window_start_us) return;
  if (!succeeded(esp_pm_lock_release(active_lock), "Release active lock")) return;
  window_start_us = esp_timer_get_time();
  previous_sleep_us = sleep_counter();
}

inline void keep_awake() {
  if (!window_start_us) return;
  if (!succeeded(esp_pm_lock_acquire(active_lock), "Acquire active lock")) return;
  report();
  window_start_us = 0;
}

}  // namespace sticks3_idle
