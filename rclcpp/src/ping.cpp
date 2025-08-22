#include <rclcpp/rclcpp.hpp>
#include <std_msgs/msg/u_int8_multi_array.hpp>
#include <chrono>
#include <thread>
#include <vector>
#include <algorithm>
#include <iostream>
#include <getopt.h>
#include <fstream>

using std::placeholders::_1;

class PingNode : public rclcpp::Node {
public:
    PingNode(int freq, size_t samples, size_t payload, std::string log_file_)
        : Node("ping_node", rclcpp::NodeOptions().use_intra_process_comms(false)),
          frequency_hz(freq),
          total_samples(samples),
          payload_size(payload),
          finished(false),
          log_file(log_file_) {

        publisher = this->create_publisher<std_msgs::msg::UInt8MultiArray>("ping", 10);
        subscription = this->create_subscription<std_msgs::msg::UInt8MultiArray>(
            "pong", 10, std::bind(&PingNode::on_msg, this, _1));

        pub_thread = std::thread(&PingNode::publish_loop, this);
    }

    ~PingNode() {
        if (pub_thread.joinable()) {
            pub_thread.join();
        }
    }

private:
    rclcpp::Publisher<std_msgs::msg::UInt8MultiArray>::SharedPtr publisher;
    rclcpp::Subscription<std_msgs::msg::UInt8MultiArray>::SharedPtr subscription;
    std::vector<uint64_t> rtts;
    std::thread pub_thread;

    int frequency_hz;
    size_t total_samples;
    size_t payload_size;
    bool finished;
    std::string log_file;

    uint64_t now_ns() {
        return std::chrono::duration_cast<std::chrono::nanoseconds>(
                   std::chrono::steady_clock::now().time_since_epoch())
            .count();
    }

    void publish_loop() {
        rclcpp::Rate rate(frequency_hz);
        while (!finished && rclcpp::ok()) {
            auto msg = std_msgs::msg::UInt8MultiArray();
            msg.data.resize(payload_size, 0xAA);
            uint64_t t = now_ns();
            std::memcpy(msg.data.data(), &t, sizeof(uint64_t));

            publisher->publish(msg);
            rate.sleep();
        }
    }

    void on_msg(const std_msgs::msg::UInt8MultiArray::SharedPtr msg) {
        if (rtts.size() >= total_samples) {
            if (!finished) {
                finished = true;
                print_statistics();

                if (log_file != "") {
                    std::ofstream out(log_file);
                    if (!out.is_open()) {
                        std::cerr << "Failed to open output.csv: " << log_file << "\n";
                        return;
                    }
                    out << "Frequency,Payload,RTT\n";

                    for (size_t i = 0; i < rtts.size(); ++i) {
                        out << frequency_hz << "," << payload_size << "," << rtts[i] << "\n";
                    }
                    out.close();
                }
                rclcpp::shutdown();
            }
            return;
        }

        uint64_t sent_time;
        std::memcpy(&sent_time, msg->data.data(), sizeof(uint64_t));
        uint64_t now = now_ns();
        uint64_t rtt = now - sent_time;
        rtts.push_back(rtt);
    }

    void print_statistics() {
        if (rtts.empty()) return;

        std::sort(rtts.begin(), rtts.end());
        auto get_percentile = [](const std::vector<uint64_t> &data, double p) {
            size_t idx = static_cast<size_t>(p * data.size());
            if (idx >= data.size()) idx = data.size() - 1;
            return data[idx];
        };

        std::cout << "\nRTT stats (nanoseconds):\n";
        std::cout << "Min : " << rtts.front() << "\n";
        std::cout << "p05 : " << get_percentile(rtts, 0.05) << "\n";
        std::cout << "p50 : " << get_percentile(rtts, 0.50) << "\n";
        std::cout << "p95 : " << get_percentile(rtts, 0.95) << "\n";
        std::cout << "Max : " << rtts.back() << "\n";
    }
};

// Global args
int frequency_hz = 10;
size_t total_samples = 100;
size_t payload_size = 64;
std::string log_file = "";

void parse_args(int argc, char **argv) {
    const struct option long_options[] = {
        {"payload", required_argument, nullptr, 'p'},
        {"sample",  required_argument, nullptr, 's'},
        {"frequency", required_argument, nullptr, 'f'},
        {"log", 0, nullptr, 'l'},
        {nullptr, 0, nullptr, 0}
    };

    int opt;
    while ((opt = getopt_long(argc, argv, "p:s:f:l:", long_options, nullptr)) != -1) {
        switch (opt) {
            case 'p':
                payload_size = std::atoi(optarg);
                break;
            case 's':
                total_samples = std::atoi(optarg);
                break;
            case 'f':
                frequency_hz = std::atoi(optarg);
                break;
            case 'l':
                log_file = optarg;
                break;
            default:
                std::cerr << "Usage: " << argv[0]
                          << " [-p payload_size] [-s total_samples] [-f frequency_hz] [-l log_file]\n";
                exit(1);
        }
    }

    if (payload_size == 0) payload_size = 64;
    if (total_samples == 0) total_samples = 100;
    if (frequency_hz == 0) frequency_hz = 10;
}

int main(int argc, char **argv) {
    parse_args(argc, argv);

    std::cout << "Freq: " << frequency_hz << " Hz, Payload: " << payload_size
              << " bytes, Samples: " << total_samples << std::endl;

    rclcpp::init(argc, argv);
    auto node = std::make_shared<PingNode>(frequency_hz, total_samples, payload_size, log_file);
    rclcpp::spin(node);  // Will shutdown automatically after statistics printed
    return 0;
}
