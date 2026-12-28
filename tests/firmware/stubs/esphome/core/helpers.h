#pragma once
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>
namespace esphome {
template<typename T> using optional = std::optional<T>;
inline uint32_t fnv1_hash(const std::string &s) {
  uint32_t h = 2166136261UL;
  for (char c : s) { h *= 16777619UL; h ^= (uint8_t) c; }
  return h;
}
template<typename X> class CallbackManager;
template<typename... Ts> class CallbackManager<void(Ts...)> {
 public:
  void add(std::function<void(Ts...)> &&cb) { cbs_.push_back(std::move(cb)); }
  void call(Ts... args) { for (auto &cb : cbs_) cb(args...); }
 protected:
  std::vector<std::function<void(Ts...)>> cbs_;
};
}  // namespace esphome
