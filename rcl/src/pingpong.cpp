#include <getopt.h>
#include <pthread.h>
#include <rcl/rcl.h>
#include <std_msgs/msg/u_int8_multi_array.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include <algorithm>
#include <iostream>
#include <string>
#include <vector>

void print_help(const char *program) {
    std::cout
        << "Usage: " << program
        << " [--mode ping|pong] [--payload <bytes>] [--sample <count>] [--frequency <Hz>] [--help]\n";
}

bool parse_args(int argc, char *argv[], std::string &mode, size_t &payload_size, size_t &total_samples, int &frequency_hz) {
    mode = "ping";
    payload_size = 64;
    total_samples = 100;
    frequency_hz = 10;

    const struct option long_options[] = {{"mode", required_argument, nullptr, 'm'},
                                          {"payload", required_argument, nullptr, 'p'},
                                          {"sample", required_argument, nullptr, 's'},
                                          {"frequency", required_argument, nullptr, 'f'},
                                          {"help", no_argument, nullptr, 'h'},
                                          {nullptr, 0, nullptr, 0}};

    int opt;
    while ((opt = getopt_long(argc, argv, "m:p:s:f:h", long_options, nullptr)) != -1) {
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

uint64_t now_ns() {
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ULL + ts.tv_nsec;
}

// Global variables for ping mode
std::vector<uint64_t> rtts;
bool finished = false;
rcl_publisher_t pub;
rcl_subscription_t sub;
rcl_node_t node;
rcl_context_t context;
size_t payload_size = 64;
int frequency_hz = 10;
size_t total_samples = 100;

void print_statistics() {
    if (rtts.empty()) return;
    std::sort(rtts.begin(), rtts.end());
    auto get_percentile = [](const std::vector<uint64_t> &data, double p) {
        size_t idx = (size_t)(p * data.size());
        if (idx >= data.size()) idx = data.size() - 1;
        return data[idx];
    };

    printf("\nRTT stats (nanoseconds):\n");
    printf("Min : %lu\n", rtts.front());
    printf("p05 : %lu\n", get_percentile(rtts, 0.05));
    printf("p25 : %lu\n", get_percentile(rtts, 0.25));
    printf("p50 : %lu\n", get_percentile(rtts, 0.50));
    printf("p75 : %lu\n", get_percentile(rtts, 0.75));
    printf("p95 : %lu\n", get_percentile(rtts, 0.95));
    printf("Max : %lu\n", rtts.back());
}

void *ping_receive_thread(void *arg) {
    std_msgs__msg__UInt8MultiArray msg;
    std_msgs__msg__UInt8MultiArray__init(&msg);

    while (rtts.size() < total_samples) {
        rcl_wait_set_t wait_set = rcl_get_zero_initialized_wait_set();
        if (rcl_wait_set_init(&wait_set, 1, 0, 0, 0, 0, 0, &context, rcutils_get_default_allocator()) != RCL_RET_OK) {
            continue;
        }

        if (rcl_wait_set_clear(&wait_set) != RCL_RET_OK) {
            if (rcl_wait_set_fini(&wait_set) != RCL_RET_OK) {
                fprintf(stderr, "Failed to finalize wait set\n");
            }
            continue;
        }
        if (rcl_wait_set_add_subscription(&wait_set, &sub, NULL) != RCL_RET_OK) {
            if (rcl_wait_set_fini(&wait_set) != RCL_RET_OK) {
                fprintf(stderr, "Failed to finalize wait set\n");
            }
            continue;
        }
        if (rcl_wait(&wait_set, RCL_MS_TO_NS(1000)) == RCL_RET_OK) {
            if (rcl_take(&sub, &msg, NULL, NULL) == RCL_RET_OK) {
                uint64_t now = now_ns(), sent;
                memcpy(&sent, msg.data.data, sizeof(uint64_t));
                uint64_t rtt = now - sent;
                rtts.push_back(rtt);
            }
        }

        if (rcl_wait_set_fini(&wait_set) != RCL_RET_OK) {
            fprintf(stderr, "Failed to finalize wait set\n");
        }
    }

    std_msgs__msg__UInt8MultiArray__fini(&msg);
    print_statistics();
    finished = true;
    return NULL;
}

void *ping_publish_thread(void *arg) {
    while (!finished) {
        std_msgs__msg__UInt8MultiArray msg;
        std_msgs__msg__UInt8MultiArray__init(&msg);
        msg.data.capacity = payload_size;
        msg.data.size = payload_size;
        msg.data.data = static_cast<uint8_t *>(malloc(payload_size));

        uint64_t t = now_ns();
        memcpy(msg.data.data, &t, sizeof(uint64_t));
        memset(msg.data.data + 8, 0xAA, payload_size - 8);

        if (rcl_publish(&pub, &msg, NULL) != RCL_RET_OK) {
            fprintf(stderr, "Failed to publish message\n");
        }

        std_msgs__msg__UInt8MultiArray__fini(&msg);

        usleep(1000000 / frequency_hz);
    }

    return NULL;
}

void run_ping() {
    const rosidl_message_type_support_t *ts = ROSIDL_GET_MSG_TYPE_SUPPORT(std_msgs, msg, UInt8MultiArray);

    pub = rcl_get_zero_initialized_publisher();
    rcl_publisher_options_t pub_ops = rcl_publisher_get_default_options();
    if (rcl_publisher_init(&pub, &node, ts, "ping", &pub_ops) != RCL_RET_OK) {
        fprintf(stderr, "Failed to initialize publisher\n");
        return;
    }

    sub = rcl_get_zero_initialized_subscription();
    rcl_subscription_options_t sub_ops = rcl_subscription_get_default_options();
    if (rcl_subscription_init(&sub, &node, ts, "pong", &sub_ops) != RCL_RET_OK) {
        fprintf(stderr, "Failed to initialize subscription\n");
        if (rcl_publisher_fini(&pub, &node) != RCL_RET_OK) {
            fprintf(stderr, "Failed to finalize publisher during cleanup\n");
        }
        return;
    }

    std::cout << "Freq: " << frequency_hz << " Hz, Payload: " << payload_size
              << " bytes, Samples: " << total_samples << std::endl;

    pthread_t pub_thread, sub_thread;
    pthread_create(&pub_thread, NULL, ping_publish_thread, NULL);
    pthread_create(&sub_thread, NULL, ping_receive_thread, NULL);

    pthread_join(pub_thread, NULL);
    pthread_join(sub_thread, NULL);

    if (rcl_publisher_fini(&pub, &node) != RCL_RET_OK) {
        fprintf(stderr, "Failed to finalize publisher\n");
    }
    if (rcl_subscription_fini(&sub, &node) != RCL_RET_OK) {
        fprintf(stderr, "Failed to finalize subscription\n");
    }
}

void *pong_spin(void *arg) {
    std_msgs__msg__UInt8MultiArray msg;
    std_msgs__msg__UInt8MultiArray__init(&msg);

    uint64_t message_count = 0;
    uint64_t last_print_time = now_ns();
    uint64_t last_timestamp = 0;
    size_t last_payload_size = 0;

    while (1) {
        rcl_wait_set_t wait_set = rcl_get_zero_initialized_wait_set();
        if (rcl_wait_set_init(&wait_set, 1, 0, 0, 0, 0, 0, &context, rcutils_get_default_allocator()) != RCL_RET_OK) {
            continue;
        }

        if (rcl_wait_set_clear(&wait_set) != RCL_RET_OK) {
            if (rcl_wait_set_fini(&wait_set) != RCL_RET_OK) {
                fprintf(stderr, "Failed to finalize wait set\n");
            }
            continue;
        }
        if (rcl_wait_set_add_subscription(&wait_set, &sub, NULL) != RCL_RET_OK) {
            if (rcl_wait_set_fini(&wait_set) != RCL_RET_OK) {
                fprintf(stderr, "Failed to finalize wait set\n");
            }
            continue;
        }
        if (rcl_wait(&wait_set, RCL_MS_TO_NS(100)) == RCL_RET_OK) {
            if (rcl_take(&sub, &msg, NULL, NULL) == RCL_RET_OK) {
                message_count++;

                // Extract timestamp from message data
                memcpy(&last_timestamp, msg.data.data, sizeof(uint64_t));
                last_payload_size = msg.data.size;

                if (rcl_publish(&pub, &msg, NULL) != RCL_RET_OK) {
                    fprintf(stderr, "Failed to publish pong message\n");
                }
            }
        }

        // Print status periodically
        uint64_t current_time = now_ns();
        if (current_time - last_print_time >= 2000000000ULL) { // 2 seconds in nanoseconds
            printf("Pong status: received %lu messages (last payload: %zu bytes, last timestamp: %lu ns)\n",
                   message_count, last_payload_size, last_timestamp);
            last_print_time = current_time;
        }

        if (rcl_wait_set_fini(&wait_set) != RCL_RET_OK) {
            fprintf(stderr, "Failed to finalize wait set\n");
        }
    }

    std_msgs__msg__UInt8MultiArray__fini(&msg);
    return NULL;
}

void run_pong() {
    const rosidl_message_type_support_t *ts = ROSIDL_GET_MSG_TYPE_SUPPORT(std_msgs, msg, UInt8MultiArray);

    sub = rcl_get_zero_initialized_subscription();
    rcl_subscription_options_t sub_ops = rcl_subscription_get_default_options();
    if (rcl_subscription_init(&sub, &node, ts, "ping", &sub_ops) != RCL_RET_OK) {
        fprintf(stderr, "Failed to initialize subscription\n");
        return;
    }

    pub = rcl_get_zero_initialized_publisher();
    rcl_publisher_options_t pub_ops = rcl_publisher_get_default_options();
    if (rcl_publisher_init(&pub, &node, ts, "pong", &pub_ops) != RCL_RET_OK) {
        fprintf(stderr, "Failed to initialize publisher\n");
        if (rcl_subscription_fini(&sub, &node) != RCL_RET_OK) {
            fprintf(stderr, "Failed to finalize subscription during cleanup\n");
        }
        return;
    }

    std::cout << "Pong begin looping..." << std::endl;

    pthread_t thread;
    pthread_create(&thread, NULL, pong_spin, NULL);
    pthread_join(thread, NULL);

    if (rcl_publisher_fini(&pub, &node) != RCL_RET_OK) {
        fprintf(stderr, "Failed to finalize publisher\n");
    }
    if (rcl_subscription_fini(&sub, &node) != RCL_RET_OK) {
        fprintf(stderr, "Failed to finalize subscription\n");
    }
}

int main(int argc, char *argv[]) {
    std::string mode;
    if (!parse_args(argc, argv, mode, payload_size, total_samples, frequency_hz)) {
        return 1;
    }

    context = rcl_get_zero_initialized_context();
    rcl_init_options_t init_opts = rcl_get_zero_initialized_init_options();
    if (rcl_init_options_init(&init_opts, rcutils_get_default_allocator()) != RCL_RET_OK) {
        fprintf(stderr, "Failed to initialize init options\n");
        return -1;
    }
    if (rcl_init(argc, argv, &init_opts, &context) != RCL_RET_OK) {
        fprintf(stderr, "Failed to initialize RCL\n");
        return -1;
    }

    node = rcl_get_zero_initialized_node();
    rcl_node_options_t node_opts = rcl_node_get_default_options();

    if (mode == "ping") {
        if (rcl_node_init(&node, "ping_node", "", &context, &node_opts) != RCL_RET_OK) {
            fprintf(stderr, "Failed to initialize ping node\n");
            if (rcl_shutdown(&context) != RCL_RET_OK) {
                fprintf(stderr, "Failed to shutdown RCL during cleanup\n");
            }
            return -1;
        }
        run_ping();
    } else {
        if (rcl_node_init(&node, "pong_node", "", &context, &node_opts) != RCL_RET_OK) {
            fprintf(stderr, "Failed to initialize pong node\n");
            if (rcl_shutdown(&context) != RCL_RET_OK) {
                fprintf(stderr, "Failed to shutdown RCL during cleanup\n");
            }
            return -1;
        }
        run_pong();
    }

    if (rcl_node_fini(&node) != RCL_RET_OK) {
        fprintf(stderr, "Failed to finalize node\n");
    }
    if (rcl_shutdown(&context) != RCL_RET_OK) {
        fprintf(stderr, "Failed to shutdown RCL\n");
    }
    return 0;
}
