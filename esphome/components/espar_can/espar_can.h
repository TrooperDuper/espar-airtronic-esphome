#pragma once
// =============================================================================
//  Espar Airtronic CAN Controller — ESPHome External Component
//  Trooper camper project.  WeAct CAN485 V1.0 / Waveshare ESP32-S3-RS485-CAN (ESP32 TWAI)
//
//  CAN pins: TX=GPIO27  RX=GPIO26 by default (can_tx_pin / can_rx_pin), 500 kbps,
//  standard 11-bit frames
//
//  Protocol summary (from RE captures):
//    HEATER → CONTROLLER
//      0x625  ~100ms   Heater heartbeat
//      0x2C4  ~220ms   Primary status:  D1=state (0x09=heating/burning),
//                      D2b5=flag 0x20 (meaning unconfirmed), D5/D6=temperature echo LE
//      0x2C5  ~220ms   Secondary status (all-zero observed)
//      0x2C6  ~220ms   Data  (32 00 7C 01 ... static observed)
//
//    CONTROLLER → HEATER  (we transmit)
//      0x54   200ms   Command  IDLE:    [00][00][FE][FF][ctr_lo][ctr_hi][00][00]
//                              FAN:     [01][02][FE][FF][ctr_lo][ctr_hi][00][00]
//                              HEAT:    [01][05][tmp_lo][tmp_hi][ctr_lo][ctr_hi][00][00]
//                     temp = round((°F-32)*50/9) as uint16 LE
//      0x55   200ms   Config A  10 27 00 00 00 00 00 00
//      0x56   200ms   Config B  10 27 00 00 00 00 00 00
//      0x57   200ms   Config C  00 00 FE FF FE FF 00 00
//      0x60D  100ms   Heartbeat 0D 10 82 B6 09 20 70 00
//      0x65   ~10s    Status burst — 4 frames, D3 cycles 01→02→03
//      0x5C–0x10A     Init burst (sent at startup until 0x625 received)
//
//    DIAGNOSTICS  (optional `diagnostics:` block; read-only, off by default)
//      0x7A0 → 0x73C  UDS ReadDataByIdentifier (0x22) and ReadDTCInformation
//                     (0x19 02 08) over ISO-TP, padding AA. Nothing is written,
//                     reset or cleared. See docs/uds-diagnostics.md.
//
//  Climate entity:
//    Mode HEAT     → send HEAT continuously with the climate target as setpoint
//                    and a room temperature in 0x54 D5/D6; the heater starts,
//                    modulates, pauses and restarts by itself (like the OEM
//                    EasyStart Pro). The component makes no on/off decisions.
//    Mode FAN_ONLY → always send FAN command
//    Mode OFF      → always send IDLE command
//    HEAT and FAN_ONLY end after max_run_time (default 120 min, 0 = no limit)
//
//  Cohabitation (cohabitation: block): the node is control unit 2 next to an
//  EasyStart Pro and commands the heater through it. See espar_can_coh.cpp and
//  docs/cohabitation.md.
//
//  Fault detection (0x2C4 D1=0x0B + D3 fault code — confirmed via RE captures):
//    - D1=0x0B = FAULT state; D3 holds fault code bits
//    - D3=0x20 (bit5) = flame loss / fuel starvation
//    - D3=0x40 (bit6) = overtemperature / exhaust blocked
//    - D3 persists non-zero in IDLE for ~26 s after fault clears
//    - Behavioral: heartbeat loss, startup timeout, failed start counter/lockout
// =============================================================================

#include "esphome/core/component.h"
#include "esphome/components/climate/climate.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/binary_sensor/binary_sensor.h"
#include "esphome/components/text_sensor/text_sensor.h"
#include "driver/twai.h"
#include "esphome/core/preferences.h"
#ifdef USE_TIME
#include "esphome/components/time/real_time_clock.h"
#endif
#include <string>
#ifdef USE_OTA_STATE_LISTENER
#include "esphome/components/ota/ota_backend.h"
#endif
#include <atomic>

