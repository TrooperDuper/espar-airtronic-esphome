#pragma once
#include <cstdint>
#include <cstring>
#include <map>
#include <vector>
namespace esphome {
// Flash storage kept in memory: it survives a simulated reboot, not the end of the process.
std::map<uint32_t, std::vector<uint8_t>> &sim_flash();
class ESPPreferenceObject {
 public:
  ESPPreferenceObject() = default;
  explicit ESPPreferenceObject(uint32_t key) : key_(key), ok_(true) {}
  template<typename T> bool save(const T *src) {
    if (!ok_) return false;
    auto &v = sim_flash()[key_];
    v.assign((const uint8_t *) src, (const uint8_t *) src + sizeof(T));
    return true;
  }
  template<typename T> bool load(T *dest) {
    if (!ok_) return false;
    auto it = sim_flash().find(key_);
    if (it == sim_flash().end() || it->second.size() != sizeof(T)) return false;
    memcpy(dest, it->second.data(), sizeof(T));
    return true;
  }
 protected:
  uint32_t key_{0};
  bool ok_{false};
};
class ESPPreferences {
 public:
  template<typename T> ESPPreferenceObject make_preference(uint32_t type, bool = true) { return ESPPreferenceObject(type); }
};
extern ESPPreferences *global_preferences;
}  // namespace esphome
