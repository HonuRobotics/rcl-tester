#include <chrono>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <iomanip>
#include <string>
#include <thread>
#include <vector>
#include <mutex>
#include <atomic>

#include "rcl/rcl.h"
#include "rcutils/cmdline_parser.h"
#include "rcutils/logging_macros.h"
#include "rcutils/time.h"
#include "rosidl_runtime_c/message_type_support_struct.h"
#include "std_msgs/msg/u_int8_multi_array.h"

void print_help(const char *program) {
    std::cout
        << "Usage: " << program
        << " [--mode pub|sub|parallel_pub] [--topic1 <name>] [--topic2 <name>] [--duration <sec>] [--rate1 <Hz>] [--rate2 <Hz>] [--payload1 <bytes>] [--payload2 <bytes>] [--help]\n";
}

bool parse_args(int argc, char *argv[], std::string &mode, std::string &topic1_name, std::string &topic2_name, 
                double &duration, double &rate1, double &rate2, std::size_t &payload1, std::size_t &payload2) {
    mode = "sub";
    topic1_name = "topic_a";
    topic2_name = "topic_b";
    duration = 3.0;
    rate1 = 1.0;
    rate2 = 2.0;
    payload1 = 20;
    payload2 = 40;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--help") {
            print_help(argv[0]);
            return false;
        } else if (arg == "--mode" && i + 1 < argc) {
            mode = argv[++i];
        } else if (arg == "--topic1" && i + 1 < argc) {
            topic1_name = argv[++i];
        } else if (arg == "--topic2" && i + 1 < argc) {
            topic2_name = argv[++i];
        } else if (arg == "--duration" && i + 1 < argc) {
            duration = std::stod(argv[++i]);
        } else if (arg == "--rate1" && i + 1 < argc) {
            rate1 = std::stod(argv[++i]);
        } else if (arg == "--rate2" && i + 1 < argc) {
            rate2 = std::stod(argv[++i]);
        } else if (arg == "--payload1" && i + 1 < argc) {
            payload1 = static_cast<std::size_t>(std::stoul(argv[++i]));
        } else if (arg == "--payload2" && i + 1 < argc) {
            payload2 = static_cast<std::size_t>(std::stoul(argv[++i]));
        } else {
            std::cerr << "Unknown arg: " << arg << "\n";
            print_help(argv[0]);
            return false;
        }
    }

    if (mode != "pub" && mode != "sub" && mode != "parallel_pub") {
        std::cerr << "Invalid --mode\n";
        return false;
    }
    return true;
}

