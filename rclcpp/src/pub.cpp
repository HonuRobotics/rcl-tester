#include <chrono>
#include <rclcpp/rclcpp.hpp>
#include <std_msgs/msg/u_int8_multi_array.hpp>

int main(int argc, char *argv[]) {
    rclcpp::init(argc, argv);
    auto node = rclcpp::Node::make_shared("param_pub");

    node->declare_parameter<double>("rate", 1.0);
    node->declare_parameter<int>("payload_size", 20);
    node->declare_parameter<std::string>("topic_name", "default_topic");
    node->declare_parameter<double>("duration", 3.0);  // 0.0 means infinite

    double rate_hz, duration;
    std::size_t payload_size;
    std::string topic_name;

    node->get_parameter("rate", rate_hz);
    node->get_parameter("payload_size", payload_size);
    node->get_parameter("topic_name", topic_name);
    node->get_parameter("duration", duration);

    RCLCPP_INFO(node->get_logger(), "Using rate: %.2f Hz", rate_hz);
    RCLCPP_INFO(node->get_logger(), "Payload size: %zu", payload_size);
    RCLCPP_INFO(node->get_logger(), "Topic name: %s", topic_name.c_str());
    RCLCPP_INFO(node->get_logger(), "Run duration: %.2f seconds (0 = infinite)", duration);

    auto pub = node->create_publisher<std_msgs::msg::UInt8MultiArray>(topic_name, 10);
    rclcpp::WallRate loop_rate(rate_hz);

    int count = 0;
    auto start_time = std::chrono::steady_clock::now();

    while (rclcpp::ok()) {
        auto now = std::chrono::steady_clock::now();
        std::chrono::duration<double> elapsed = now - start_time;

        if (duration > 0.0 && elapsed.count() >= duration) {
            RCLCPP_INFO(node->get_logger(), "Reached duration limit (%.2f s). Exiting.", duration);
            break;
        }

        std_msgs::msg::UInt8MultiArray msg;
        msg.data.resize(payload_size, 0xAB);

        pub->publish(msg);
        RCLCPP_INFO(node->get_logger(), "Published message #%d with %zu bytes", count++, msg.data.size());

        rclcpp::spin_some(node);
        loop_rate.sleep();
    }

    rclcpp::shutdown();
    return 0;
}