namespace esphome {
namespace espar_can {

// ── Heater 0x2C4 D1 state bytes ─────────────────────────────────────────
static constexpr uint8_t HEATER_STATE_WAKING  = 0x00;   // first frame after a wake-up
static constexpr uint8_t HEATER_STATE_STARTUP = 0x02;
static constexpr uint8_t HEATER_STATE_IDLE    = 0x03;
static constexpr uint8_t HEATER_STATE_INIT    = 0x08;   // brief transition (1-2 frames)
static constexpr uint8_t HEATER_STATE_HEATING = 0x09;
static constexpr uint8_t HEATER_STATE_FAULT   = 0x0B;   // confirmed via RE captures
static constexpr uint8_t HEATER_STATE_FAN     = 0x21;
// Single-frame transition around the after-run: seen right after IDLE is commanded
// (D1-D4 01 20 00 00, then COOLDOWN 0.2 s later) and at the end of cooldown.
// Reported as COOLDOWN so Heater State doesn't blink UNKNOWN.
static constexpr uint8_t HEATER_STATE_STOPPING = 0x01;

// ── D3 fault code bits (0x2C4 byte index 2) ─────────────────────────────
static constexpr uint8_t HEATER_FAULT_NONE     = 0x00;
static constexpr uint8_t HEATER_FAULT_FLAME    = 0x20;  // flame loss / fuel starvation
static constexpr uint8_t HEATER_FAULT_OVERTEMP = 0x40;  // overtemperature / exhaust blocked

// ── Timing (ms) ──────────────────────────────────────────────────────────
static constexpr uint32_t INTERVAL_HEARTBEAT_MS  =   100;
static constexpr uint32_t INTERVAL_CMD_MS        =   200;
static constexpr uint32_t INTERVAL_STATUS_MS     = 10000;
static constexpr uint32_t INIT_RESEND_MS         =   150;
static constexpr uint32_t STATUS_BURST_INTV_MS   =   150;
static constexpr uint8_t  STATUS_BURST_COUNT      =     4;

// ── Safety thresholds ────────────────────────────────────────────────────
static constexpr uint32_t HEARTBEAT_TIMEOUT_MS  = 10000;  // loss of 0x625 (heater occasionally gaps >5s)
static constexpr uint32_t STARTUP_TIMEOUT_MS    = 90000;  // stuck in STARTUP state
static constexpr uint8_t  MAX_FAILED_STARTS     =    10;  // → lockout
static constexpr uint32_t FOREIGN_CTRL_TIMEOUT_MS = 5000; // other controller considered gone after this

// Keep the bus awake (set_keep_awake, cohabitation only): switches itself off after this.
static constexpr uint32_t KEEP_AWAKE_MAX_MS     = 120000;
// Timings mimic the manual sequence that released the lock every time:
// FAN held ≥5 s, then IDLE. Short early pulses (600 ms, ~2 s after power-up)
// failed and left the lock harder to clear, so wait for the heater to settle.
static constexpr uint32_t IDLE_LOCK_FIRST_DELAY_MS = 45000;  // after lock detected (lets HA reconnect first)
static constexpr uint32_t IDLE_LOCK_PULSE_MS    =  6000;  // FAN held
static constexpr uint32_t IDLE_LOCK_SETTLE_MS   =  5000;  // forced IDLE after the pulse
static constexpr uint32_t IDLE_LOCK_RETRY_MS    = 20000;  // gap between attempts
static constexpr uint8_t  IDLE_LOCK_MAX_TRIES   =     3;

// ── UDS diagnostics (ISO 14229 over ISO-TP), read-only ───────────────────
static constexpr uint32_t DIAG_REQUEST_ID        = 0x7A0;  // tester → heater
static constexpr uint32_t DIAG_RESPONSE_ID       = 0x73C;  // heater → tester
static constexpr uint32_t DIAG_TIMEOUT_MS        =   500;  // per request
static constexpr uint32_t DIAG_GAP_MS            =    50;  // pause between requests
static constexpr uint32_t DIAG_IDLE_INTERVAL_MS  = 60000;  // sweep period while the heater idles
static constexpr uint32_t DIAG_HOURS_INTERVAL_MS = 60000;  // FD17 counters move once a minute
static constexpr uint8_t  DIAG_MAX_TIMEOUTS      =    10;  // consecutive → fall back to the idle period
static constexpr uint32_t DIAG_WAKE_SETTLE_MS    =  5000;  // in standby: stay quiet this long after the bus woke up (a Pro asks right after waking it)
static constexpr uint32_t AFTER_RUN_HOLD_MAX_MS  = 600000; // bus kept awake during the after-run, at most
static constexpr uint32_t AFTER_RUN_LAST_READ_MS =   5000; // and this long after it, for the resting values
static constexpr uint32_t REFRESH_MAX_MS         =  8000;  // refresh_once() gives up after this long
static constexpr uint32_t DIAG_BUS_AWAKE_MS      =  1000;  // in standby: ask only while heater frames keep coming
static constexpr uint32_t DIAG_OTHER_TESTER_MS   = 300000; // stay quiet this long after another tester (e.g. the Pro error menu) used 0x7A0
static constexpr uint8_t  DIAG_PAD               =  0xAA;
static constexpr size_t   DIAG_BUF_SIZE          =    64;  // longest polled answer is 31 bytes
static constexpr uint8_t  UDS_READ_DATA          =  0x22;  // ReadDataByIdentifier
static constexpr uint8_t  UDS_READ_DTC           =  0x19;  // ReadDTCInformation
static constexpr uint16_t BLOWER_LEVEL_OFFSET    = 20000;  // FD08 reads 20000 with the blower stopped

// ── Regulation (the heater regulates) ────────────────────────────────────
// The heater's own room temperature (0x2C4 D5/D6 while idle) is its intake air
// sensor (FD01 word 2) minus 3.0 K: 20.5 → 17.5, 15.6 → 12.6, 14.1 → 11.2 °C.
static constexpr float    INTAKE_TO_ROOM_OFFSET_K = 3.0f;
static constexpr uint32_t INTAKE_MAX_AGE_MS       = 120000;  // older readings are not used
// current_temperature_sensor without an update and without a live HA connection for
// this long → the heater's own sensor is used (an HA sensor only sends changes)
static constexpr uint32_t CABIN_TEMP_MAX_AGE_MS   = 300000;
static constexpr uint8_t  PHASE_CONTROL_PAUSE     = 0x28;    // FD10 byte 1

// Requests of one sweep, in order (flame first — it is the time-critical one)
enum DiagItem : uint8_t {
  DIAG_FLAME = 0,      // FD0F
  DIAG_TEMPERATURES,   // FD01
  DIAG_VOLTAGE,        // FD04
  DIAG_FUEL_PUMP,      // FD0D
  DIAG_GLOW_PLUG,      // FD0A
  DIAG_PHASE,          // FD10
  DIAG_BLOWER,         // FD08
  DIAG_FUEL,           // FD11
  DIAG_POWER_DEMAND,   // FD0E
  DIAG_BURN_TIME,      // FD2A
  DIAG_REGULATION,     // FD45
  DIAG_ECU_TEMP,       // FD35
  DIAG_PRESSURE,       // FD36
  DIAG_COUNTERS,       // FD17
  DIAG_STARTS,         // FD06
  DIAG_PUMP_STROKES,   // FD6A
  DIAG_SW_VERSION,     // F195
  DIAG_HW_VERSION,     // F193
  DIAG_PART_NUMBER,    // F1F0
  DIAG_FAULT_MEMORY,   // not a data identifier: ReadDTCInformation 19 02 08
  DIAG_ITEM_COUNT,
};
static constexpr uint16_t DIAG_DIDS[DIAG_ITEM_COUNT] = {
  0xFD0F, 0xFD01, 0xFD04, 0xFD0D, 0xFD0A, 0xFD10, 0xFD08, 0xFD11, 0xFD0E, 0xFD2A,
  0xFD45, 0xFD35, 0xFD36, 0xFD17, 0xFD06, 0xFD6A, 0xF195, 0xF193, 0xF1F0,
  0x0208,  // sub-function 02 (by status mask), mask 08 (confirmed) — sent with service 19
};

// ── GPIO ─────────────────────────────────────────────────────────────────
// Defaults: WeAct CAN485 V1.0. Override with can_tx_pin / can_rx_pin.
static constexpr gpio_num_t CAN_TX_PIN_DEFAULT = GPIO_NUM_27;
static constexpr gpio_num_t CAN_RX_PIN_DEFAULT = GPIO_NUM_26;


class EsparCanComponent : public climate::Climate,
#ifdef USE_OTA_STATE_LISTENER
                          public ota::OTAGlobalStateListener,
#endif
                          public Component {
 public:
  // ── ESPHome lifecycle ─────────────────────────────────────────────────
  void setup() override;
  void loop() override;
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::DATA; }

