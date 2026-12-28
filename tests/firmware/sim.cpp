// =============================================================================
// Host simulator for the espar_can component (tests only).
//
// It builds the REAL component sources (espar_can.cpp, espar_can_coh.cpp,
// espar_can_pro.cpp) on a PC against the small stand-in headers in stubs/, with a
// simulated clock and a simulated CAN bus. Nothing of the component is changed.
//
// It reads a script on stdin and prints what the firmware does on stdout:
//
//   in:   opt <name> <0|1>          before boot: standby, cohab, diag, diag_standby
//         boot                      (re)start the firmware; flash storage is kept
//         rx <ms> <id> <hex bytes>  a frame arrives on the bus at <ms> (absolute)
//         at <ms>                   run the firmware until <ms>
//         mode off|heat|fan [°C]    Home Assistant thermostat call
//         cohab on|off | runtime <min> | refresh | keepawake on|off | diag_standby on|off
//         clock <wd> <h> <m> <s>    coh_set_clock (wd 0 = Monday)
//         rtc <dow> <h> <m> <s>     the board's real time (dow 1 = Sunday), then valid
//         clocknow                  set_pro_clock_now
//         timer <idx> <mask> <h> <m> <mode> <setpoint> <minutes> <active>
//   out:  TX <ms> <id> <hex bytes>  a frame the firmware sent
//         PUB <ms> <entity> <value> a state published to Home Assistant
//         CLIMATE <ms> <mode> <action> <target> <current>
//         LOG <ms> <level> <tag> <text>   (only with SIM_LOG=1)
// =============================================================================
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "espar_can.h"
#include "esphome/components/api/api_server.h"

using namespace esphome;

// ── Simulated world ───────────────────────────────────────────────────────────
static uint32_t g_now = 1000;                       // ms since "power-up"
static bool g_log = false;
struct RxFrame { uint32_t at; twai_message_t msg; };
static std::deque<RxFrame> g_rx;                    // frames still to arrive, sorted by time
static espar_can::EsparCanComponent *g_comp = nullptr;

namespace esphome {
uint32_t millis() { return g_now; }
void sim_log(char level, const char *tag, const char *fmt, ...) {
  if (!g_log) return;
  char buf[512];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  printf("LOG %u %c %s %s\n", g_now, level, tag, buf);
}
void sim_publish(const std::string &name, const std::string &value) {
  if (!name.empty()) printf("PUB %u %s %s\n", g_now, name.c_str(), value.c_str());
}
void sim_climate_published() {
  if (!g_comp) return;
  static const char *const MODES[] = {"off", "heat_cool", "cool", "heat", "fan", "dry", "auto"};
  static const char *const ACTIONS[] = {"off", "?", "cooling", "heating", "idle", "drying", "fan"};
  printf("CLIMATE %u %s %s %.1f %.1f\n", g_now, MODES[g_comp->mode], ACTIONS[g_comp->action],
         g_comp->target_temperature, g_comp->current_temperature);
}
std::map<uint32_t, std::vector<uint8_t>> &sim_flash() {
  static std::map<uint32_t, std::vector<uint8_t>> flash;
  return flash;
}
static ESPPreferences g_prefs;
ESPPreferences *global_preferences = &g_prefs;
namespace api {
static APIServer g_api;
APIServer *global_api_server = &g_api;
}  // namespace api
}  // namespace esphome