void run_dual_publisher(rcl_node_t *node, const std::string &topic1, const std::string &topic2, 
                        double duration, double rate1, double rate2, size_t payload1, size_t payload2) {
    rcl_publisher_t publisher1 = rcl_get_zero_initialized_publisher();
    rcl_publisher_t publisher2 = rcl_get_zero_initialized_publisher();
    const rosidl_message_type_support_t *ts = ROSIDL_GET_MSG_TYPE_SUPPORT(std_msgs, msg, UInt8MultiArray);

    rcl_publisher_options_t pub_opts = rcl_publisher_get_default_options();
    
    rcl_ret_t rc1 = rcl_publisher_init(&publisher1, node, ts, topic1.c_str(), &pub_opts);
    if (rc1 != RCL_RET_OK) {
        RCUTILS_LOG_ERROR("Failed to init publisher1: %s", rcutils_get_error_string().str);
        return;
    }
    
    rcl_ret_t rc2 = rcl_publisher_init(&publisher2, node, ts, topic2.c_str(), &pub_opts);
    if (rc2 != RCL_RET_OK) {
        RCUTILS_LOG_ERROR("Failed to init publisher2: %s", rcutils_get_error_string().str);
        rcl_publisher_fini(&publisher1, node);
        return;
    }

    std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
    std::chrono::steady_clock::time_point next_pub1 = start;
    std::chrono::steady_clock::time_point next_pub2 = start;
    
    double interval1_ms = 1000.0 / rate1;
    double interval2_ms = 1000.0 / rate2;
    
    size_t count1 = 0, count2 = 0;
    uint32_t msg_id1 = 0, msg_id2 = 0;

    while (true) {
        auto now = std::chrono::steady_clock::now();
        double elapsed = std::chrono::duration<double>(now - start).count();
        if (duration > 0.0 && elapsed >= duration) break;

        bool should_pub1 = now >= next_pub1;
        bool should_pub2 = now >= next_pub2;

        if (should_pub1) {
            std_msgs__msg__UInt8MultiArray msg;
            std_msgs__msg__UInt8MultiArray__init(&msg);
            msg.data.size = payload1;
            msg.data.capacity = payload1;
            msg.data.data = static_cast<uint8_t *>(malloc(payload1));
            memset(msg.data.data, 0xA1, payload1);
            memcpy(msg.data.data, &msg_id1, sizeof(uint32_t));

            if (rcl_publish(&publisher1, &msg, nullptr) == RCL_RET_OK) {
                RCUTILS_LOG_INFO("Published message %d to %s (%zu bytes)", msg_id1, topic1.c_str(), payload1);
                count1++;
                msg_id1++;
            } else {
                RCUTILS_LOG_ERROR("rcl_publish to %s: %s", topic1.c_str(), rcutils_get_error_string().str);
            }

            std_msgs__msg__UInt8MultiArray__fini(&msg);
            next_pub1 = now + std::chrono::milliseconds((int)interval1_ms);
        }

        if (should_pub2) {
            std_msgs__msg__UInt8MultiArray msg;
            std_msgs__msg__UInt8MultiArray__init(&msg);
            msg.data.size = payload2;
            msg.data.capacity = payload2;
            msg.data.data = static_cast<uint8_t *>(malloc(payload2));
            memset(msg.data.data, 0xB2, payload2);
            memcpy(msg.data.data, &msg_id2, sizeof(uint32_t));

            if (rcl_publish(&publisher2, &msg, nullptr) == RCL_RET_OK) {
                RCUTILS_LOG_INFO("Published message %d to %s (%zu bytes)", msg_id2, topic2.c_str(), payload2);
                count2++;
                msg_id2++;
            } else {
                RCUTILS_LOG_ERROR("rcl_publish to %s: %s", topic2.c_str(), rcutils_get_error_string().str);
            }

            std_msgs__msg__UInt8MultiArray__fini(&msg);
            next_pub2 = now + std::chrono::milliseconds((int)interval2_ms);
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }

    RCUTILS_LOG_INFO("Published %zu messages to %s (%.1f Hz, %zu bytes) and %zu messages to %s (%.1f Hz, %zu bytes)", 
                     count1, topic1.c_str(), rate1, payload1, count2, topic2.c_str(), rate2, payload2);
    
    if (rcl_publisher_fini(&publisher1, node) != RCL_RET_OK) {
        RCUTILS_LOG_ERROR("rcl_publisher_fini publisher1: %s", rcutils_get_error_string().str);
    }
    if (rcl_publisher_fini(&publisher2, node) != RCL_RET_OK) {
        RCUTILS_LOG_ERROR("rcl_publisher_fini publisher2: %s", rcutils_get_error_string().str);
    }
}

void publisher_thread(rcl_node_t *node, const std::string &topic_name, double duration, double rate, 
                     size_t payload, uint8_t fill_byte, std::atomic<bool> &should_stop) {
    rcl_publisher_t publisher = rcl_get_zero_initialized_publisher();
    const rosidl_message_type_support_t *ts = ROSIDL_GET_MSG_TYPE_SUPPORT(std_msgs, msg, UInt8MultiArray);
    rcl_publisher_options_t pub_opts = rcl_publisher_get_default_options();
    
    rcl_ret_t rc = rcl_publisher_init(&publisher, node, ts, topic_name.c_str(), &pub_opts);
    if (rc != RCL_RET_OK) {
        RCUTILS_LOG_ERROR("Failed to init publisher for %s: %s", topic_name.c_str(), rcutils_get_error_string().str);
        return;
    }

    auto start = std::chrono::steady_clock::now();
    double interval_ms = 1000.0 / rate;
    auto next_pub = start;
    uint32_t msg_id = 0;
    size_t count = 0;

    while (!should_stop.load()) {
        auto now = std::chrono::steady_clock::now();
        double elapsed = std::chrono::duration<double>(now - start).count();
        if (duration > 0.0 && elapsed >= duration) break;

        if (now >= next_pub) {
            std_msgs__msg__UInt8MultiArray msg;
            std_msgs__msg__UInt8MultiArray__init(&msg);
            msg.data.size = payload;
            msg.data.capacity = payload;
            msg.data.data = static_cast<uint8_t *>(malloc(payload));
            memset(msg.data.data, fill_byte, payload);
            memcpy(msg.data.data, &msg_id, sizeof(uint32_t));

            if (rcl_publish(&publisher, &msg, nullptr) == RCL_RET_OK) {
                RCUTILS_LOG_INFO("Published message %d to %s (%zu bytes)", msg_id, topic_name.c_str(), payload);
                count++;
                msg_id++;
            } else {
                RCUTILS_LOG_ERROR("rcl_publish to %s: %s", topic_name.c_str(), rcutils_get_error_string().str);
            }

            std_msgs__msg__UInt8MultiArray__fini(&msg);
            next_pub = now + std::chrono::milliseconds((int)interval_ms);
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }

    RCUTILS_LOG_INFO("Thread for %s published %zu messages (%.1f Hz, %zu bytes)", 
                     topic_name.c_str(), count, rate, payload);
    
    if (rcl_publisher_fini(&publisher, node) != RCL_RET_OK) {
        RCUTILS_LOG_ERROR("rcl_publisher_fini for %s: %s", topic_name.c_str(), rcutils_get_error_string().str);
    }
}

void run_parallel_publisher(rcl_node_t *node, const std::string &topic1, const std::string &topic2, 
                           double duration, double rate1, double rate2, size_t payload1, size_t payload2) {
    std::atomic<bool> should_stop(false);
    
    std::thread thread1(publisher_thread, node, std::ref(topic1), duration, rate1, payload1, 0xA1, std::ref(should_stop));
    std::thread thread2(publisher_thread, node, std::ref(topic2), duration, rate2, payload2, 0xB2, std::ref(should_stop));
    
    if (duration > 0.0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(static_cast<int>(duration * 1000)));
    } else {
        thread1.join();
        thread2.join();
        return;
    }
    
    should_stop.store(true);
    thread1.join();
    thread2.join();
}

void run_dual_subscriber(rcl_node_t *node, const std::string &topic1, const std::string &topic2, double duration) {
    rcl_subscription_t subscription1 = rcl_get_zero_initialized_subscription();
    rcl_subscription_t subscription2 = rcl_get_zero_initialized_subscription();
    const rosidl_message_type_support_t *ts = ROSIDL_GET_MSG_TYPE_SUPPORT(std_msgs, msg, UInt8MultiArray);
    rcl_subscription_options_t sub_opts = rcl_subscription_get_default_options();

    rcl_ret_t rc1 = rcl_subscription_init(&subscription1, node, ts, topic1.c_str(), &sub_opts);
    if (rc1 != RCL_RET_OK) {
        RCUTILS_LOG_ERROR("Failed to init subscription1: %s", rcutils_get_error_string().str);
        return;
    }

    rcl_ret_t rc2 = rcl_subscription_init(&subscription2, node, ts, topic2.c_str(), &sub_opts);
    if (rc2 != RCL_RET_OK) {
        RCUTILS_LOG_ERROR("Failed to init subscription2: %s", rcutils_get_error_string().str);
        rcl_subscription_fini(&subscription1, node);
        return;
    }

    rcl_wait_set_t wait_set = rcl_get_zero_initialized_wait_set();
    if (rcl_wait_set_init(&wait_set, 2, 0, 0, 0, 0, 0, node->context, rcl_get_default_allocator()) != RCL_RET_OK) {
        RCUTILS_LOG_ERROR("rcl_wait_set_init: %s", rcutils_get_error_string().str);
        rcl_subscription_fini(&subscription1, node);
        rcl_subscription_fini(&subscription2, node);
        return;
    }

    auto start = std::chrono::steady_clock::now();
    auto last_rate_display = start;
    uint32_t count1 = 0, count2 = 0;
    uint32_t count1_last_second = 0, count2_last_second = 0;

    while (1) {
        auto now = std::chrono::steady_clock::now();
        if (duration > 0.0) {
            double elapsed = std::chrono::duration<double>(now - start).count();
            if (elapsed >= duration) break;
        }

        auto time_since_last_display = std::chrono::duration<double>(now - last_rate_display).count();
        if (time_since_last_display >= 1.0) {
            double rate1 = (count1 - count1_last_second) / time_since_last_display;
            double rate2 = (count2 - count2_last_second) / time_since_last_display;
            std::cout << topic1 << ": " << std::fixed << std::setprecision(1) << rate1 << " Hz, " 
                      << topic2 << ": " << rate2 << " Hz" << std::endl;
            count1_last_second = count1;
            count2_last_second = count2;
            last_rate_display = now;
        }

        rcl_ret_t rc = rcl_wait_set_clear(&wait_set);
        if (rcl_wait_set_add_subscription(&wait_set, &subscription1, nullptr) != RCL_RET_OK) {
            RCUTILS_LOG_ERROR("rcl_wait_set_add_subscription1: %s", rcutils_get_error_string().str);
            break;
        }
        if (rcl_wait_set_add_subscription(&wait_set, &subscription2, nullptr) != RCL_RET_OK) {
            RCUTILS_LOG_ERROR("rcl_wait_set_add_subscription2: %s", rcutils_get_error_string().str);
            break;
        }

        rc = rcl_wait(&wait_set, RCL_MS_TO_NS(100));
        if (rc == RCL_RET_TIMEOUT) continue;

        if (wait_set.subscriptions[0] == &subscription1) {
            std_msgs__msg__UInt8MultiArray msg;
            std_msgs__msg__UInt8MultiArray__init(&msg);
            rc = rcl_take(&subscription1, &msg, nullptr, nullptr);
            if (rc == RCL_RET_OK) {
                count1++;
            }
            std_msgs__msg__UInt8MultiArray__fini(&msg);
        }

        if (wait_set.subscriptions[1] == &subscription2) {
            std_msgs__msg__UInt8MultiArray msg;
            std_msgs__msg__UInt8MultiArray__init(&msg);
            rc = rcl_take(&subscription2, &msg, nullptr, nullptr);
            if (rc == RCL_RET_OK) {
                count2++;
            }
            std_msgs__msg__UInt8MultiArray__fini(&msg);
        }
    }

    RCUTILS_LOG_INFO("Received %d messages from %s and %d messages from %s", 
                     count1, topic1.c_str(), count2, topic2.c_str());

    if (rcl_wait_set_fini(&wait_set) != RCL_RET_OK) {
        RCUTILS_LOG_ERROR("rcl_wait_set_fini: %s", rcutils_get_error_string().str);
    }
    if (rcl_subscription_fini(&subscription1, node) != RCL_RET_OK) {
        RCUTILS_LOG_ERROR("rcl_subscription_fini subscription1: %s", rcutils_get_error_string().str);
    }
    if (rcl_subscription_fini(&subscription2, node) != RCL_RET_OK) {
        RCUTILS_LOG_ERROR("rcl_subscription_fini subscription2: %s", rcutils_get_error_string().str);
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
    rc = rcl_node_init(&node, "dual_pubsub_rcl_node", "", &context, &node_opts);

    std::string mode, topic1, topic2;
    double duration, rate1, rate2;
    size_t payload1, payload2;
    if (!parse_args(argc, argv, mode, topic1, topic2, duration, rate1, rate2, payload1, payload2)) {
        if (rcl_shutdown(&context) != RCL_RET_OK) {
            RCUTILS_LOG_ERROR("rcl_shutdown: %s", rcutils_get_error_string().str);
            return -1;
        }
        return 1;
    }

    if (mode == "pub") {
        run_dual_publisher(&node, topic1, topic2, duration, rate1, rate2, payload1, payload2);
    } else if (mode == "parallel_pub") {
        run_parallel_publisher(&node, topic1, topic2, duration, rate1, rate2, payload1, payload2);
    } else {
        run_dual_subscriber(&node, topic1, topic2, duration);
    }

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