  // ── Climate interface ─────────────────────────────────────────────────
  climate::ClimateTraits traits() override;
  void control(const climate::ClimateCall &call) override;

  // ── Setters called from generated __init__.py code ────────────────────
  void set_cabin_temp_fahrenheit(bool f)                    { cabin_temp_fahrenheit_ = f; }
  void set_auto_clear_idle_lock(bool b)                     { auto_clear_idle_lock_ = b; }
  void set_ota_safe_stop(bool b)                            { ota_safe_stop_ = b; }
#ifdef USE_OTA_STATE_LISTENER
  // OTA update starting: stop the heater cleanly and keep the bus alive
  // until the reboot (the upload blocks the main loop). Issue #27.
  void on_ota_global_state(ota::OTAState state, float progress, uint8_t error,
                           ota::OTAComponent *comp) override;
#endif
  void set_tx_standby(bool s);
  bool get_tx_standby() const { return tx_standby_; }
  // start_in_standby: true — boot in CAN standby (nothing is sent until set_tx_standby(false)
  // or cohabitation). Set before setup(), so not a single frame goes out at boot.
  void set_start_in_standby(bool b) { if (b) tx_standby_ = true; }

  // ── Cohabitation: the node is control unit 2 next to the EasyStart Pro ─────────
  // Learnt on an Airtronic D2 24 V on 2026-12-13 (docs/cohabitation.md): unit 2 = NM
  // 0x613, frames 0x54–0x6D + 0x9C, clock 0x10B. It commands through the Pro: a
  // request on 0xF9 (x4), the Pro takes it into its own 0x54. When it does not
  // command, its 0xF0 always repeats the Pro's 0x54 (a different order makes the
  // heater toggle). The Pro must have been regrouped once with the node present
  // (MISMATCH → OK). Off: the node only listens (and reads diagnostics if allowed).
  // Safe to call before setup() (e.g. from a restoring template switch).
  void set_cohabitation(bool on);
  bool get_cohabitation() const { return coh_enabled_; }
  void set_coh_status_sensor(text_sensor::TextSensor *s) { coh_status_sensor_ = s; }
  // Minutes left of the current run (0 = stopped): from the Pro's countdown (0x5E) when
  // it started the run, counted here when the run was asked by this node.
  void set_coh_remaining_sensor(sensor::Sensor *s) { coh_remaining_sensor_ = s; }
  // Real time for the Pro's clock (0x10B), weekday 0 = Monday.
  void coh_set_clock(uint8_t wd, uint8_t h, uint8_t mi, uint8_t se);
  // The Pro's clock was set (by hand or by coh_set_clock) since its last power-up.
  bool coh_pro_clock_set() const { return pro_clock_seen_ && (pro_clock_[1] & 0x03) == 0x03; }
  // Timer 1..3 of the Pro (0x103–0x105). mode 1 heat, 2 fan; setpoint 8–25.5 °C; 10–120 min.
  void coh_set_timer(uint8_t idx, uint8_t day_mask, uint8_t h, uint8_t mi, uint8_t mode, float setpoint_c,
                     uint8_t minutes, bool active);
  // One read of everything (HA "Actualiser"): wake the bus as unit 2, read every
  // diagnostic value once, then let the bus sleep (ends by itself after REFRESH_MAX_MS).
  void refresh_once();
  // Keep the bus awake as unit 2 (e.g. while the Pro's workshop menu reads the fault
  // memory). Switches itself off after KEEP_AWAKE_MAX_MS. Cohabitation only.
  void set_keep_awake(bool on);
  bool get_keep_awake() const { return keep_awake_; }

