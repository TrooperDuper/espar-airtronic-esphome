#pragma once
#include <string>
namespace esphome {
void sim_publish(const std::string &name, const std::string &value);
namespace text_sensor {
class TextSensor {
 public:
  std::string state;
  std::string sim_name;
  void publish_state(const std::string &v) { state = v; sim_publish(sim_name, v); }
};
}  // namespace text_sensor
}  // namespace esphome
