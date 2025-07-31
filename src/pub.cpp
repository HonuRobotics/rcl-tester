#include <rcl/rcl.h>
#include <rcutils/allocator.h>
#include <std_msgs/msg/u_int8_multi_array.h>

#include <chrono>
#include <cstring>
#include <iostream>
#include <thread>

#define PAYLOAD_SIZE 256

int main() {
    rcl_allocator_t allocator = rcl_get_default_allocator();

    rcl_init_options_t init_options = rcl_get_zero_initialized_init_options();
    rcl_ret_t ret = rcl_init_options_init(&init_options, allocator);
    if (ret != RCL_RET_OK) {
        std::cerr << "Failed to init options: " << rcutils_get_error_string().str << "\n";
        return 1;
    }

    rcl_context_t context = rcl_get_zero_initialized_context();
    ret = rcl_init(0, nullptr, &init_options, &context);
    if (ret != RCL_RET_OK) {
        std::cerr << "Failed to init context: " << rcutils_get_error_string().str << "\n";
        return 1;
    }

    rcl_node_t node = rcl_get_zero_initialized_node();
    rcl_node_options_t node_ops = rcl_node_get_default_options();
    ret = rcl_node_init(&node, "rcl_pub_node", "", &context, &node_ops);
    if (ret != RCL_RET_OK) {
        std::cerr << "Failed to init node: " << rcutils_get_error_string().str << "\n";
        return 1;
    }

    rcl_publisher_t publisher = rcl_get_zero_initialized_publisher();
    const rosidl_message_type_support_t *ts = ROSIDL_GET_MSG_TYPE_SUPPORT(std_msgs, msg, UInt8MultiArray);
    rcl_publisher_options_t pub_ops = rcl_publisher_get_default_options();
    ret = rcl_publisher_init(&publisher, &node, ts, "chatter", &pub_ops);
    if (ret != RCL_RET_OK) {
        std::cerr << "Failed to init publisher: " << rcutils_get_error_string().str << "\n";
        return 1;
    }

    std_msgs__msg__UInt8MultiArray msg;
    std_msgs__msg__UInt8MultiArray__init(&msg);
    msg.data.data = static_cast<uint8_t *>(malloc(PAYLOAD_SIZE));
    msg.data.capacity = PAYLOAD_SIZE;

    for (int i = 0; i < 100000000; ++i) {
        std::string content = "Hello from pub [" + std::to_string(i) + "]";
        size_t len = std::min(content.size(), static_cast<size_t>(PAYLOAD_SIZE));
        memcpy(msg.data.data, content.data(), len);
        msg.data.size = len;

        rcl_ret_t pub_ret = rcl_publish(&publisher, &msg, nullptr);
        if (pub_ret != RCL_RET_OK) {
            std::cerr << "Failed to publish: " << rcutils_get_error_string().str << "\n";
        } else {
            std::cout << "Published [" << i << "]: " << content << "\n";
        }

        std::this_thread::sleep_for(std::chrono::seconds(1));
    }

    free(msg.data.data);
    std_msgs__msg__UInt8MultiArray__fini(&msg);
    rcl_publisher_fini(&publisher, &node);
    rcl_node_fini(&node);
    rcl_shutdown(&context);
    rcl_context_fini(&context);

    return 0;
}