  // ── EasyStart Pro: its frames decoded (listen only, see espar_can_pro.cpp) ──────
  void set_pro_room_sensor(sensor::Sensor *s) { pro_room_sensor_ = s; }
  void set_pro_setpoint_sensor(sensor::Sensor *s) { pro_setpoint_sensor_ = s; }
  void set_pro_timer_sensor(uint8_t i, text_sensor::TextSensor *s) { if (i < 3) pro_timer_sensor_[i] = s; }
  void set_pro_timer_active_sensor(binary_sensor::BinarySensor *s) { pro_timer_active_sensor_ = s; }
  void set_pro_clock_sensor(text_sensor::TextSensor *s) { pro_clock_sensor_ = s; }
  // The Pro's last event (0x5D) and countdown (0x5E) frames as hex text, for reverse engineering.
  void set_pro_event_frame_sensor(text_sensor::TextSensor *s) { pro_event_frame_sensor_ = s; }
  void set_pro_countdown_frame_sensor(text_sensor::TextSensor *s) { pro_countdown_frame_sensor_ = s; }
  void set_regulating_temperature_sensor(sensor::Sensor *s) { regulating_temperature_sensor_ = s; }
  // The Pro's room temperature was received less than max_age_ms ago (it is only on an awake bus).
  bool pro_room_fresh(uint32_t max_age_ms) const { return pro_room_ms_ != 0 && (millis() - pro_room_ms_) < max_age_ms; }
  float get_pro_room_temperature() const { return pro_room_sensor_ ? pro_room_sensor_->state : NAN; }
#ifdef USE_TIME
  // With a time source, the Pro's clock is set by itself after a power cut (cohabitation only).
  void set_time(time::RealTimeClock *t) { time_ = t; }
#endif
  // Set the Pro's clock to the time source's time now. False without a valid time.
  bool set_pro_clock_now();

  // ── CAN bus activity: received frames per second and seconds without a frame ──
  void set_bus_status_sensor(text_sensor::TextSensor *s) { bus_status_sensor_ = s; }
  void set_bus_frames_per_second_sensor(sensor::Sensor *s) { bus_frames_per_second_sensor_ = s; }
  void set_bus_idle_seconds_sensor(sensor::Sensor *s) { bus_idle_seconds_sensor_ = s; }

  // Every received frame, e.g. to log or decode the Pro's frames in YAML:
  //   id(espar).add_on_frame_callback([](uint32_t can_id, bool ext, const uint8_t *d, uint8_t len) { ... });
  void add_on_frame_callback(std::function<void(uint32_t, bool, const uint8_t *, uint8_t)> &&cb) {
    frame_callback_.add(std::move(cb));
  }
  // Which room temperature the heater regulates on. Can be changed at run time,
  // e.g. from a template select:  - lambda: id(espar).set_room_sensor_controller(x == "External");
  //   false — its own sensor (intake air read over UDS, minus the heater's 3 K)
  //   true  — current_temperature_sensor, sent as the control unit's sensor; while it
  //           has no value or is stale, the heater's own sensor is used instead
  void set_room_sensor_controller(bool f);
  // HEAT or FAN ONLY is switched off after this many minutes, however it was started
  // (the heater has no limit of its own). 0 = no limit. Can be changed at run time,
  // e.g. from a template number:  - lambda: id(espar).set_max_run_time_minutes(x);
  void set_max_run_time_minutes(float minutes);
  // Controller identity: 24-bit ID sent in 0x60D D3–D5, and the
  // last byte of init frame 0x62. Changing either at runtime re-runs the init
  // handshake (same path as leaving CAN standby).
  void set_can_pins(uint8_t tx, uint8_t rx) { can_tx_pin_ = (gpio_num_t) tx; can_rx_pin_ = (gpio_num_t) rx; }
  void set_controller_id(uint32_t id24);
  void set_init_0x62_byte(uint8_t b);
  uint8_t  get_init_0x62_byte() const { return init_62_last_; }
  uint32_t get_controller_id() const {
    return (uint32_t(ctrl_id_[0]) << 16) | (uint32_t(ctrl_id_[1]) << 8) | ctrl_id_[2];
  }
  void set_current_temperature_sensor(sensor::Sensor *s);
  void set_heater_state_sensor(text_sensor::TextSensor *s)  { heater_state_sensor_ = s; }
  void set_flame_sensor(binary_sensor::BinarySensor *s)     { flame_sensor_ = s; }
  void set_flag_0x20_sensor(binary_sensor::BinarySensor *s) { flag_0x20_sensor_ = s; }
  void set_connected_sensor(binary_sensor::BinarySensor *s) { connected_sensor_ = s; }
  void set_fault_sensor(text_sensor::TextSensor *s)         { fault_sensor_ = s; }

