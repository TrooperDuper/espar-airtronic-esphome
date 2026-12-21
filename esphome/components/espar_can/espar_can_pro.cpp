// =============================================================================
// EASYSTART PRO — what the Pro (control unit 1) says on the bus, decoded
// =============================================================================
// Listen only: nothing here sends a frame. Works in every mode (the component
// replacing the Pro sees no Pro frames, so these entities simply stay empty).
//
//   0x54 D3–D4  setpoint, 0.1 °C LE (heat only; FE FF = none)
//   0x54 D5–D6  the Pro's room temperature, (°C + 50) × 10 LE
//   0x67–0x69   timers 1–3: B0 setpoint 0.1 °C, B1 weekdays (bit 1 Monday … bit 7
//               Sunday), B2 bits 0–4 hour, B3 bits 0–5 minute, B4 mode (01 heat,
//               02 fan, 03 residual heat), B5 bit 7 active + bits 0–6 minutes,
//               B6 change counter
//   0x5D, 0x5E  event and countdown of a run: shown raw (hex) for reverse engineering
//   0x10A       clock: B0 bits 0–2 weekday (Monday = 0), B1 bits 2–7 minute and
//               bits 0/1 = weekday set / time set, B3 bits 0–4 hour
//   0x2C4 D5–D6 the temperature the heater regulates on, (°C + 50) × 10 LE
//
// Checked on an Airtronic D2 24 V with an EasyStart Pro on 2026-12-13 (settings
// changed on the Pro, frames read on the bus). Layout first described for the
// Hydronic S3 by farnham26.
//
// The Pro sends its timers and clock only at power-up and when a setting is
// confirmed, so the last ones seen are kept in flash and shown again after a reboot.
// =============================================================================

#include "espar_can.h"
#include "esphome/core/log.h"
#include "esphome/core/hal.h"
#include "esphome/core/helpers.h"
#include <cmath>
#include <cstdio>
#include <cstring>

