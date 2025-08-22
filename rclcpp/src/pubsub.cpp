#include <chrono>
#include <cstdlib>
#include <string>
#include <iostream>
#include <thread>
#include <vector>

#include "rclcpp/rclcpp.hpp"
#include "std_msgs/msg/u_int8_multi_array.hpp"

void print_help(const std::string &program) {
    std::cout << "Usage: " << program << " [--mode pub|sub] [--topic <name>] [--duration <sec>] [--rate <Hz>] [--payload_size <bytes>] [--help]\n"
              << "Options:\n"
              << "  --mode pub|sub            Run as publisher or subscriber (default: sub)\n"
              << "  --topic <name>            Topic name (default: default_topic)\n"
              << "  --duration <seconds>      Run duration (0 = infinite, default: 3.0)\n"
              << "  --rate <Hz>               Publishing rate (Hz) [pub only] (default: 1.0)\n"
              << "  --payload_size <bytes>    Size of published payload [pub only] (default: 20)\n"
              << "  --help                    Show this message\n";
}

bool parse_args(
    int argc, char *argv[],
    std::string &mode,
    std::string &topic_name,
    double &duration,
    double &rate,
    std::size_t &payload_size
) {
    // Defaults
    mode = "sub";
    topic_name = "default_topic";
    duration = 3.0;
    rate = 1.0;
    payload_size = 20;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];

        if (arg == "--help") {
            print_help(argv[0]);
            return false;
        } else if (arg == "--mode" && i + 1 < argc) {
            mode = argv[++i];
        } else if (arg == "--topic" && i + 1 < argc) {
            topic_name = argv[++i];
        } else if (arg == "--duration" && i + 1 < argc) {
            duration = std::stod(argv[++i]);
        } else if (arg == "--rate" && i + 1 < argc) {
            rate = std::stod(argv[++i]);
        } else if (arg == "--payload_size" && i + 1 < argc) {
            payload_size = static_cast<std::size_t>(std::stoul(argv[++i]));
        } else {
            std::cerr << "Unknown or incomplete argument: " << arg << "\n";
            print_help(argv[0]);
            return false;
        }
    }

    if (mode != "pub" && mode != "sub") {
        std::cerr << "Invalid --mode. Must be 'pub' or 'sub'\n";
        return false;
    }

    return true;
}

void run_publisher(
    const rclcpp::Node::SharedPtr &node,
    const std::string &topic_name,
    double duration,
    double rate,
    std::size_t payload_size
) {
    RCLCPP_INFO(node->get_logger(), "[pub] Topic: %s | Rate: %.2f Hz | Payload: %zu bytes | Duration: %.2f sec",
                topic_name.c_str(), rate, payload_size, duration);

    auto pub = node->create_publisher<std_msgs::msg::UInt8MultiArray>(topic_name, 10);
    rclcpp::WallRate loop_rate(rate);

    int count = 0;
    auto start_time = std::chrono::steady_clock::now();

    while (rclcpp::ok()) {
        auto now = std::chrono::steady_clock::now();
        double elapsed = std::chrono::duration<double>(now - start_time).count();

        if (duration > 0.0 && elapsed >= duration) {
            RCLCPP_INFO(node->get_logger(), "Reached duration limit. Exiting.");
            break;
        }

        std_msgs::msg::UInt8MultiArray msg;
        msg.data.resize(payload_size, 0xAB);

        pub->publish(msg);
        // RCLCPP_INFO(node->get_logger(), "Published #%d (%zu bytes)", count++, msg.data.size());

        rclcpp::spin_some(node);
        // FIXME
        std::this_thread::sleep_for(std::chrono::milliseconds((int)(1000.0 / rate)));
        // loop_rate.sleep();
    }
}

void run_subscriber(
    const rclcpp::Node::SharedPtr &node,
    const std::string &topic_name,
    double duration
) {
    RCLCPP_INFO(node->get_logger(), "[sub] Topic: %s | Duration: %.2f sec", topic_name.c_str(), duration);

    auto sub = node->create_subscription<std_msgs::msg::UInt8MultiArray>(
        topic_name, 10,
        [node](const std_msgs::msg::UInt8MultiArray::SharedPtr msg) {
            // RCLCPP_INFO(node->get_logger(), "Received %zu bytes", msg->data.size());
        });

    rclcpp::TimerBase::SharedPtr shutdown_timer;
    if (duration > 0.0) {
        shutdown_timer = node->create_wall_timer(
            std::chrono::duration<double>(duration), [node]() {
                RCLCPP_INFO(node->get_logger(), "Reached duration limit. Shutting down.");
                rclcpp::shutdown();
            });
    }

    rclcpp::spin(node);
}

int main(int argc, char *argv[]) {
    rclcpp::init(argc, argv);
    auto node = rclcpp::Node::make_shared("pubsub");

    std::string mode;
    std::string topic_name;
    double duration;
    double rate;
    std::size_t payload_size;

    if (!parse_args(argc, argv, mode, topic_name, duration, rate, payload_size)) {
        rclcpp::shutdown();
        return 1;
    }

    if (mode == "pub") {
        run_publisher(node, topic_name, duration, rate, payload_size);
    } else {
        run_subscriber(node, topic_name, duration);
    }

    rclcpp::shutdown();
    return 0;
}
