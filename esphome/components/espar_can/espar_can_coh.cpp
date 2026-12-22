// =============================================================================
// COHABITATION — the board is control unit 2 next to an EasyStart Pro (unit 1)
// =============================================================================
// Learnt on an Airtronic D2 24 V + EasyStart Pro on 2026-12-13, frame by frame,
// with the Pro itself playing unit 2. Details and the tests behind them:
// docs/cohabitation.md.
//
//   unit 1 (Pro)          unit 2 (this board)
//   0x60D  NM node 0D     0x613  NM node 13
//   0x54–0x57 order       0xF0–0xF3      (+0x9C)
//   0x5C–0x6D settings    0xF8–0x109     (+0x9C); 0xF9 = 0x5D = request / event
//   0x65 status           0x101
//   0x10A clock           0x10B
//
// Unit 2 never orders the heater by itself: it sends a request on 0xF9 (4 frames,
// 150 ms apart) and the Pro takes it into its own 0x54, shows it and runs it.
// Heard from the Pro as unit 2 and replayed with success:
//   fan 30 min   09 02 1E 00 00 00 FE FF      stop fan   0C 00 FF FF 00 00 FE FF
//   heat 19 °C   05 05 1E 00 00 00 BE 00      stop heat  08 00 FF FF 00 00 FE FF
// (D3–D4 minutes, D7–D8 setpoint in 0.1 °C: the Pro's own 0x5D uses the same
// layout, e.g. 09 05 1E 00 00 00 D2 00 for 21 °C; 720 min shows as 720 min;
// FF 7F = no end, the Pro's "∞": its 0x5D 05 05 FF 7F 00 00 DC 00 heard on 2026-12-22.)
// D1 = (change counter << 2) | state: counter 1→2→3→1 with every request, state
// 0 = off, 1 = on, 3 = started by a timer. Every sequence heard fits: 04, 09, 0C,
// 05, 08 from the Pro as unit 2; 08, 0F, 04, 09, 0C from the Pro as unit 1.
// A request whose counter is the one the Pro already has is IGNORED (seen: a
// second 05 with another setpoint changed nothing), so the counter goes on from
// the last one seen, and the request is sent again with the next counter when the
// Pro's 0x54 does not follow.
// Between requests, 0xF0 MUST repeat the Pro's 0x54: an Off from unit 2 while the
// Pro heats makes the heater start and stop over and over (seen, pump clicking).
// The Pro checks that unit 2 is there when it wakes or powers up (roll call): a
// silent unit 2 gives MISMATCH and, once confirmed, the board is out of its list.
// So the board answers as soon as the bus wakes, and goes quiet with it.
// =============================================================================

#include "espar_can.h"
#include "esphome/core/log.h"
#include "esphome/core/hal.h"
#include <cmath>
#include <cstring>

