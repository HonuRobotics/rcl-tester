#include <chrono>

#include "rclcpp/rclcpp.hpp"
#include "std_msgs/msg/u_int8_multi_array.hpp"

void callback(const std_msgs::msg::UInt8MultiArray::SharedPtr msg) {
    RCLCPP_INFO(rclcpp::get_logger("sub"), "Received payload of size: %zu bytes. First byte: 0x%02X", msg->data.size(),
                msg->data.empty() ? 0 : msg->data[0]);
}

int main(int argc, char *argv[]) {
    rclcpp::init(argc, argv);
    auto node = rclcpp::Node::make_shared("sub");

    node->declare_parameter<std::string>("topic_name", "default_topic");
    node->declare_parameter<double>("duration", 3.0);  // 0 = run forever

    std::string topic_name;
    double duration;

    node->get_parameter("topic_name", topic_name);
    node->get_parameter("duration", duration);

    RCLCPP_INFO(node->get_logger(), "Subscribing to topic: %s", topic_name.c_str());
    RCLCPP_INFO(node->get_logger(), "Run duration: %.2f seconds (0 = infinite)", duration);

    auto sub = node->create_subscription<std_msgs::msg::UInt8MultiArray>(topic_name, 10, callback);

    // Timer to shut down after duration (if duration > 0)
    rclcpp::TimerBase::SharedPtr shutdown_timer;
    if (duration > 0.0) {
        shutdown_timer = node->create_wall_timer(std::chrono::duration<double>(duration), [node]() {
            RCLCPP_INFO(node->get_logger(), "Reached duration limit. Shutting down.");
            rclcpp::shutdown();
        });
    }

    rclcpp::spin(node);
    return 0;
}
