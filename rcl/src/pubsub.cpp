#include <chrono>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

#include "rcl/rcl.h"
#include "rcutils/cmdline_parser.h"
#include "rcutils/logging_macros.h"
#include "rcutils/time.h"
#include "rosidl_runtime_c/message_type_support_struct.h"
#include "std_msgs/msg/u_int8_multi_array.h"

void print_help(const char *program) {
    std::cout << "Usage: " << program
              << " [--mode pub|sub] [--topic <name>] [--duration <sec>] [--rate <Hz>] [--payload <bytes>] [--help]\n";
}

bool parse_args(int argc, char *argv[], std::string &mode, std::string &topic_name, double &duration, double &rate,
                std::size_t &payload) {
    mode = "sub";
    topic_name = "default_topic";
    duration = 0.0;
    rate = 1.0;
    payload = 64;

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
        } else if (arg == "--payload" && i + 1 < argc) {
            payload = static_cast<std::size_t>(std::stoul(argv[++i]));
        } else {
            std::cerr << "Unknown arg: " << arg << "\n";
            print_help(argv[0]);
            return false;
        }
    }

    if (mode != "pub" && mode != "sub") {
        std::cerr << "Invalid --mode\n";
        return false;
    }
    return true;
}

void run_publisher(rcl_node_t *node, const std::string &topic, double duration, double rate, size_t payload) {
    rcl_publisher_t publisher = rcl_get_zero_initialized_publisher();
    const rosidl_message_type_support_t *ts = ROSIDL_GET_MSG_TYPE_SUPPORT(std_msgs, msg, UInt8MultiArray);

    rcl_publisher_options_t pub_opts = rcl_publisher_get_default_options();
    rcl_ret_t rc = rcl_publisher_init(&publisher, node, ts, topic.c_str(), &pub_opts);
    if (rc != RCL_RET_OK) {
        RCUTILS_LOG_ERROR("Failed to init publisher: %s", rcutils_get_error_string().str);
        return;
    }

    std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
    double interval_ms = 1000.0 / rate;
    size_t count = 0;

    for (uint32_t i = 0;; ++i) {
        auto now = std::chrono::steady_clock::now();
        double elapsed = std::chrono::duration<double>(now - start).count();
        if (duration > 0.0 && elapsed >= duration) break;

        std_msgs__msg__UInt8MultiArray msg;
        std_msgs__msg__UInt8MultiArray__init(&msg);
        msg.data.size = payload;
        msg.data.capacity = payload;
        msg.data.data = static_cast<uint8_t *>(malloc(payload));
        memset(msg.data.data, 0xAB, payload);
        memcpy(msg.data.data, &i, sizeof(uint32_t));

        if (rcl_publish(&publisher, &msg, nullptr) != RCL_RET_OK) {
            RCUTILS_LOG_ERROR("rcl_publish: %s", rcutils_get_error_string().str);
            return;
        }

        std_msgs__msg__UInt8MultiArray__fini(&msg);
        std::this_thread::sleep_for(std::chrono::milliseconds((int)interval_ms));
        count++;
        RCUTILS_LOG_INFO("Published %zu messages", count);
    }

    if (rcl_publisher_fini(&publisher, node) != RCL_RET_OK) {
        RCUTILS_LOG_ERROR("rcl_publisher_fini: %s", rcutils_get_error_string().str);
        return;
    }
}