namespace esphome {
namespace espar_can {

static const char *const TAG = "espar_can.pro";
static constexpr uint32_t PRO_CLOCK_CHECK_MS = 60000;

std::string EsparCanComponent::pro_timer_text_(const uint8_t *d) {
  static const char *const DAYS[7] = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};
  const uint8_t mask = d[1] & 0xFE;
  std::string days;
  if (mask == 0xFE) days = "Every day";
  else if (mask == 0x3E) days = "Mon-Fri";
  else if (mask == 0xC0) days = "Sat-Sun";
  else if (mask == 0x00) days = "No day";
  else {
    for (uint8_t i = 0; i < 7; i++)
      if (mask & (1 << (i + 1))) {
        if (!days.empty()) days += " ";
        days += DAYS[i];
      }
  }
  char mode[24];
  switch (d[4]) {
    case 0x01: snprintf(mode, sizeof(mode), "heat %.1f C", d[0] / 10.0f); break;
    case 0x02: snprintf(mode, sizeof(mode), "fan"); break;
    case 0x03: snprintf(mode, sizeof(mode), "residual heat"); break;
    default:   snprintf(mode, sizeof(mode), "mode %02X", d[4]); break;
  }
  char out[96];
  snprintf(out, sizeof(out), "%s %02u:%02u, %s, %u min, %s", days.c_str(), (unsigned) (d[2] & 0x1F),
           (unsigned) (d[3] & 0x3F), mode, (unsigned) (d[5] & 0x7F), (d[5] & 0x80) ? "on" : "off");
  return out;
}

std::string EsparCanComponent::pro_clock_text_(const uint8_t *d) {
  static const char *const DAYS[8] = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun", "?"};
  if ((d[1] & 0x02) == 0) return "Not set";
  char out[48];
  snprintf(out, sizeof(out), "Set (%s %02u:%02u when last set)", DAYS[d[0] & 0x07], (unsigned) (d[3] & 0x1F),
           (unsigned) (d[1] >> 2));
  return out;
}

void EsparCanComponent::pro_setup_() {
  pro_pref_ = global_preferences->make_preference<ProSaved>(fnv1_hash("espar_can_pro_settings"));
  ProSaved s{};
  if (!pro_pref_.load(&s)) return;
  memcpy(&pro_saved_, &s, sizeof(s));
  for (uint8_t i = 0; i < 3; i++) {
    if (!(pro_saved_.valid & (1 << i))) continue;
    if (pro_timer_sensor_[i]) pro_timer_sensor_[i]->publish_state(pro_timer_text_(pro_saved_.timer[i]));
  }
  if ((pro_saved_.valid & 0x08) && pro_clock_sensor_) pro_clock_sensor_->publish_state(pro_clock_text_(pro_saved_.clock));
  pro_publish_timer_active_();
}

void EsparCanComponent::pro_publish_timer_active_() {
  if (!pro_timer_active_sensor_) return;
  bool on = false;
  for (uint8_t i = 0; i < 3; i++)
    if ((pro_saved_.valid & (1 << i)) && (pro_saved_.timer[i][5] & 0x80)) on = true;
  pro_timer_active_sensor_->publish_state(on);
}

static void publish_temp(sensor::Sensor *s, float v) {
  if (!s) return;
  const float old = s->state;
  if (std::isnan(v) && std::isnan(old)) return;
  if (!std::isnan(v) && !std::isnan(old) && std::fabs(v - old) < 0.05f) return;
  s->publish_state(v);
}

void EsparCanComponent::pro_rx_(const twai_message_t &msg) {
  if (msg.extd || msg.rtr) return;
  const uint32_t id = msg.identifier;
  const uint8_t *d  = msg.data;
  const uint8_t n   = msg.data_length_code;

  if (id == 0x2C4 && n >= 6) {
    const uint16_t t = static_cast<uint16_t>(d[4] | (d[5] << 8));
    publish_temp(regulating_temperature_sensor_, t < 0xFE00 ? t / 10.0f - 50.0f : NAN);
    return;
  }
  if (id == 0x54 && n >= 6) {
    const uint16_t sp   = static_cast<uint16_t>(d[2] | (d[3] << 8));
    const uint16_t room = static_cast<uint16_t>(d[4] | (d[5] << 8));
    if (room < 0xFE00) {
      pro_room_ms_ = millis();
      publish_temp(pro_room_sensor_, room / 10.0f - 50.0f);
    }
    publish_temp(pro_setpoint_sensor_, (d[0] != 0x00 && d[1] == 0x05 && sp < 0xFE00) ? sp / 10.0f : NAN);
    return;
  }
  if ((id == 0x5D || id == 0x5E) && n == 8) {
    // Raw frame as text, on change: how the Pro codes a start, a stop, a duration, a countdown
    text_sensor::TextSensor *s = id == 0x5D ? pro_event_frame_sensor_ : pro_countdown_frame_sensor_;
    if (!s) return;
    char txt[24];
    snprintf(txt, sizeof(txt), "%02X %02X %02X %02X %02X %02X %02X %02X", d[0], d[1], d[2], d[3], d[4], d[5], d[6], d[7]);
    if (s->state != txt) s->publish_state(txt);
    return;
  }
  if (id >= 0x67 && id <= 0x69 && n >= 7) {
    const uint8_t i = id - 0x67;
    if ((pro_saved_.valid & (1 << i)) && memcmp(pro_saved_.timer[i], d, 7) == 0) return;
    memcpy(pro_saved_.timer[i], d, 7);
    pro_saved_.valid |= (1 << i);
    pro_pref_.save(&pro_saved_);
    const std::string txt = pro_timer_text_(d);
    ESP_LOGI(TAG, "Pro timer %u: %s", i + 1, txt.c_str());
    if (pro_timer_sensor_[i]) pro_timer_sensor_[i]->publish_state(txt);
    pro_publish_timer_active_();
    return;
  }
  if (id == 0x10A && n >= 6) {
    if ((pro_saved_.valid & 0x08) && memcmp(pro_saved_.clock, d, 6) == 0) return;
    memcpy(pro_saved_.clock, d, 6);
    pro_saved_.valid |= 0x08;
    pro_pref_.save(&pro_saved_);
    if (pro_clock_sensor_) pro_clock_sensor_->publish_state(pro_clock_text_(d));
    return;
  }
}

bool EsparCanComponent::set_pro_clock_now() {
#ifdef USE_TIME
  if (!time_) return false;
  const ESPTime now = time_->now();
  if (!now.is_valid()) {
    ESP_LOGW(TAG, "No valid time yet: the Pro's clock is not set");
    return false;
  }
  // ESPTime: day_of_week 1 = Sunday … 7 = Saturday. The Pro: 0 = Monday.
  coh_set_clock((now.day_of_week + 5) % 7, now.hour, now.minute, now.second);
  if (pro_clock_sensor_) pro_clock_sensor_->publish_state(pro_clock_text_(pro_clock_));
  return true;
#else
  return false;
#endif
}

// After a power cut the Pro restarts at Monday 00:00 with its clock "not set": set it.
void EsparCanComponent::pro_loop_(uint32_t now) {
#ifdef USE_TIME
  if (!time_ || !coh_enabled_ || (now - pro_clock_check_ms_) < PRO_CLOCK_CHECK_MS) return;
  pro_clock_check_ms_ = now;
  if (coh_pro_clock_set()) return;
  ESP_LOGI(TAG, "The Pro's clock is not set: setting it");
  set_pro_clock_now();
#endif
}

}  // namespace espar_can
}  // namespace esphome