  // ── Diagnostics (UDS, read-only) — only active with a `diagnostics:` block ──
  void set_diagnostics_enabled(bool e)                             { diag_enabled_ = e; }
  void set_diagnostics_interval(uint32_t ms)                       { diag_interval_ms_ = ms; }
  // Also read in CAN standby (another controller in charge), only while the bus is awake
  void set_diagnostics_in_standby(bool b)                          { diag_in_standby_ = b; }
  bool get_diagnostics_in_standby() const                          { return diag_in_standby_; }
  void set_flame_detected_sensor(binary_sensor::BinarySensor *s)   { flame_detected_sensor_ = s; }
  void set_combustion_state_sensor(text_sensor::TextSensor *s)     { combustion_state_sensor_ = s; }
  void set_flame_temperature_sensor(sensor::Sensor *s)             { flame_temperature_sensor_ = s; }
  void set_intake_temperature_sensor(sensor::Sensor *s)            { intake_temperature_sensor_ = s; }
  void set_supply_voltage_sensor(sensor::Sensor *s)                { supply_voltage_sensor_ = s; }
  void set_fuel_pump_frequency_sensor(sensor::Sensor *s)           { fuel_pump_frequency_sensor_ = s; }
  void set_glow_plug_sensor(binary_sensor::BinarySensor *s)        { glow_plug_sensor_ = s; }
  void set_glow_plug_power_sensor(sensor::Sensor *s)               { glow_plug_power_sensor_ = s; }
  void set_combustion_phase_sensor(text_sensor::TextSensor *s)     { combustion_phase_sensor_ = s; }
  void set_phase_step_sensor(sensor::Sensor *s)                    { phase_step_sensor_ = s; }
  void set_phase_time_sensor(sensor::Sensor *s)                    { phase_time_sensor_ = s; }
  void set_blower_level_sensor(sensor::Sensor *s)                  { blower_level_sensor_ = s; }
  void set_fuel_rate_sensor(sensor::Sensor *s)                     { fuel_rate_sensor_ = s; }
  void set_fuel_total_sensor(sensor::Sensor *s)                    { fuel_total_sensor_ = s; }
  void set_power_demand_sensor(sensor::Sensor *s)                  { power_demand_sensor_ = s; }
  void set_burn_time_sensor(sensor::Sensor *s)                     { burn_time_sensor_ = s; }
  void set_heater_setpoint_sensor(sensor::Sensor *s)               { heater_setpoint_sensor_ = s; }
  void set_heater_temperature_sensor(sensor::Sensor *s)            { heater_temperature_sensor_ = s; }
  void set_control_unit_temperature_sensor(sensor::Sensor *s)      { control_unit_temperature_sensor_ = s; }
  void set_air_pressure_sensor(sensor::Sensor *s)                  { air_pressure_sensor_ = s; }
  void set_operating_hours_sensor(sensor::Sensor *s)               { operating_hours_sensor_ = s; }
  void set_band_hours_sensor(uint8_t band, sensor::Sensor *s)      { if (band < 6) band_hours_sensor_[band] = s; }
  void set_start_stop_count_sensor(sensor::Sensor *s)              { start_stop_count_sensor_ = s; }
  void set_fuel_pump_strokes_sensor(sensor::Sensor *s)             { fuel_pump_strokes_sensor_ = s; }
  void set_software_version_sensor(text_sensor::TextSensor *s)     { software_version_sensor_ = s; }
  void set_hardware_version_sensor(text_sensor::TextSensor *s)     { hardware_version_sensor_ = s; }
  void set_part_number_sensor(text_sensor::TextSensor *s)          { part_number_sensor_ = s; }
  void set_fault_memory_sensor(text_sensor::TextSensor *s)         { fault_memory_sensor_ = s; }

  // Read the heater's fault memory now (also done on connect, on a fault and after
  // each run). Callable from YAML:  - lambda: id(espar).read_fault_memory();
  void read_fault_memory() { diag_fault_read_requested_ = true; diag_sweep_requested_ = true; }

 protected:
  // ── TX helpers ────────────────────────────────────────────────────────
  void send_frame_(uint32_t id, const uint8_t *data, uint8_t len, bool ext = false);
  void send_init_burst_();
  void send_heartbeat_();
  void send_command_group_();
  void handle_status_burst_(uint32_t now);
  void handle_idle_lock_(uint32_t now);

  // ── RX helpers ────────────────────────────────────────────────────────
  void handle_rx_();
  void parse_0x2C4_(const twai_message_t &msg);
  void on_unexpected_id_(const twai_message_t &msg);
  // Marks the heater alive (latches connection + refreshes liveness timestamp).
  // Called for both the 0x625 heartbeat and 0x2C4 status frames.
  void note_heater_alive_();

  // ── UDS diagnostics ───────────────────────────────────────────────────
  void handle_diagnostics_(uint32_t now);
  bool diag_wanted_(uint8_t item, uint32_t now) const;
  void diag_send_request_(uint8_t item);
  void send_diag_frame_(const uint8_t *d);
  bool diag_may_send_(uint32_t now) const;
  void handle_diag_frame_(const twai_message_t &msg);
  void diag_process_response_(const uint8_t *data, uint16_t len);
  // Starting, heating, fan or cooldown — anything but plain IDLE
  bool heater_active_() const { return heater_d1_state_ != HEATER_STATE_IDLE || cooldown_; }
  // Diagnostics block configured, or the heater's own sensor is needed for regulation
  bool diag_active_() const { return diag_enabled_ || needs_intake_(); }
  bool needs_intake_() const { return !room_from_controller_(); }

  // ── Climate mode → command ───────────────────────────────────────────
  void apply_climate_mode_();
  void apply_mode_(bool heat, bool fan);
  void update_climate_action_();

  // ── Error helpers ─────────────────────────────────────────────────────
  void publish_fault_(const std::string &msg);

  // ── Temp conversion ───────────────────────────────────────────────────
  // Setpoint word for 0x54 D3/D4: °C × 10
  uint16_t setpoint_word_() const;
  // Room temperature word for 0x54 D5/D6 and 0x65 D1/D2: (°C + 50) × 10
  uint16_t room_word_() const;
  // The heater's own room temperature, °C; NAN without a usable reading
  float own_room_temperature_() const;
  void publish_room_temperature_();
  // current_temperature_sensor still usable? Falls back to the heater's sensor if not.
  void check_cabin_temperature_(uint32_t now);
  void check_max_run_time_(uint32_t now);

