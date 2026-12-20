#pragma once
#include <cmath>
#include <functional>
#include <string>
#include <vector>
namespace esphome {
void sim_publish(const std::string &name, const std::string &value);
namespace sensor {
class Sensor {
 public:
  float state{NAN};
  std::string sim_name;
  bool has_state() const { return has_state_; }
  void publish_state(float v) {
    state = v; has_state_ = true;
    char b[32];
    if (std::isnan(v)) snprintf(b, sizeof(b), "nan"); else snprintf(b, sizeof(b), "%.2f", v);
    sim_publish(sim_name, b);
    for (auto &cb : cbs_) cb(v);
  }
  void add_on_state_callback(std::function<void(float)> &&cb) { cbs_.push_back(std::move(cb)); }
 protected:
  bool has_state_{false};
  std::vector<std::function<void(float)>> cbs_;
};
}  // namespace sensor
}  // namespace esphome
