#include <getopt.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <iostream>
#include <memory>
#include <rclcpp/rclcpp.hpp>
#include <std_msgs/msg/u_int8_multi_array.hpp>
#include <string>
#include <thread>
#include <vector>

using std::placeholders::_1;

class PingPongNode : public rclcpp::Node {
   public:
    PingPongNode(const std::string &mode, size_t payload_size, size_t total_samples, int frequency_hz)
        : Node(mode + "_node"),
          mode_(mode),
          payload_size_(payload_size),
          total_samples_(total_samples),
          frequency_hz_(frequency_hz),
          finished_(false) {
        if (mode_ == "ping") {
            setup_ping();
        } else {
            setup_pong();
        }
    }

   private:
    std::string mode_;
    size_t payload_size_;
    size_t total_samples_;
    int frequency_hz_;
    bool finished_;
    std::vector<uint64_t> rtts_;
    uint64_t message_count_ = 0;
    uint64_t last_print_time_ = 0;
    uint64_t last_timestamp_ = 0;
    size_t last_payload_size_ = 0;

    rclcpp::Publisher<std_msgs::msg::UInt8MultiArray>::SharedPtr publisher_;
    rclcpp::Subscription<std_msgs::msg::UInt8MultiArray>::SharedPtr subscription_;
    rclcpp::TimerBase::SharedPtr timer_;

    uint64_t now_ns() {
        return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch())
            .count();
    }

    void setup_ping() {
        publisher_ = this->create_publisher<std_msgs::msg::UInt8MultiArray>("ping", 10);
        subscription_ = this->create_subscription<std_msgs::msg::UInt8MultiArray>(
            "pong", 10, std::bind(&PingPongNode::ping_callback, this, _1));

        auto period = std::chrono::milliseconds(1000 / frequency_hz_);
        timer_ = this->create_wall_timer(period, std::bind(&PingPongNode::publish_ping, this));

        RCLCPP_INFO(this->get_logger(), "Freq: %d Hz, Payload: %zu bytes, Samples: %zu", frequency_hz_, payload_size_,
                    total_samples_);
    }

    void setup_pong() {
        publisher_ = this->create_publisher<std_msgs::msg::UInt8MultiArray>("pong", 10);
        subscription_ = this->create_subscription<std_msgs::msg::UInt8MultiArray>(
            "ping", 10, std::bind(&PingPongNode::pong_callback, this, _1));

        timer_ = this->create_wall_timer(std::chrono::seconds(2), std::bind(&PingPongNode::print_pong_status, this));

        last_print_time_ = now_ns();
        RCLCPP_INFO(this->get_logger(), "Pong begin looping...");
    }

    void publish_ping() {
        if (finished_ || rtts_.size() >= total_samples_) {
            return;
        }

        auto msg = std_msgs::msg::UInt8MultiArray();
        msg.data.resize(payload_size_, 0xAA);

        uint64_t t = now_ns();
        std::memcpy(msg.data.data(), &t, sizeof(uint64_t));

        publisher_->publish(msg);
    }

    void ping_callback(const std_msgs::msg::UInt8MultiArray::SharedPtr msg) {
        if (finished_) {
            return;
        }

        uint64_t sent_time;
        std::memcpy(&sent_time, msg->data.data(), sizeof(uint64_t));
        uint64_t now = now_ns();
        uint64_t rtt = now - sent_time;
        rtts_.push_back(rtt);

        if (rtts_.size() >= total_samples_) {
            finished_ = true;
            timer_->cancel();
            print_statistics();
            rclcpp::shutdown();
        }
    }

    void pong_callback(const std_msgs::msg::UInt8MultiArray::SharedPtr msg) {
        message_count_++;

        std::memcpy(&last_timestamp_, msg->data.data(), sizeof(uint64_t));
        last_payload_size_ = msg->data.size();

        publisher_->publish(*msg);
    }

    void print_pong_status() {
        uint64_t current_time = now_ns();
        RCLCPP_INFO(this->get_logger(),
                    "Pong status: received %lu messages (last payload: %zu bytes, last timestamp: %lu ns)",
                    message_count_, last_payload_size_, last_timestamp_);
    }

    void print_statistics() {
        if (rtts_.empty()) return;

        std::sort(rtts_.begin(), rtts_.end());
        auto get_percentile = [](const std::vector<uint64_t> &data, double p) {
            size_t idx = (size_t)(p * data.size());
            if (idx >= data.size()) idx = data.size() - 1;
            return data[idx];
        };

        printf("\nRTT stats (nanoseconds):\n");
        printf("Min : %lu\n", rtts_.front());
        printf("p05 : %lu\n", get_percentile(rtts_, 0.05));
        printf("p25 : %lu\n", get_percentile(rtts_, 0.25));
        printf("p50 : %lu\n", get_percentile(rtts_, 0.50));
        printf("p75 : %lu\n", get_percentile(rtts_, 0.75));
        printf("p95 : %lu\n", get_percentile(rtts_, 0.95));
        printf("Max : %lu\n", rtts_.back());
    }
};

