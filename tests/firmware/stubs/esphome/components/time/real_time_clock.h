#pragma once
#include <cstdint>
namespace esphome {
struct ESPTime {
  uint8_t second{0}, minute{0}, hour{0};
  uint8_t day_of_week{1};   // 1 = Sunday … 7 = Saturday
  bool valid{false};
  bool is_valid() const { return valid; }
};
namespace time {
class RealTimeClock {
 public:
  ESPTime sim_now;
  ESPTime now() { return sim_now; }
};
}  // namespace time
}  // namespace esphome
