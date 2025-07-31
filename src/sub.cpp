#include <rcl/rcl.h>
#include <rcutils/allocator.h>
#include <std_msgs/msg/u_int8_multi_array.h>

#include <chrono>
#include <iostream>
#include <thread>

int main() {
    rcl_allocator_t allocator = rcl_get_default_allocator();

    // Initialize ROS context and node
    rcl_init_options_t init_options = rcl_get_zero_initialized_init_options();
    rcl_init_options_init(&init_options, allocator);

    rcl_context_t context = rcl_get_zero_initialized_context();
    rcl_init(0, nullptr, &init_options, &context);

    rcl_node_t node = rcl_get_zero_initialized_node();
    rcl_node_options_t node_ops = rcl_node_get_default_options();
    rcl_node_init(&node, "rcl_sub_node", "", &context, &node_ops);

    // Initialize subscriber for `UInt8MultiArray`
    rcl_subscription_t subscription = rcl_get_zero_initialized_subscription();
    const rosidl_message_type_support_t* ts = ROSIDL_GET_MSG_TYPE_SUPPORT(std_msgs, msg, UInt8MultiArray);
    rcl_subscription_options_t sub_ops = rcl_subscription_get_default_options();
    rcl_subscription_init(&subscription, &node, ts, "chatter", &sub_ops);

    // Initialize the wait set
    rcl_wait_set_t wait_set = rcl_get_zero_initialized_wait_set();
    rcl_wait_set_init(&wait_set, 1, 0, 0, 0, 0, 0, &context, allocator);

    // Create a message to receive
    std_msgs__msg__UInt8MultiArray msg;
    std_msgs__msg__UInt8MultiArray__init(&msg);

    for (int i = 0; i < 10; ++i) {
        rcl_wait_set_clear(&wait_set);

        // Add subscription to wait set
        rcl_wait_set_add_subscription(&wait_set, &subscription, nullptr);

        // Wait for messages for up to 1 second
        rcl_wait(&wait_set, RCL_MS_TO_NS(1000));

        // If data is available, take it
        if (wait_set.subscriptions[0]) {
            rcl_take(&subscription, &msg, nullptr, nullptr);

            // Print the received message data (printing first few elements)
            std::cout << "Received: ";
            for (size_t j = 0; j < msg.data.size && j < 10; ++j) {
                std::cout << static_cast<int>(msg.data.data[j]) << " ";  // Print first 10 elements
            }
            std::cout << std::endl;
        }
    }

    // Cleanup
    std_msgs__msg__UInt8MultiArray__fini(&msg);
    rcl_subscription_fini(&subscription, &node);
    rcl_node_fini(&node);
    rcl_shutdown(&context);
    rcl_context_fini(&context);

    return 0;
}