// ── Simulated CAN driver ──────────────────────────────────────────────────────
esp_err_t twai_driver_install(const twai_general_config_t *, const twai_timing_config_t *, const twai_filter_config_t *) { return ESP_OK; }
esp_err_t twai_start() { return ESP_OK; }
esp_err_t twai_reconfigure_alerts(uint32_t, uint32_t *) { return ESP_OK; }
esp_err_t twai_read_alerts(uint32_t *alerts, TickType_t) { *alerts = 0; return ESP_ERR_TIMEOUT; }
esp_err_t twai_get_status_info(twai_status_info_t *st) { memset(st, 0, sizeof(*st)); return ESP_OK; }
esp_err_t twai_initiate_recovery() { return ESP_OK; }
esp_err_t twai_clear_transmit_queue() { return ESP_OK; }
esp_err_t twai_transmit(const twai_message_t *msg, TickType_t) {
  printf("TX %u %03X", g_now, msg->identifier);
  for (uint8_t i = 0; i < msg->data_length_code && i < 8; i++) printf(" %02X", msg->data[i]);
  printf("\n");
  return ESP_OK;
}
esp_err_t twai_receive(twai_message_t *msg, TickType_t) {
  if (g_rx.empty() || g_rx.front().at > g_now) return ESP_ERR_TIMEOUT;
  *msg = g_rx.front().msg;
  g_rx.pop_front();
  return ESP_OK;
}

// ── The firmware under test, wired like the YAML does ─────────────────────────
struct Rig {
  espar_can::EsparCanComponent comp;
  std::vector<std::unique_ptr<sensor::Sensor>> sensors;
  std::vector<std::unique_ptr<text_sensor::TextSensor>> texts;
  std::vector<std::unique_ptr<binary_sensor::BinarySensor>> binaries;
  time::RealTimeClock rtc;
  sensor::Sensor *s(const char *name) {
    sensors.emplace_back(new sensor::Sensor());
    sensors.back()->sim_name = name;
    return sensors.back().get();
  }
  text_sensor::TextSensor *t(const char *name) {
    texts.emplace_back(new text_sensor::TextSensor());
    texts.back()->sim_name = name;
    return texts.back().get();
  }
  binary_sensor::BinarySensor *b(const char *name) {
    binaries.emplace_back(new binary_sensor::BinarySensor());
    binaries.back()->sim_name = name;
    return binaries.back().get();
  }
};

struct Options { bool standby = true, cohab = true, diag = true, diag_standby = true; };

static std::unique_ptr<Rig> boot(const Options &o, const ESPTime &rtc_now) {
  g_comp = nullptr;
  std::unique_ptr<Rig> r(new Rig());
  auto &c = r->comp;
  c.set_can_pins(15, 16);
  c.set_start_in_standby(o.standby);
  c.set_max_run_time_minutes(0);
  c.set_heater_state_sensor(r->t("heater_state"));
  c.set_fault_sensor(r->t("heater_fault"));
  c.set_connected_sensor(r->b("connected"));
  c.set_flame_sensor(r->b("burning"));
  c.set_regulating_temperature_sensor(r->s("regulating_temperature"));
  c.set_coh_status_sensor(r->t("cohabitation_status"));
  c.set_coh_remaining_sensor(r->s("remaining_time"));
  c.set_bus_status_sensor(r->t("can_bus"));
  c.set_pro_room_sensor(r->s("remote_room_temperature"));
  c.set_pro_setpoint_sensor(r->s("remote_setpoint"));
  c.set_pro_timer_sensor(0, r->t("timer_1"));
  c.set_pro_timer_sensor(1, r->t("timer_2"));
  c.set_pro_timer_sensor(2, r->t("timer_3"));
  c.set_pro_timer_active_sensor(r->b("timer_active"));
  c.set_pro_clock_sensor(r->t("remote_clock"));
  c.set_pro_event_frame_sensor(r->t("remote_event_frame"));
  c.set_pro_countdown_frame_sensor(r->t("remote_countdown_frame"));
  r->rtc.sim_now = rtc_now;
  c.set_time(&r->rtc);
  c.set_diagnostics_enabled(o.diag);
  c.set_diagnostics_interval(10000);
  c.set_diagnostics_in_standby(o.diag_standby);
  c.set_supply_voltage_sensor(r->s("supply_voltage"));
  c.set_flame_temperature_sensor(r->s("flame_sensor_temperature"));
  c.set_fault_memory_sensor(r->t("fault_memory"));
  c.set_operating_hours_sensor(r->s("operating_hours"));
  g_comp = &c;
  c.setup();
  c.set_cohabitation(o.cohab);   // the template switch restores after setup
  return r;
}

