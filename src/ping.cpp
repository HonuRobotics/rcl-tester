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
#include <vector>

rcl_publisher_t pub;
rcl_subscription_t sub;
rcl_node_t node;
rcl_context_t context;
bool finished = false;

// Arguments
int frequency_hz = 10;
size_t total_samples = 100;
size_t payload_size = 64;

uint64_t now_ns() {
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ULL + ts.tv_nsec;
}

// At the top
std::vector<uint64_t> rtts;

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
    printf("p50 : %lu\n", get_percentile(rtts, 0.50));
    printf("p95 : %lu\n", get_percentile(rtts, 0.95));
    printf("Max : %lu\n", rtts.back());
}

void *ping_receive_thread(void *arg) {
    std_msgs__msg__UInt8MultiArray msg;
    std_msgs__msg__UInt8MultiArray__init(&msg);

    while (rtts.size() < total_samples) {
        rcl_wait_set_t wait_set = rcl_get_zero_initialized_wait_set();
        rcl_wait_set_init(&wait_set, 1, 0, 0, 0, 0, 0, &context, rcutils_get_default_allocator());

        rcl_wait_set_clear(&wait_set);
        rcl_wait_set_add_subscription(&wait_set, &sub, NULL);
        if (rcl_wait(&wait_set, RCL_MS_TO_NS(1000)) == RCL_RET_OK) {
            if (rcl_take(&sub, &msg, NULL, NULL) == RCL_RET_OK) {
                uint64_t now = now_ns(), sent;
                memcpy(&sent, msg.data.data, sizeof(uint64_t));
                uint64_t rtt = now - sent;
                rtts.push_back(rtt);
                // printf("RTT: %lu ns\n", rtt);
            }
        }

        rcl_wait_set_fini(&wait_set);
    }

    std_msgs__msg__UInt8MultiArray__fini(&msg);

    print_statistics();  // show stats after enough samples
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

        rcl_publish(&pub, &msg, NULL);

        std_msgs__msg__UInt8MultiArray__fini(&msg);

        usleep(1000000 / frequency_hz);  // Sleep based on rate
    }

    return NULL;
}

int main(int argc, char **argv) {
    const struct option long_options[] = {{"payload", required_argument, nullptr, 'p'},
                                          {"sample", required_argument, nullptr, 's'},
                                          {"frequency", required_argument, nullptr, 'f'},
                                          {nullptr, 0, nullptr, 0}};

    int opt;
    while ((opt = getopt_long(argc, argv, "p:s:f:", long_options, nullptr)) != -1) {
        switch (opt) {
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
            default:
                std::cerr << "Usage: " << argv[0] << " [-p payload_size] [-s total_samples] [-f frequency_hz]\n";
                return 1;
        }
    }

    std::cout << "Freq: " << frequency_hz << " Hz, Payload: " << payload_size << " bytes, Samples: " << total_samples
              << std::endl;

    context = rcl_get_zero_initialized_context();
    rcl_init_options_t opts = rcl_get_zero_initialized_init_options();
    rcl_init_options_init(&opts, rcutils_get_default_allocator());
    rcl_init(argc, argv, &opts, &context);

    node = rcl_get_zero_initialized_node();
    rcl_node_options_t node_opts = rcl_node_get_default_options();
    rcl_node_init(&node, "ping_node", "", &context, &node_opts);

    const rosidl_message_type_support_t *ts = ROSIDL_GET_MSG_TYPE_SUPPORT(std_msgs, msg, UInt8MultiArray);

    pub = rcl_get_zero_initialized_publisher();
    rcl_publisher_options_t pub_ops = rcl_publisher_get_default_options();
    rcl_publisher_init(&pub, &node, ts, "ping", &pub_ops);

    sub = rcl_get_zero_initialized_subscription();
    rcl_subscription_options_t sub_ops = rcl_subscription_get_default_options();
    rcl_subscription_init(&sub, &node, ts, "pong", &sub_ops);

    pthread_t pub_thread, sub_thread;
    pthread_create(&pub_thread, NULL, ping_publish_thread, NULL);
    pthread_create(&sub_thread, NULL, ping_receive_thread, NULL);

    pthread_join(pub_thread, NULL);
    pthread_join(sub_thread, NULL);

    rcl_publisher_fini(&pub, &node);
    rcl_subscription_fini(&sub, &node);
    rcl_node_fini(&node);
    rcl_shutdown(&context);
    return 0;
}
