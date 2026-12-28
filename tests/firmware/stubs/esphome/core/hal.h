#pragma once
#include <cstdint>
namespace esphome {
uint32_t millis();          // simulated clock (sim.cpp)
inline void delay(uint32_t) {}
inline void yield() {}
}  // namespace esphome