static void run_until(Rig *r, uint32_t t) {
  // The ESPHome main loop runs about every 2 ms on these boards; frames are handed
  // over at their arrival time.
  while (g_now < t) {
    g_now += 2;
    if (r) r->comp.loop();
  }
}

int main() {
  g_log = getenv("SIM_LOG") != nullptr;
  Options opt;
  ESPTime rtc_now;
  std::unique_ptr<Rig> rig;
  std::string line;
  while (std::getline(std::cin, line)) {
    std::istringstream in(line);
    std::string cmd;
    if (!(in >> cmd) || cmd[0] == '#') continue;
    if (cmd == "opt") {
      std::string k; int v = 0;
      in >> k >> v;
      if (k == "standby") opt.standby = v;
      else if (k == "cohab") opt.cohab = v;
      else if (k == "diag") opt.diag = v;
      else if (k == "diag_standby") opt.diag_standby = v;
      else { fprintf(stderr, "unknown option %s\n", k.c_str()); return 2; }
    } else if (cmd == "boot") {
      rig.reset();
      rig = boot(opt, rtc_now);
    } else if (cmd == "rx") {
      RxFrame f{};
      std::string id, byte;
      in >> f.at >> id;
      f.msg.identifier = strtoul(id.c_str(), nullptr, 16);
      uint8_t n = 0;
      while (n < 8 && in >> byte) f.msg.data[n++] = (uint8_t) strtoul(byte.c_str(), nullptr, 16);
      f.msg.data_length_code = n;
      if (!g_rx.empty() && g_rx.back().at > f.at) { fprintf(stderr, "rx frames must be in time order\n"); return 2; }
      g_rx.push_back(f);
    } else if (cmd == "at") {
      uint32_t t = 0;
      in >> t;
      run_until(rig.get(), t);
    } else if (!rig) {
      fprintf(stderr, "'%s' before boot\n", cmd.c_str());
      return 2;
    } else if (cmd == "mode") {
      std::string m; float temp = NAN;
      in >> m;
      auto call = rig->comp.make_call();
      call.set_mode(m == "heat" ? climate::CLIMATE_MODE_HEAT : m == "fan" ? climate::CLIMATE_MODE_FAN_ONLY : climate::CLIMATE_MODE_OFF);
      if (in >> temp) call.set_target_temperature(temp);
      call.perform();
    } else if (cmd == "temp") {
      float temp = NAN;
      in >> temp;
      auto call = rig->comp.make_call();
      call.set_target_temperature(temp);
      call.perform();
    } else if (cmd == "cohab") {
      std::string v; in >> v;
      rig->comp.set_cohabitation(v == "on");
    } else if (cmd == "runtime") {
      float m = 0; in >> m;
      rig->comp.set_max_run_time_minutes(m);
    } else if (cmd == "refresh") {
      rig->comp.refresh_once();
    } else if (cmd == "keepawake") {
      std::string v; in >> v;
      rig->comp.set_keep_awake(v == "on");
    } else if (cmd == "diag_standby") {
      std::string v; in >> v;
      rig->comp.set_diagnostics_in_standby(v == "on");
    } else if (cmd == "clock") {
      int wd, h, m, s;
      in >> wd >> h >> m >> s;
      rig->comp.coh_set_clock(wd, h, m, s);
    } else if (cmd == "rtc") {
      int dow, h, m, s;
      in >> dow >> h >> m >> s;
      rtc_now.day_of_week = dow; rtc_now.hour = h; rtc_now.minute = m; rtc_now.second = s; rtc_now.valid = true;
      rig->rtc.sim_now = rtc_now;
    } else if (cmd == "clocknow") {
      rig->comp.set_pro_clock_now();
    } else if (cmd == "timer") {
      int idx, mask, h, m, mode, minutes, active; float sp;
      in >> idx >> mask >> h >> m >> mode >> sp >> minutes >> active;
      rig->comp.coh_set_timer(idx, mask, h, m, mode, sp, minutes, active != 0);
    } else {
      fprintf(stderr, "unknown command %s\n", cmd.c_str());
      return 2;
    }
  }
  return 0;
}