namespace esphome {
namespace espar_can {

static const char *const TAG = "espar_can.coh";

static constexpr uint32_t COH_NM_ID          = 0x613;
static constexpr uint32_t COH_BUS_AWAKE_MS   = 1500;   // no 0x60D for this long = the Pro was asleep
static constexpr uint32_t COH_NM_AWAKE_MS    = 300;    // NM every 100 ms: none for this long = network going to sleep
static constexpr uint32_t COH_WAKE_NM_MS     = 4000;   // NM after the Pro wakes (like the 0E answer that worked)
static constexpr uint32_t COH_ROLLCALL_NM_MS = 15000;  // NM around a roll call
static constexpr uint32_t COH_CMD_NM_MS      = 10000;  // NM around one of our requests
static constexpr uint32_t COH_REQ_WAIT_MS    = 6000;   // give up when the Pro does not show up
static constexpr uint32_t COH_F0_HOLD_MS     = 700;    // our 0xF0 shows the request until the Pro takes it
                                                       // (it took it in 0.2–0.5 s; kept short: a refused request
                                                       // must not leave two different orders on the bus)
static constexpr uint32_t COH_REQ_CHECK_MS   = 900;    // after the 1st frame: has the Pro's 0x54 followed?
static constexpr uint8_t  COH_REQ_MAX_TRIES  = 3;      // one per counter value
static constexpr uint32_t COH_REPEAT_MS      = 150;    // 4 frames 150 ms apart, as the Pro does

static void tx_wait(uint32_t id, const uint8_t *d, uint8_t len) {
  twai_message_t msg = {};
  msg.identifier       = id;
  msg.data_length_code = len;
  memcpy(msg.data, d, len);
  twai_transmit(&msg, pdMS_TO_TICKS(5));
}

void EsparCanComponent::coh_publish_status_(const char *s) {
  if (coh_status_ == s) return;
  coh_status_ = s;
  ESP_LOGI(TAG, "Cohabitation: %s", s);
  if (coh_status_sensor_) coh_status_sensor_->publish_state(coh_status_);
}

void EsparCanComponent::note_bus_rx_() {
  const uint32_t now = millis();
  bus_last_rx_ms_ = now;
  bus_window_rx_++;
}

void EsparCanComponent::update_bus_status_(uint32_t now) {
  if (bus_stats_ms_ == 0) bus_stats_ms_ = now;
  const uint32_t elapsed = now - bus_stats_ms_;
  if (elapsed >= 1000) {
    const float fps = bus_window_rx_ * 1000.0f / elapsed;
    if (bus_frames_per_second_sensor_) bus_frames_per_second_sensor_->publish_state(fps);
    bus_window_rx_ = 0;
    bus_stats_ms_ = now;
  }

  const bool active = bus_last_rx_ms_ != 0 && (now - bus_last_rx_ms_) < 2000;
  const char *state = active ? "Actif" : "Dormant";
  if (bus_status_sensor_ && bus_status_sensor_->state != state)
    bus_status_sensor_->publish_state(state);

  if (bus_idle_seconds_sensor_) {
    const float idle = bus_last_rx_ms_ == 0 ? 0.0f : (now - bus_last_rx_ms_) / 1000.0f;
    bus_idle_seconds_sensor_->publish_state(idle);
  }
}

void EsparCanComponent::coh_publish_remaining_(int32_t minutes) {
  if (minutes == coh_remaining_pub_) return;
  coh_remaining_pub_ = minutes;
  // No number for a run without end: the sensor shows "unknown"
  if (coh_remaining_sensor_)
    coh_remaining_sensor_->publish_state(minutes < 0 || minutes == COH_NO_END ? NAN : (float) minutes);
}

void EsparCanComponent::set_cohabitation(bool on) {
  if (on == coh_enabled_) return;
  coh_enabled_ = on;
  // The Pro-emulation path (unit 1) stays silent: everything is sent from here.
  set_tx_standby(true);
  if (driver_installed_) twai_clear_transmit_queue();   // may be called before setup()
  coh_nm_on_ = coh_app_on_ = false;
  coh_req_left_ = 0;
  coh_req_wait_pro_ = false;
  coh_req_check_at_ = 0;
  coh_run_ours_ = false;
  coh_fa_left_ = 0;
  coh_need_until_ = millis();
  if (!on) keep_awake_ = false;
  ESP_LOGW(TAG, "Cohabitation %s", on ? "ON — the board is control unit 2 (0x613)" : "OFF — listening only");
  coh_publish_status_(on ? "Standby" : "Off");
}

// ── RX: everything the other nodes say ────────────────────────────────────────
void EsparCanComponent::coh_rx_(const twai_message_t &msg) {
  const uint32_t now = millis();
  if (msg.extd || msg.rtr) return;
  const uint32_t id = msg.identifier;
  const uint8_t *d  = msg.data;
  const uint8_t n   = msg.data_length_code;
  if (id >= 0x600 && id <= 0x67F) coh_last_nm_ms_ = now;   // NM of the Pro, the heater...

  if (id == 0x60D && n >= 3) {
    const bool was_quiet = (now - coh_last_pro_nm_ms_) > COH_BUS_AWAKE_MS;
    coh_last_pro_nm_ms_ = now;
    const bool rollcall = (d[1] & 0x01) != 0;   // Repeat Message Request
    const bool powering = (d[2] & 0x01) == 0;   // just powered / regrouping
    if (rollcall || powering) {
      if (!coh_rollcall_seen_) {
        coh_rollcall_seen_ = true;
        coh_settings_pending_ = true;           // our settings, as at the regroup that registered us
        if (coh_enabled_) ESP_LOGI(TAG, "Pro roll call (0x60D %02X %02X) — answering as unit 2", d[1], d[2]);
      }
      coh_need_until_ = now + COH_ROLLCALL_NM_MS;
    } else {
      if (coh_rollcall_seen_) {
        coh_rollcall_seen_ = false;
        coh_settings_pending_ = true;           // again at the end of the roll call
      }
      if (was_quiet && (int32_t) (coh_need_until_ - now) < (int32_t) COH_WAKE_NM_MS)
        coh_need_until_ = now + COH_WAKE_NM_MS; // the Pro woke up: show up at once
    }
    return;
  }
  if (id == 0x54 && n >= 6) {
    memcpy(pro54_, d, 4);
    pro54_valid_ = true;
    pro54_ms_    = now;
    const uint16_t room = static_cast<uint16_t>(d[4] | (d[5] << 8));
    pro_room_word_  = room;
    pro_room_valid_ = true;
    if (coh_enabled_ && room < 0xFE00) {
      const float c = room / 10.0f - 50.0f;
      if (std::isnan(this->current_temperature) || std::fabs(this->current_temperature - c) >= 0.05f) {
        this->current_temperature = c;
        this->publish_state();
      }
    }
    // Off, and nothing of ours on its way: whatever run there was is over
    if (d[0] == 0x00 && coh_req_left_ == 0 && !coh_req_wait_pro_ && coh_req_check_at_ == 0) {
      coh_run_ours_ = false;
      coh_fa_left_  = 0;
      if (coh_enabled_) coh_publish_remaining_(0);
    }
    // The Pro took our request: back to repeating it
    if ((int32_t) (coh_f0_until_ - now) > 0 && memcmp(d, coh_f0_, 4) == 0) coh_f0_until_ = now;
    return;
  }
  if (id == 0x5D && n >= 4) {
    coh_req_ctr_ = (d[0] >> 2) & 0x03;       // the Pro's own event (start, stop, timer, regroup)
    if ((d[0] >> 2) != 0) {                  // not the power-up frame (all 00)
      coh_run_ours_ = false;                 // the Pro runs (or ended) it: its countdown counts
      coh_fa_left_  = 0;
      const uint16_t m = static_cast<uint16_t>(d[2] | (d[3] << 8));
      if (coh_enabled_) coh_publish_remaining_((d[0] & 0x03) != 0 && m != 0xFFFF ? m : 0);
    }
    return;
  }
  if (id == 0x5E && n >= 2) {                // the Pro's countdown: minutes left, every 60 s
    const uint16_t m = static_cast<uint16_t>(d[0] | (d[1] << 8));
    if (coh_enabled_ && !coh_run_ours_ && pro54_valid_ && pro54_[0] != 0x00 && m != 0xFFFF) coh_publish_remaining_(m);
    return;
  }
  if (id == 0x10A && n >= 6) {
    memcpy(pro_clock_, d, 6);
    pro_clock_seen_ = true;
    return;
  }
  if (id >= 0x67 && id <= 0x69 && n >= 7) {
    pro_timer_ctr_[id - 0x67] = d[6] & 0x03;
    return;
  }
  if (id == 0x66 && n >= 2 && d[1] == 0x10 && d[0] >= 1 && d[0] <= 3) {
    // "Device change" loop: MISMATCH waiting on the Pro's screen. Stay present so a
    // confirmed regroup keeps the board in the list.
    coh_need_until_ = now + COH_ROLLCALL_NM_MS;
    if (coh_enabled_) coh_publish_status_("Mismatch");
    return;
  }
}

// ── Our settings frames (the start-up of a Pro, on the unit-2 IDs) ────────────
// The Pro's own power-up values, as sent when the node was regrouped and obeyed (2026-12-13).
// Timers with counter 0 and the "never set" clock are ignored by the Pro (it kept its
// own after each of these bursts).
void EsparCanComponent::coh_send_settings_() {
  static const uint8_t d5C[] = {0x1E,0x00,0x1E,0x00,0x00,0x00,0x00,0x00};
  static const uint8_t d5D[] = {0x00,0x00,0x00,0x00,0x00,0x00,0xFE,0xFF};
  static const uint8_t d5E[] = {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00};
  static const uint8_t d62[] = {0x12,0x00,0x00,0x00,0x00,0x00,0x00,0xF0};
  static const uint8_t d63[] = {0x1E,0x01,0x01,0x00,0x00,0x00,0x00,0x00};
  static const uint8_t d64[] = {0x3C,0x00,0x05,0x00,0xC8,0x00,0xFF,0x03};
  static const uint8_t d66[] = {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00};
  static const uint8_t d67[] = {0xBE,0x3E,0x27,0x00,0x01,0x1E,0x00,0x00};
  static const uint8_t d6D[] = {0x12,0x00,0x00,0x00,0x00,0x00,0x00,0xF0};
  static const uint8_t d10A[]= {0x10,0x00,0x01,0x20,0x10,0x01};
  const uint32_t o = 0x9C;
  tx_wait(0x5C + o, d5C, 8);
  tx_wait(0x5F + o, d5C, 8);
  tx_wait(0x62 + o, d62, 8);
  tx_wait(0x63 + o, d63, 8);
  tx_wait(0x66 + o, d66, 8);
  tx_wait(0x6D + o, d6D, 8);
  tx_wait(0x10B,    d10A, 6);
  tx_wait(0x5D + o, d5D, 8);
  tx_wait(0x5E + o, d5E, 8);
  tx_wait(0x60 + o, d5D, 8);
  tx_wait(0x61 + o, d5E, 8);
  tx_wait(0x64 + o, d64, 8);
  for (uint32_t t = 0x67; t <= 0x6C; t++) tx_wait(t + o, d67, 8);
}

// ── HA climate → request ──────────────────────────────────────────────────────
void EsparCanComponent::coh_queue_request_(const uint8_t *req, const uint8_t *f0) {
  memcpy(coh_req_, req, 8);
  memcpy(coh_f0_, f0, 4);
  coh_req_ctr_       = (uint8_t) ((coh_req_ctr_ % 3) + 1);
  coh_req_[0]        = (uint8_t) ((coh_req_ctr_ << 2) | (req[0] & 0x03));
  coh_req_try_       = 1;
  coh_req_check_at_  = 0;
  coh_req_left_      = 4;
  coh_req_wait_pro_  = true;
  coh_req_queued_ms_ = millis();
  coh_need_until_    = coh_req_queued_ms_ + COH_CMD_NM_MS;   // wakes the bus (and the Pro)
  if (coh_status_ == "Refused") coh_publish_status_("Waking");
  ESP_LOGI(TAG, "Request queued: 0xF9 %02X %02X %02X %02X %02X %02X %02X %02X", coh_req_[0], coh_req_[1],
           coh_req_[2], coh_req_[3], coh_req_[4], coh_req_[5], coh_req_[6], coh_req_[7]);
}

void EsparCanComponent::coh_control_() {
  // Duration: the "Run time" select, in minutes (30, 60, 90 and 720 taken and shown by
  // the Pro). 0 = no end: FF 7F, as the Pro codes its own "∞".
  uint32_t minutes = max_run_time_ms_ / 60000;
  if (minutes == 0) minutes = COH_NO_END;
  if (minutes < 10) minutes = 10;
  const uint8_t dl = minutes & 0xFF, dh = (minutes >> 8) & 0xFF;
  float t = std::isnan(this->target_temperature) ? 20.0f : this->target_temperature;
  if (t < 8.0f) t = 8.0f;
  if (t > 36.0f) t = 36.0f;
  const uint16_t tw = static_cast<uint16_t>(t * 10.0f + 0.5f);
  const bool pro_heat = pro54_valid_ && pro54_[0] != 0x00 && pro54_[1] == 0x05;
  const bool pro_fan  = pro54_valid_ && pro54_[0] != 0x00 && pro54_[1] == 0x02;

  if (this->mode == climate::CLIMATE_MODE_HEAT) {
    const uint8_t req[8] = {0x05, 0x05, dl, dh, 0x00, 0x00, (uint8_t) (tw & 0xFF), (uint8_t) (tw >> 8)};
    const uint8_t f0[4]  = {0x01, 0x05, (uint8_t) (tw & 0xFF), (uint8_t) (tw >> 8)};
    coh_queue_request_(req, f0);
  } else if (this->mode == climate::CLIMATE_MODE_FAN_ONLY) {
    const uint8_t req[8] = {0x09, 0x02, dl, dh, 0x00, 0x00, 0xFE, 0xFF};
    const uint8_t f0[4]  = {0x01, 0x02, 0xFE, 0xFF};
    coh_queue_request_(req, f0);
  } else {
    static const uint8_t f0[4] = {0x00, 0x00, 0xFE, 0xFF};
    static const uint8_t stop_heat[8] = {0x08, 0x00, 0xFF, 0xFF, 0x00, 0x00, 0xFE, 0xFF};
    static const uint8_t stop_fan[8]  = {0x0C, 0x00, 0xFF, 0xFF, 0x00, 0x00, 0xFE, 0xFF};
    // Bus asleep = heater stopped: nothing to stop, do not wake anything.
    if (pro_heat) coh_queue_request_(stop_heat, f0);
    else if (pro_fan) coh_queue_request_(stop_fan, f0);
  }
}

void EsparCanComponent::coh_set_clock(uint8_t wd, uint8_t h, uint8_t mi, uint8_t se) {
  if (!coh_enabled_) return;
  const uint8_t ctr = pro_clock_seen_ ? (uint8_t) (((pro_clock_[2] >> 6) % 3) + 1) : 1;
  const uint8_t d[6] = {(uint8_t) (0x10 | (wd & 0x07)), (uint8_t) (((mi & 0x3F) << 2) | 0x03),
                        (uint8_t) ((se & 0x3F) | (ctr << 6)), (uint8_t) (0x20 | (h & 0x1F)), 0x10, 0x07};
  memcpy(coh_clock_, d, 6);
  coh_clock_left_ = 4;
  memcpy(pro_clock_, d, 6);          // the Pro does not echo it: count it as taken
  pro_clock_seen_ = true;
  coh_need_until_ = millis() + COH_CMD_NM_MS;
  ESP_LOGI(TAG, "Clock queued: 0x10B %02X %02X %02X %02X %02X %02X", d[0], d[1], d[2], d[3], d[4], d[5]);
}

void EsparCanComponent::coh_set_timer(uint8_t idx, uint8_t day_mask, uint8_t h, uint8_t mi, uint8_t mode,
                                      float setpoint_c, uint8_t minutes, bool active) {
  if (!coh_enabled_) return;
  if (idx < 1 || idx > 3 || h > 23 || mi > 59 || (mode != 1 && mode != 2) || minutes < 10 || minutes > 120 ||
      std::isnan(setpoint_c) || setpoint_c < 8.0f || setpoint_c > 25.5f) {
    ESP_LOGW(TAG, "Timer %u refused: value out of range", idx);
    return;
  }
  const uint8_t i   = idx - 1;
  const uint8_t ctr = (uint8_t) ((pro_timer_ctr_[i] % 3) + 1);
  const uint8_t d[8] = {(uint8_t) (setpoint_c * 10.0f + 0.5f), (uint8_t) (day_mask & 0xFE), (uint8_t) (0x20 | h), mi,
                        mode, (uint8_t) ((active ? 0x80 : 0x00) | minutes), ctr, 0x00};
  memcpy(coh_timer_[i], d, 8);
  coh_timer_left_[i] = 4;
  pro_timer_ctr_[i]  = ctr;
  coh_need_until_    = millis() + COH_CMD_NM_MS;
  ESP_LOGI(TAG, "Timer %u queued: 0x%03X %02X %02X %02X %02X %02X %02X %02X %02X", idx, 0x103 + i,
           d[0], d[1], d[2], d[3], d[4], d[5], d[6], d[7]);
}

// The climate entity shows what the Pro does (also when it is used by hand).
void EsparCanComponent::coh_follow_pro_() {
  if (!pro54_valid_ || coh_req_left_ != 0 || coh_req_wait_pro_ || coh_req_check_at_ != 0) return;
  const uint32_t now = millis();
  if ((int32_t) (coh_f0_until_ - now) > 0) return;
  climate::ClimateMode m = climate::CLIMATE_MODE_OFF;
  if (pro54_[0] != 0x00 && pro54_[1] == 0x05) m = climate::CLIMATE_MODE_HEAT;
  else if (pro54_[0] != 0x00 && pro54_[1] == 0x02) m = climate::CLIMATE_MODE_FAN_ONLY;
  bool changed = m != this->mode;
  this->mode = m;
  if (m == climate::CLIMATE_MODE_HEAT) {
    const uint16_t tw = static_cast<uint16_t>(pro54_[2] | (pro54_[3] << 8));
    if (tw < 0xFE00) {
      const float t = tw / 10.0f;
      if (std::isnan(this->target_temperature) || std::fabs(this->target_temperature - t) >= 0.05f) {
        this->target_temperature = t;
        changed = true;
      }
    }
  }
  if (changed) this->publish_state();
}

// ── Waking the bus on request ─────────────────────────────────────────────────
void EsparCanComponent::refresh_once() {
  if (refresh_on_) return;
  refresh_on_                = true;
  refresh_started_           = false;
  refresh_since_             = millis();
  diag_sweep_requested_      = true;   // a full sweep, the fault memory included
  diag_fault_read_requested_ = true;
  diag_hours_read_           = false;
  ESP_LOGI(TAG, "Refresh: waking the bus for one read of everything%s",
           coh_enabled_ ? "" : " (cohabitation off: read only if the bus is awake)");
}

void EsparCanComponent::refresh_end_(const char *why) {
  refresh_on_      = false;
  refresh_started_ = false;
  ESP_LOGI(TAG, "Refresh %s after %lu ms — the bus may sleep", why, (unsigned long) (millis() - refresh_since_));
}

// True while the heater is in its after-run (and still talking), and a few seconds after
// it, so the last values read are the resting ones. Never wakes a sleeping bus.
bool EsparCanComponent::after_run_hold_(uint32_t now) {
  if (after_run_last_read_ && (now - after_run_end_ms_) >= AFTER_RUN_LAST_READ_MS) after_run_last_read_ = false;
  if ((now - heater_last_seen_) >= 2000) return false;
  if (after_run_last_read_) return true;
  return cooldown_ && (now - after_run_since_) < AFTER_RUN_HOLD_MAX_MS;
}

void EsparCanComponent::set_keep_awake(bool on) {
  if (on && !coh_enabled_) {
    ESP_LOGW(TAG, "Keep awake refused: only in cohabitation (the node sends nothing otherwise)");
    on = false;
  }
  if (on) keep_awake_since_ = millis();   // also extends a running one
  if (on == keep_awake_) return;
  keep_awake_ = on;
  ESP_LOGI(TAG, "Keep the bus awake: %s", on ? "ON (2 min at most)" : "OFF");
}

// ── Loop ──────────────────────────────────────────────────────────────────────
void EsparCanComponent::coh_loop_(uint32_t now) {
  // Network awake = another node still sends NM. When they all stop (ready to sleep),
  // unit 2 goes quiet at once: its 0xF0–0xF3 sent until 1.5 s after the last frame woke
  // the Pro and the heater again, every ~6 s (2026-12-13 18:10–18:30, bus never asleep).
  const bool bus_awake = (now - coh_last_nm_ms_) < COH_NM_AWAKE_MS;
  const bool pro_awake = pro54_valid_ && (now - pro54_ms_) < 500;

  // Requests that wait for the Pro
  if (coh_req_wait_pro_ && (now - coh_req_queued_ms_) > COH_REQ_WAIT_MS) {
    coh_req_wait_pro_ = false;
    coh_req_left_ = 0;
    coh_req_check_at_ = 0;
    ESP_LOGW(TAG, "Request dropped: the Pro did not show up (unplugged?)");
    coh_publish_status_("No remote");
  }

  // set_keep_awake() and refresh_once() (HA "Actualiser") wake the bus as unit 2; the
  // after-run keeps it awake until the heater says it is at rest
  if ((keep_awake_ || refresh_on_ || after_run_hold_(now)) && (int32_t) (coh_need_until_ - now) < 2000)
    coh_need_until_ = now + 2000;
  const bool want_nm = (int32_t) (coh_need_until_ - now) > 0 || coh_req_wait_pro_ || coh_req_left_ != 0;
  coh_nm_on_ = want_nm;
  const bool app = want_nm || bus_awake;
  if (app && !coh_app_on_) {
    coh_settings_pending_ = true;            // first frames after a wake: show who we are
    coh_t_101_ = now - INTERVAL_STATUS_MS;
  }
  coh_app_on_ = app;
  if (!app) {
    coh_publish_status_("Standby");
    coh_follow_pro_();
    return;
  }

  if (coh_nm_on_ && (now - coh_t_nm_) >= INTERVAL_HEARTBEAT_MS) {
    static const uint8_t nm[8] = {0x13, 0x10, 0x45, 0x73, 0x05, 0x20, 0x70, 0x00};
    tx_wait(COH_NM_ID, nm, 8);
    coh_t_nm_ = now;
  }

  if (coh_settings_pending_ && (now - coh_t_settings_) > 500) {
    coh_settings_pending_ = false;
    coh_t_settings_ = now;
    coh_send_settings_();
  }

  // 0xF0–0xF3: the Pro's own order, or our request while the Pro takes it
  // Never an order of our own without the Pro's: until its 0x54 is heard (first 200 ms
  // after a wake or after our reboot) nothing is sent here, so a run in progress never
  // sees an "Off" from us.
  const bool f0_hold = (int32_t) (coh_f0_until_ - now) > 0;
  if ((f0_hold || pro_awake) && (now - coh_t_app_) >= INTERVAL_CMD_MS) {
    uint8_t f0[8] = {0x00, 0x00, 0xFE, 0xFF, 0xFF, 0xFF, 0x00, 0x00};
    if (f0_hold) memcpy(f0, coh_f0_, 4);
    else memcpy(f0, pro54_, 4);
    // Room temperature of unit 2 = the Pro's own (0x54 D5–D6). A heat request from
    // unit 2 makes the heater regulate on unit 2's value: with FF FF ("none") it ran
    // in "Emergency run" (seen 2026-12-13 18:3x, and on the Pro as unit 2 at 17:01).
    if (pro_room_valid_ && pro_room_word_ < 0xFE00) {
      f0[4] = (uint8_t) (pro_room_word_ & 0xFF);
      f0[5] = (uint8_t) (pro_room_word_ >> 8);
    }
    static const uint8_t f1[8] = {0x10, 0x27, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
    static const uint8_t f3[8] = {0x00, 0x00, 0xFE, 0xFF, 0xFE, 0xFF, 0x00, 0x00};
    tx_wait(0xF0, f0, 8);
    tx_wait(0xF1, f1, 8);
    tx_wait(0xF2, f1, 8);
    tx_wait(0xF3, f3, 8);
    coh_t_app_ = now;
  }

  // 0x101 (status, like the Pro's 0x65): 4 frames every 10 s with the room value
  if ((now - coh_t_101_) >= INTERVAL_STATUS_MS) {
    const uint16_t room = pro_room_valid_ ? pro_room_word_ : 0x02BC;
    const uint8_t d[8] = {(uint8_t) (room & 0xFF), (uint8_t) (room >> 8), (uint8_t) (coh_101_seq_ + 1), 0, 0, 0, 0, 0};
    for (int i = 0; i < 4; i++) tx_wait(0x101, d, 8);
    coh_101_seq_ = (coh_101_seq_ + 1) % 3;
    coh_t_101_ = now;
  }

  // Request, clock, timers: only with the Pro awake, 4 frames 150 ms apart
  if (pro_awake && (now - coh_req_t_) >= COH_REPEAT_MS) {
    coh_req_wait_pro_ = false;              // the Pro is awake: first frame now
    if (coh_req_left_ > 0) {
      tx_wait(0xF9, coh_req_, 8);
      if (coh_req_left_ == 4) {
        coh_f0_until_ = now + COH_F0_HOLD_MS;
        coh_need_until_ = now + COH_CMD_NM_MS;
        coh_req_check_at_ = (now + COH_REQ_CHECK_MS) | 1;   // never 0 (0 = nothing pending)
        coh_publish_status_("Request sent");
      }
      coh_req_left_--;
      coh_req_t_ = now;
    } else if (coh_fa_left_ > 0) {
      tx_wait(0xFA, coh_fa_, 8);
      coh_fa_left_--;
      coh_req_t_ = now;
    } else if (coh_clock_left_ > 0) {
      tx_wait(0x10B, coh_clock_, 6);
      coh_clock_left_--;
      coh_req_t_ = now;
    } else {
      for (int i = 0; i < 3; i++) {
        if (coh_timer_left_[i] == 0) continue;
        tx_wait(0x103 + i, coh_timer_[i], 8);
        coh_timer_left_[i]--;
        coh_req_t_ = now;
        break;
      }
    }
  }

  // Our run: countdown every minute (0xFA x4, as the Pro does as unit 2), stop at the end
  // (a run without end has no countdown: the Pro sends none either)
  if (coh_run_ours_ && coh_run_minutes_ != COH_NO_END && coh_req_left_ == 0 && !coh_req_wait_pro_ &&
      coh_req_check_at_ == 0) {
    const uint32_t gone = (now - coh_run_start_ms_) / 60000;
    const uint16_t left = gone >= coh_run_minutes_ ? 0 : static_cast<uint16_t>(coh_run_minutes_ - gone);
    if (left != coh_run_left_) {
      coh_run_left_ = left;
      coh_publish_remaining_(left);
      if (left == 0) {
        ESP_LOGI(TAG, "Our run is over (%u min) — asking the Pro to stop", coh_run_minutes_);
        coh_run_ours_ = false;
        this->mode = climate::CLIMATE_MODE_OFF;
        coh_control_();
        this->publish_state();
      } else {
        coh_fa_ctr_ = (uint8_t) ((coh_fa_ctr_ % 3) + 1);
        const uint8_t fa[8] = {(uint8_t) (left & 0xFF), (uint8_t) (left >> 8), coh_fa_ctr_, 0, 0, 0, 0, 0};
        memcpy(coh_fa_, fa, 8);
        coh_fa_left_ = 4;
      }
    }
  }

  // Did the Pro take the request? Its 0x54 must now say what we asked for.
  if (coh_req_check_at_ != 0 && coh_req_left_ == 0 && (int32_t) (now - coh_req_check_at_) >= 0) {
    coh_req_check_at_ = 0;
    if (pro_awake && memcmp(pro54_, coh_f0_, 4) == 0) {
      ESP_LOGI(TAG, "Request taken by the Pro (attempt %u)", coh_req_try_);
      if ((coh_req_[0] & 0x03) != 0) {       // a run of ours starts (or starts again) now
        coh_run_ours_     = true;
        coh_run_start_ms_ = now;
        coh_run_minutes_  = static_cast<uint16_t>(coh_req_[2] | (coh_req_[3] << 8));
        coh_run_left_     = coh_run_minutes_;
        coh_fa_left_      = 0;
        coh_publish_remaining_(coh_run_minutes_);
      } else {
        coh_run_ours_ = false;
        coh_publish_remaining_(0);
      }
    } else if (coh_req_try_ < COH_REQ_MAX_TRIES) {
      coh_req_try_++;
      coh_req_ctr_ = (uint8_t) ((coh_req_ctr_ % 3) + 1);
      coh_req_[0]  = (uint8_t) ((coh_req_ctr_ << 2) | (coh_req_[0] & 0x03));
      coh_req_left_ = 4;
      ESP_LOGW(TAG, "Request not taken — again with counter %u (0xF9 D1 = %02X)", coh_req_ctr_, coh_req_[0]);
    } else {
      ESP_LOGW(TAG, "Request NOT taken by the Pro after %u attempts", coh_req_try_);
      coh_publish_status_("Refused");
    }
  }

  if (coh_status_ != "Mismatch" || (int32_t) (coh_need_until_ - now) <= 0)
    if (coh_req_left_ == 0 && !coh_req_wait_pro_ && coh_req_check_at_ == 0 && coh_status_ != "Refused")
      coh_publish_status_(pro_awake ? "Present" : "Waking");
  coh_follow_pro_();
}

}  // namespace espar_can
}  // namespace esphome
