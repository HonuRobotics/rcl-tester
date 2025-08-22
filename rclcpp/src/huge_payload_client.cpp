#include "rclcpp/rclcpp.hpp"
#include "rcl_tester_rclcpp/srv/huge_payload.hpp"
#include <cassert>
#include <vector>
#include <chrono>

int main(int argc, char **argv) {
  rclcpp::init(argc, argv);
  auto node = rclcpp::Node::make_shared("huge_payload_client");

  auto client = node->create_client<rcl_tester_rclcpp::srv::HugePayload>("huge_payload_service");
  while (!client->wait_for_service(std::chrono::seconds(1))) {
    RCLCPP_INFO(node->get_logger(), "Waiting for service...");
  }

  const size_t payload_size = 10 * 1024 * 1024; // 10 MB
  const int iterations = 1000;

  for (int i = 0; i < iterations; ++i) {
    auto request = std::make_shared<rcl_tester_rclcpp::srv::HugePayload::Request>();
    request->data.resize(payload_size, static_cast<uint8_t>(i % 256)); // Fill with pattern

    auto start = node->now();
    auto future = client->async_send_request(request);
    rclcpp::spin_until_future_complete(node, future);
    auto end = node->now();

    if (future.valid() && future.get()->success) {
      auto duration = end - start;
      RCLCPP_INFO(
        node->get_logger(),
        "[%03d] Payload sent: %zu bytes, round-trip time: %.3f ms",
        i + 1,
        payload_size,
        duration.seconds() * 1000.0
      );
    } else {
      RCLCPP_ERROR(node->get_logger(), "[%03d] Service call failed", i + 1);
    }
  }

  rclcpp::shutdown();
  return 0;
}