  // ── Sensors ───────────────────────────────────────────────────────────
  text_sensor::TextSensor    *heater_state_sensor_{nullptr};
  binary_sensor::BinarySensor *flame_sensor_{nullptr};
  binary_sensor::BinarySensor *flag_0x20_sensor_{nullptr};  // raw 0x2C4 D2 bit5, meaning unconfirmed
  binary_sensor::BinarySensor *connected_sensor_{nullptr};
  text_sensor::TextSensor    *fault_sensor_{nullptr};
  sensor::Sensor             *current_temp_sensor_{nullptr};
  // Diagnostic (UDS) entities
  binary_sensor::BinarySensor *flame_detected_sensor_{nullptr};
  text_sensor::TextSensor     *combustion_state_sensor_{nullptr};
  sensor::Sensor              *flame_temperature_sensor_{nullptr};
  sensor::Sensor              *intake_temperature_sensor_{nullptr};
  sensor::Sensor              *supply_voltage_sensor_{nullptr};
  sensor::Sensor              *fuel_pump_frequency_sensor_{nullptr};
  binary_sensor::BinarySensor *glow_plug_sensor_{nullptr};
  sensor::Sensor              *glow_plug_power_sensor_{nullptr};
  text_sensor::TextSensor     *combustion_phase_sensor_{nullptr};
  sensor::Sensor              *phase_step_sensor_{nullptr};
  sensor::Sensor              *phase_time_sensor_{nullptr};
  sensor::Sensor              *blower_level_sensor_{nullptr};
  sensor::Sensor              *fuel_rate_sensor_{nullptr};
  sensor::Sensor              *fuel_total_sensor_{nullptr};
  sensor::Sensor              *power_demand_sensor_{nullptr};
  sensor::Sensor              *burn_time_sensor_{nullptr};
  sensor::Sensor              *heater_setpoint_sensor_{nullptr};
  sensor::Sensor              *heater_temperature_sensor_{nullptr};
  sensor::Sensor              *control_unit_temperature_sensor_{nullptr};
  sensor::Sensor              *air_pressure_sensor_{nullptr};
  sensor::Sensor              *operating_hours_sensor_{nullptr};
  // FD17 words 2–7: 0–25 %, 25–50 %, 50–75 %, 75–100 % power, control pause, altitude mode
  sensor::Sensor              *band_hours_sensor_[6]{};
  sensor::Sensor              *start_stop_count_sensor_{nullptr};
  sensor::Sensor              *fuel_pump_strokes_sensor_{nullptr};
  text_sensor::TextSensor     *software_version_sensor_{nullptr};
  text_sensor::TextSensor     *hardware_version_sensor_{nullptr};
  text_sensor::TextSensor     *part_number_sensor_{nullptr};
  text_sensor::TextSensor     *fault_memory_sensor_{nullptr};
  text_sensor::TextSensor     *bus_status_sensor_{nullptr};
  sensor::Sensor              *bus_frames_per_second_sensor_{nullptr};
  sensor::Sensor              *bus_idle_seconds_sensor_{nullptr};
  uint32_t bus_last_rx_ms_{0};
  uint32_t bus_window_rx_{0};
  uint32_t bus_stats_ms_{0};

  // ── Config ────────────────────────────────────────────────────────────
  // When true, the cabin temperature sensor value is in °F and will be
  // converted to °C internally.
  bool  cabin_temp_fahrenheit_{false};
  // When true, all outbound CAN frames are suppressed (TX standby).
  // Use when a real EasyStart Pro is on the bus: the WeAct emulates the Pro's
  // CAN IDs; both transmitting has been seen to trigger P000342.
  bool  tx_standby_{false};
  // OTA safe stop (#27): a FreeRTOS task sends heartbeat + IDLE while the
  // OTA upload blocks the main loop; the main loop's own TX pauses meanwhile.
  bool  ota_safe_stop_{true};
  std::atomic<bool> ota_keepalive_active_{false};
  std::atomic<bool> ota_keepalive_stop_{false};
  uint8_t ota_room_lo_{0xFE}, ota_room_hi_{0xFF};  // room word frozen at OTA start
  static void ota_keepalive_task_(void *arg);
  // true = report current_temperature_sensor as the control unit's room sensor;
  // false = hand back the heater's own sensor.
  bool  room_sensor_controller_{false};
  bool  room_from_controller_() const {
    return room_sensor_controller_ && current_temp_sensor_ != nullptr && ext_temp_ok_;
  }
  float    ext_temp_c_{NAN};          // last current_temperature_sensor value, °C (NAN = sensor has none)
  uint32_t t_ext_temp_{0};            // when it last arrived or was confirmed by a live HA connection
  bool     ext_temp_ok_{false};       // fresh enough to regulate on
  bool     ext_temp_fault_published_{false};
  float    intake_temp_c_{NAN};       // FD01 word 2
  uint32_t t_intake_{0};              // when it was read
  uint16_t own_room_word_{0xFFFE};    // 0x2C4 D5/D6 while the heater idles and nothing is commanded
  uint8_t  diag_phase_{0xFF};         // last FD10 byte 1 (0xFF = unknown)
  uint32_t t_diag_phase_{0};
  bool     settings_dirty_{false};    // room sensor selection changed: resend the settings frames
  uint8_t  settings_change_ctr_{0};   // 0x63 D4, counts 1→2→3→1 with every change (0 after power-up)
  // Controller identity. Defaults = the maintainer's EasyStart Pro. The heater
  // accepted any ID tested (incl. made-up and MAC-derived) and doesn't check 0x62 D8.
  gpio_num_t can_tx_pin_{CAN_TX_PIN_DEFAULT};
  gpio_num_t can_rx_pin_{CAN_RX_PIN_DEFAULT};
  uint8_t ctrl_id_[3]{0x82, 0xB6, 0x09};  // 0x60D D3–D5
  uint8_t init_62_last_{0xF1};            // 0x62 D8