void run_subscriber(rcl_node_t *node, const std::string &topic, double duration) {
    rcl_subscription_t subscription = rcl_get_zero_initialized_subscription();
    const rosidl_message_type_support_t *ts = ROSIDL_GET_MSG_TYPE_SUPPORT(std_msgs, msg, UInt8MultiArray);
    rcl_subscription_options_t sub_opts = rcl_subscription_get_default_options();

    rcl_ret_t rc = rcl_subscription_init(&subscription, node, ts, topic.c_str(), &sub_opts);
    if (rc != RCL_RET_OK) {
        RCUTILS_LOG_ERROR("Failed to init subscription: %s", rcutils_get_error_string().str);
        return;
    }

    rcl_wait_set_t wait_set = rcl_get_zero_initialized_wait_set();
    if (rcl_wait_set_init(&wait_set, 1, 0, 0, 0, 0, 0, node->context, rcl_get_default_allocator()) != RCL_RET_OK) {
        RCUTILS_LOG_ERROR("rcl_wait_set_init: %s", rcutils_get_error_string().str);
        return;
    }

    auto start = std::chrono::steady_clock::now();

    uint32_t msg_idx = 0;
    uint32_t pre_idx = -1;
    while (1) {
        if (duration > 0.0) {
            double elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
            if (elapsed >= duration) break;
        }

        rc = rcl_wait_set_clear(&wait_set);
        if (rcl_wait_set_add_subscription(&wait_set, &subscription, nullptr) != RCL_RET_OK) {
            RCUTILS_LOG_ERROR("rcl_wait_set_add_subscription: %s", rcutils_get_error_string().str);
            return;
        }

        rc = rcl_wait(&wait_set, RCL_MS_TO_NS(100));
        if (rc == RCL_RET_TIMEOUT) continue;

        std_msgs__msg__UInt8MultiArray msg;
        std_msgs__msg__UInt8MultiArray__init(&msg);
        rc = rcl_take(&subscription, &msg, nullptr, nullptr);
        if (rc == RCL_RET_OK) {
            memcpy(&msg_idx, msg.data.data, sizeof(uint32_t));
            RCUTILS_LOG_INFO("Received (%d)-th msg of %zu bytes", msg_idx, msg.data.size);
            if (msg_idx - pre_idx != 1) {
                RCUTILS_LOG_ERROR("Message lost");
            }
            pre_idx = msg_idx;
        }
        std_msgs__msg__UInt8MultiArray__fini(&msg);
    }

    RCUTILS_LOG_INFO("Finished subscriber loop");
    if (rcl_wait_set_fini(&wait_set) != RCL_RET_OK) {
        RCUTILS_LOG_ERROR("rcl_wait_set_fini: %s", rcutils_get_error_string().str);
        return;
    }
    if (rcl_subscription_fini(&subscription, node) != RCL_RET_OK) {
        RCUTILS_LOG_ERROR("rcl_subscription_fini: %s", rcutils_get_error_string().str);
        return;
    }
}

int main(int argc, char *argv[]) {
    rcl_ret_t rc;
    rcl_context_t context = rcl_get_zero_initialized_context();
    rcl_init_options_t init_opts = rcl_get_zero_initialized_init_options();
    rc = rcl_init_options_init(&init_opts, rcl_get_default_allocator());
    rc = rcl_init(argc, argv, &init_opts, &context);

    rcl_node_t node = rcl_get_zero_initialized_node();
    rcl_node_options_t node_opts = rcl_node_get_default_options();
    rc = rcl_node_init(&node, "pubsub_rcl_node", "", &context, &node_opts);

    std::string mode, topic;
    double duration, rate;
    size_t payload;
    if (!parse_args(argc, argv, mode, topic, duration, rate, payload)) {
        if (rcl_shutdown(&context) != RCL_RET_OK) {
            RCUTILS_LOG_ERROR("rcl_shutdown: %s", rcutils_get_error_string().str);
            return -1;
        }
        return 1;
    }

    if (mode == "pub") {
        run_publisher(&node, topic, duration, rate, payload);
    } else {
        run_subscriber(&node, topic, duration);
    }

    ;
    if (rcl_node_fini(&node) != RCL_RET_OK) {
        RCUTILS_LOG_ERROR("rcl_node_fini: %s", rcutils_get_error_string().str);
        return -1;
    }

    if (rcl_shutdown(&context) != RCL_RET_OK) {
        RCUTILS_LOG_ERROR("rcl_shutdown: %s", rcutils_get_error_string().str);
        return -1;
    }
    return 0;
}
