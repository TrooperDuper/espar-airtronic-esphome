#pragma once
#include <cmath>
#include <cstdint>
#include <set>
#include "esphome/core/helpers.h"
namespace esphome {
void sim_climate_published();
namespace climate {
enum ClimateMode : uint8_t { CLIMATE_MODE_OFF = 0, CLIMATE_MODE_HEAT_COOL, CLIMATE_MODE_COOL, CLIMATE_MODE_HEAT,
                             CLIMATE_MODE_FAN_ONLY, CLIMATE_MODE_DRY, CLIMATE_MODE_AUTO };
enum ClimateAction : uint8_t { CLIMATE_ACTION_OFF = 0, CLIMATE_ACTION_COOLING = 2, CLIMATE_ACTION_HEATING = 3,
                               CLIMATE_ACTION_IDLE = 4, CLIMATE_ACTION_DRYING = 5, CLIMATE_ACTION_FAN = 6 };
enum ClimateFeature : uint32_t { CLIMATE_SUPPORTS_CURRENT_TEMPERATURE = 1, CLIMATE_SUPPORTS_ACTION = 16 };
class ClimateTraits {
 public:
  void add_feature_flags(uint32_t) {}
  void set_supported_modes(std::set<ClimateMode>) {}
  void add_supported_mode(ClimateMode) {}
  void set_visual_min_temperature(float) {}
  void set_visual_max_temperature(float) {}
  void set_visual_temperature_step(float) {}
  void set_visual_target_temperature_step(float) {}
  void set_visual_current_temperature_step(float) {}
  void set_supports_current_temperature(bool) {}
  void set_supports_action(bool) {}
};
class Climate;
class ClimateCall {
 public:
  explicit ClimateCall(Climate *p) : parent_(p) {}
  ClimateCall &set_mode(ClimateMode m) { mode_ = m; return *this; }
  ClimateCall &set_target_temperature(float t) { target_ = t; return *this; }
  const optional<ClimateMode> &get_mode() const { return mode_; }
  const optional<float> &get_target_temperature() const { return target_; }
  void perform();
 protected:
  Climate *parent_;
  optional<ClimateMode> mode_;
  optional<float> target_;
};
class Climate {
 public:
  virtual ~Climate() = default;
  ClimateMode mode{CLIMATE_MODE_OFF};
  ClimateAction action{CLIMATE_ACTION_OFF};
  float target_temperature{NAN};
  float current_temperature{NAN};
  void publish_state() { sim_climate_published(); }
  ClimateCall make_call() { return ClimateCall(this); }
  virtual ClimateTraits traits() = 0;
  virtual void control(const ClimateCall &call) = 0;
};
inline void ClimateCall::perform() { parent_->control(*this); }
}  // namespace climate
}  // namespace esphome