  // ── Other controller on the bus (e.g. a real EasyStart Pro) ───────────
  bool     foreign_ctrl_present_{false};
  bool     foreign_fault_published_{false};
  uint32_t foreign_ctrl_last_ms_{0};
  uint8_t  foreign_ctrl_id_[3]{};
  void     note_foreign_controller_(const twai_message_t &msg);

  CallbackManager<void(uint32_t, bool, const uint8_t *, uint8_t)> frame_callback_;

  // ── Cooldown (D1=IDLE, D2 bit3 set, D3=0) ─────────────────────────────
  bool     cooldown_{false};
  void restart_handshake_();

  // ── CAN state ────────────────────────────────────────────────────────
  uint8_t  heater_d1_state_{0};
  uint8_t  heater_fault_code_{0};      // 0x2C4 D3: 0x00=ok, 0x20=flame loss, 0x40=overtemp
  bool     flame_active_{false};
  bool     flag_0x20_{false};
  bool     heater_connected_{false};

  // ── IDLE lock (D1=IDLE with D3≠0, not following a 0x0B fault) ─────────
  // Seen after every heater power interruption (D3=0x04): the heater ignores
  // HEAT/FAN until 0x54 goes from a non-idle command back to IDLE. We detect
  // it and send a short FAN→IDLE pulse to release it.
  bool     auto_clear_idle_lock_{true};
  bool     post_fault_window_{false};  // set on D1=0x0B; D3 then lingers in IDLE
  bool     idle_lock_{false};
  uint8_t  idle_lock_phase_{0};        // 0=wait, 1=pulse FAN, 2=force IDLE
  uint8_t  idle_lock_attempts_{0};
  uint32_t idle_lock_t_{0};
  uint32_t idle_lock_next_try_{0};
  bool     idle_lock_gave_up_{false};
  uint32_t heater_last_seen_{0};
  bool     driver_installed_{false};

  // ── Max run time ──────────────────────────────────────────────────────
  uint32_t max_run_time_ms_{120 * 60 * 1000};  // 0 = no limit
  bool     run_active_{false};                 // climate mode is not OFF
  uint32_t run_started_ms_{0};                 // when it left OFF

  // ── Command state ─────────────────────────────────────────────────────
  bool     cmd_heating_{false};
  bool     cmd_fan_{false};
  uint16_t cmd_temp_c_x10_{0};    // temp word sent in 0x54 D3/D4

  // ── TX timers ────────────────────────────────────────────────────────
  uint32_t t_heartbeat_last_{0};
  uint32_t t_cmd_last_{0};
  uint32_t t_status_last_{0};
  uint32_t t_init_last_{0};
  // Bus-error log rate limit (one summary per BUS_ERR_LOG_MS)
  uint32_t bus_err_log_ms_{0};
  uint32_t bus_err_logged_count_{0};
  bool     init_done_{false};

  // ── 0x65 burst sequencing ─────────────────────────────────────────────
  uint8_t  status_seq_{0};           // cycles 0→1→2, maps to D3 01→02→03
  uint8_t  status_burst_idx_{0};
  uint32_t t_burst_frame_last_{0};
  bool     burst_in_progress_{false};

  // ── Error tracking ────────────────────────────────────────────────────
  uint32_t startup_enter_ms_{0};      // when D1 last entered 0x02
  uint8_t  failed_start_count_{0};
  bool     locked_out_{false};
  bool     waiting_heat_confirm_{false};

