#pragma once
namespace esphome {
namespace api {
class APIServer {
 public:
  bool connected{true};
  bool is_connected() const { return connected; }
  bool is_connected_with_state_subscription() const { return connected; }
};
extern APIServer *global_api_server;
}  // namespace api
}  // namespace esphome