void print_help(const char *program) {
    std::cout << "Usage: " << program
              << " [--mode ping|pong] [--payload <bytes>] [--sample <count>] [--frequency <Hz>] [--threads <count>] "
                 "[--help]\n";
}

bool parse_args(int argc, char *argv[], std::string &mode, size_t &payload_size, size_t &total_samples,
                int &frequency_hz, int &num_threads) {
    mode = "ping";
    payload_size = 64;
    total_samples = 100;
    frequency_hz = 10;
    num_threads = 1;

    const struct option long_options[] = {{"mode", required_argument, nullptr, 'm'},
                                          {"payload", required_argument, nullptr, 'p'},
                                          {"sample", required_argument, nullptr, 's'},
                                          {"frequency", required_argument, nullptr, 'f'},
                                          {"threads", required_argument, nullptr, 't'},
                                          {"help", no_argument, nullptr, 'h'},
                                          {nullptr, 0, nullptr, 0}};

    int opt;
    while ((opt = getopt_long(argc, argv, "m:p:s:f:t:h", long_options, nullptr)) != -1) {
        switch (opt) {
            case 'm':
                mode = optarg;
                break;
            case 'p':
                payload_size = std::atoi(optarg);
                if (payload_size <= 0) payload_size = 64;
                break;
            case 's':
                total_samples = std::atoi(optarg);
                if (total_samples <= 0) total_samples = 100;
                break;
            case 'f':
                frequency_hz = std::atoi(optarg);
                if (frequency_hz <= 0) frequency_hz = 10;
                break;
            case 't':
                num_threads = std::atoi(optarg);
                if (num_threads <= 0) num_threads = 1;
                break;
            case 'h':
                print_help(argv[0]);
                return false;
            default:
                std::cerr << "Unknown arg\n";
                print_help(argv[0]);
                return false;
        }
    }

    if (mode != "ping" && mode != "pong") {
        std::cerr << "Invalid --mode\n";
        return false;
    }

    return true;
}

int main(int argc, char *argv[]) {
    std::string mode;
    size_t payload_size;
    size_t total_samples;
    int frequency_hz;
    int num_threads;

    if (!parse_args(argc, argv, mode, payload_size, total_samples, frequency_hz, num_threads)) {
        return 1;
    }

    rclcpp::init(argc, argv);

    auto node = std::make_shared<PingPongNode>(mode, payload_size, total_samples, frequency_hz);

    if (num_threads <= 1) {
        rclcpp::executors::SingleThreadedExecutor executor;
        executor.add_node(node);
        executor.spin();
    } else {
        rclcpp::executors::MultiThreadedExecutor executor(rclcpp::ExecutorOptions(), num_threads);
        executor.add_node(node);
        executor.spin();
    }

    rclcpp::shutdown();
    return 0;
}