  // ── UDS diagnostics ───────────────────────────────────────────────────
  bool     diag_enabled_{false};      // `diagnostics:` block present
  bool     diag_in_standby_{false};   // read in CAN standby too (read-only, bus awake only)
  bool     other_tester_seen_{false}; // another tester's request on 0x7A0 recently
  uint32_t t_other_tester_{0};
  uint32_t diag_interval_ms_{10000};  // sweep period while the heater is active
  bool     diag_sweep_active_{false};
  bool     diag_sweep_requested_{true};       // sweep once right after connecting / going idle
  bool     diag_fault_read_requested_{true};  // fault memory is read on demand, not every sweep
  uint8_t  diag_sweep_pos_{0};
  uint32_t t_diag_sweep_last_{0};
  uint32_t t_diag_hours_last_{0};
  bool     diag_hours_read_{false};
  uint32_t diag_unsupported_{0};      // bit per DiagItem the heater rejected
  uint32_t diag_read_once_{0};        // bit per DiagItem that never changes and has been read
  uint8_t  diag_timeouts_{0};         // consecutive unanswered requests
  bool     diag_waiting_{false};      // request in flight
  uint8_t  diag_pending_{0};          // its DiagItem
  uint32_t t_diag_request_{0};
  uint32_t t_diag_done_{0};
  uint32_t bus_awake_since_{0};       // heater frames resumed after a silence
  bool     refresh_on_{false};         // refresh_once() running
  bool     refresh_started_{false};    // its diagnostic sweep has started
  uint32_t refresh_since_{0};
  // The Pro lets the bus sleep before the heater reports the end of its after-run: the
  // entities stayed on "cooldown" until the next wake-up (van, 2026-12-22 23:51). Unit 2
  // keeps the bus awake until the heater says it is at rest, then reads once more.
  uint32_t after_run_since_{0};
  bool     after_run_last_read_{false};
  uint32_t after_run_end_ms_{0};
  bool     after_run_hold_(uint32_t now);
  void     refresh_end_(const char *why);
  // ── Cohabitation state (espar_can_coh.cpp) ──
  bool     coh_enabled_{false};
  bool     keep_awake_{false};         // set_keep_awake()
  uint32_t keep_awake_since_{0};
  uint16_t pro_room_word_{0};          // the Pro's room value (0x54 D5–D6)
  bool     pro_room_valid_{false};
  bool     coh_nm_on_{false};          // NM 0x613 being sent (we ask for the bus)
  bool     coh_app_on_{false};         // 0xF0–0xF3 / 0x101 being sent (bus awake)
  uint32_t coh_last_nm_ms_{0};         // last NM frame (0x600–0x67F) from another node
  uint32_t coh_last_pro_nm_ms_{0};     // last 0x60D
  uint32_t coh_need_until_{0};         // keep NM on until (command, roll call...)
  uint32_t coh_t_nm_{0}, coh_t_app_{0}, coh_t_101_{0};
  uint8_t  coh_101_seq_{0};
  uint8_t  pro54_[4]{0x00, 0x00, 0xFE, 0xFF};
  bool     pro54_valid_{false};
  uint32_t pro54_ms_{0};
  uint8_t  coh_f0_[4]{0x00, 0x00, 0xFE, 0xFF};   // override while a request is being taken
  uint32_t coh_f0_until_{0};
  uint8_t  coh_req_[8]{};
  uint8_t  coh_req_left_{0};
  uint32_t coh_req_t_{0};
  bool     coh_req_wait_pro_{false};   // request queued until the Pro is awake
  uint8_t  coh_req_ctr_{0};            // change counter of the last request (0x5D / 0xF9 D1 bits 2-3), shared with the Pro
  uint8_t  coh_req_try_{0};            // attempts made for the current request
  uint32_t coh_req_check_at_{0};       // when to check that the Pro took it (0 = nothing pending)
  // Run asked by this board: the unit that starts a run sends its countdown (heard from the
  // Pro as unit 2: 0xFA = 0x5E + 0x9C, minutes left + counter, x4 every 60 s) and ends it.
  bool     coh_run_ours_{false};
  uint32_t coh_run_start_ms_{0};
  static constexpr uint16_t COH_NO_END = 0x7FFF;   // duration word of a run without end ("∞" on the Pro)
  uint16_t coh_run_minutes_{0};
  uint16_t coh_run_left_{0};           // minutes left at the last countdown
  uint8_t  coh_fa_[8]{};
  uint8_t  coh_fa_left_{0};
  uint8_t  coh_fa_ctr_{0};
  int32_t  coh_remaining_pub_{-1};
  sensor::Sensor *coh_remaining_sensor_{nullptr};
  void coh_publish_remaining_(int32_t minutes);
  uint32_t coh_req_queued_ms_{0};
  bool     coh_settings_pending_{false};
  uint32_t coh_t_settings_{0};
  bool     coh_rollcall_seen_{false};
  uint8_t  pro_clock_[6]{};
  bool     pro_clock_seen_{false};
  uint8_t  pro_timer_ctr_[3]{0, 0, 0};
  uint8_t  coh_timer_[3][8]{};
  uint8_t  coh_timer_left_[3]{0, 0, 0};
  uint8_t  coh_clock_[6]{};
  uint8_t  coh_clock_left_{0};
  std::string coh_status_;
  text_sensor::TextSensor *coh_status_sensor_{nullptr};
  void coh_rx_(const twai_message_t &msg);
  void coh_loop_(uint32_t now);
  void note_bus_rx_();                   // a frame was received (bus activity sensors)
  void update_bus_status_(uint32_t now);  // publish bus status / frames per second / idle time
  void coh_control_();
  void coh_queue_request_(const uint8_t *req, const uint8_t *f0);
  void coh_send_settings_();
  void coh_follow_pro_();
  void coh_publish_status_(const char *s);

  // EasyStart Pro decoding (espar_can_pro.cpp)
  struct ProSaved {
    uint8_t timer[3][7];
    uint8_t clock[6];
    uint8_t valid;       // bits 0-2 timers 1-3, bit 3 clock
  } __attribute__((packed));
  ProSaved pro_saved_{};
  ESPPreferenceObject pro_pref_;
  sensor::Sensor *pro_room_sensor_{nullptr};
  sensor::Sensor *pro_setpoint_sensor_{nullptr};
  sensor::Sensor *regulating_temperature_sensor_{nullptr};
  text_sensor::TextSensor *pro_timer_sensor_[3]{nullptr, nullptr, nullptr};
  text_sensor::TextSensor *pro_clock_sensor_{nullptr};
  text_sensor::TextSensor *pro_event_frame_sensor_{nullptr};
  text_sensor::TextSensor *pro_countdown_frame_sensor_{nullptr};
  binary_sensor::BinarySensor *pro_timer_active_sensor_{nullptr};
  uint32_t pro_room_ms_{0};
  uint32_t pro_clock_check_ms_{0};
#ifdef USE_TIME
  time::RealTimeClock *time_{nullptr};
#endif
  void pro_setup_();
  void pro_rx_(const twai_message_t &msg);
  void pro_loop_(uint32_t now);
  void pro_publish_timer_active_();
  static std::string pro_timer_text_(const uint8_t *d);
  static std::string pro_clock_text_(const uint8_t *d);

  // ISO-TP reassembly
  uint8_t  diag_buf_[DIAG_BUF_SIZE];
  uint16_t diag_len_{0};
  uint16_t diag_expected_{0};
  uint8_t  diag_next_seq_{0};
};

}  // namespace espar_can
}  // namespace esphome
