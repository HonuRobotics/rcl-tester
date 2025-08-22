#include "rclcpp/rclcpp.hpp"
#include "rcl_tester_rclcpp/srv/huge_payload.hpp"
#include <cstring>

using std::placeholders::_1;
using std::placeholders::_2;

class HugePayloadServer : public rclcpp::Node {
public:
  HugePayloadServer() : Node("huge_payload_server") {
    service_ = create_service<rcl_tester_rclcpp::srv::HugePayload>(
      "huge_payload_service",
      std::bind(&HugePayloadServer::handle_request, this, _1, _2));
  }

private:
  void handle_request(
    const std::shared_ptr<rcl_tester_rclcpp::srv::HugePayload::Request> request,
    std::shared_ptr<rcl_tester_rclcpp::srv::HugePayload::Response> response)
  {
    RCLCPP_INFO(this->get_logger(), "Received payload of size: %zu", request->data.size());
    response->data = request->data;
    response->success = true;
  }

  rclcpp::Service<rcl_tester_rclcpp::srv::HugePayload>::SharedPtr service_;
};

int main(int argc, char **argv) {
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<HugePayloadServer>());
  rclcpp::shutdown();
  return 0;
}
