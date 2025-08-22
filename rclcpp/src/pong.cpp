#include <rclcpp/rclcpp.hpp>
#include <std_msgs/msg/u_int8_multi_array.hpp>

class PongNode : public rclcpp::Node {
public:
    PongNode()
    : Node("pong_node", rclcpp::NodeOptions().use_intra_process_comms(false)) {
        publisher_ = this->create_publisher<std_msgs::msg::UInt8MultiArray>("pong", 10);
        subscription_ = this->create_subscription<std_msgs::msg::UInt8MultiArray>(
            "ping", 10,
            std::bind(&PongNode::callback, this, std::placeholders::_1)
        );

        RCLCPP_INFO(this->get_logger(), "Pong node started.");
    }

private:
    void callback(const std_msgs::msg::UInt8MultiArray::SharedPtr msg) {
        publisher_->publish(*msg);  // Echo the message back
    }

    rclcpp::Publisher<std_msgs::msg::UInt8MultiArray>::SharedPtr publisher_;
    rclcpp::Subscription<std_msgs::msg::UInt8MultiArray>::SharedPtr subscription_;
};

int main(int argc, char **argv) {
    rclcpp::init(argc, argv);
    rclcpp::spin(std::make_shared<PongNode>());
    rclcpp::shutdown();
    return 0;
}
