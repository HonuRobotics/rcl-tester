#include <pthread.h>
#include <rcl/rcl.h>
#include <std_msgs/msg/u_int8_multi_array.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <iostream>

// #define PAYLOAD_SIZE 24

rcl_subscription_t sub;
rcl_publisher_t pub;
rcl_node_t node;
rcl_context_t context;

void *pong_spin(void *arg) {
    std_msgs__msg__UInt8MultiArray msg;
    std_msgs__msg__UInt8MultiArray__init(&msg);
    // msg.data.capacity = PAYLOAD_SIZE;
    // msg.data.size = PAYLOAD_SIZE;
    // msg.data.data = (uint8_t*)malloc(PAYLOAD_SIZE);

    while (1) {
        rcl_wait_set_t wait_set = rcl_get_zero_initialized_wait_set();
        rcl_wait_set_init(&wait_set, 1, 0, 0, 0, 0, 0, &context, rcutils_get_default_allocator());

        rcl_wait_set_clear(&wait_set);
        rcl_wait_set_add_subscription(&wait_set, &sub, NULL);
        if (rcl_wait(&wait_set, RCL_MS_TO_NS(1000)) == RCL_RET_OK) {
            if (rcl_take(&sub, &msg, NULL, NULL) == RCL_RET_OK) {
                rcl_publish(&pub, &msg, NULL);
            }
        }

        rcl_wait_set_fini(&wait_set);
    }

    std_msgs__msg__UInt8MultiArray__fini(&msg);
    return NULL;
}

int main() {
    rcl_ret_t rc;

    context = rcl_get_zero_initialized_context();
    rcl_init_options_t init_options = rcl_get_zero_initialized_init_options();
    rcl_init_options_init(&init_options, rcutils_get_default_allocator());
    rcl_init(0, NULL, &init_options, &context);

    node = rcl_get_zero_initialized_node();
    rcl_node_options_t node_opts = rcl_node_get_default_options();
    rcl_node_init(&node, "pong_node", "", &context, &node_opts);

    const rosidl_message_type_support_t *ts = ROSIDL_GET_MSG_TYPE_SUPPORT(std_msgs, msg, UInt8MultiArray);

    sub = rcl_get_zero_initialized_subscription();
    rcl_subscription_options_t sub_ops = rcl_subscription_get_default_options();
    rcl_subscription_init(&sub, &node, ts, "ping", &sub_ops);

    pub = rcl_get_zero_initialized_publisher();
    rcl_publisher_options_t pub_ops = rcl_publisher_get_default_options();
    rcl_publisher_init(&pub, &node, ts, "pong", &pub_ops);

    std::cout << "Pong begin looping..." << std::endl;
    pthread_t thread;
    pthread_create(&thread, NULL, pong_spin, NULL);
    pthread_join(thread, NULL);

    rcl_publisher_fini(&pub, &node);
    rcl_subscription_fini(&sub, &node);
    rcl_node_fini(&node);
    rcl_shutdown(&context);
    return 0;
}
