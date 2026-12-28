#pragma once
#include <string>
namespace esphome {
void sim_publish(const std::string &name, const std::string &value);
namespace binary_sensor {
class BinarySensor {
 public:
  bool state{false};
  std::string sim_name;
  void publish_state(bool v) { state = v; sim_publish(sim_name, v ? "on" : "off"); }
};
}  // namespace binary_sensor
}  // namespace esphome
