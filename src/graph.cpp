#include <stdio.h>
#include <unistd.h>
#include <rcl/rcl.h>
#include <rcl/node.h>
#include <rcl/publisher.h>
#include <rcl/graph.h>
#include <rcl/error_handling.h>
#include <std_msgs/msg/string.h>
#include <rcl/types.h>
#include <rcutils/time.h>
#include <cstring>

int main() {
    rcl_ret_t ret;

    // Init
    rcl_context_t context = rcl_get_zero_initialized_context();
    rcl_init_options_t init_options = rcl_get_zero_initialized_init_options();
    ret = rcl_init_options_init(&init_options, rcl_get_default_allocator());
    ret = rcl_init(0, NULL, &init_options, &context);

    // Create node
    rcl_node_t node = rcl_get_zero_initialized_node();
    rcl_node_options_t node_options = rcl_node_get_default_options();
    ret = rcl_node_init(&node, "topic_list_node", "", &context, &node_options);

    // Create publisher
    rcl_publisher_t publisher = rcl_get_zero_initialized_publisher();
    const rosidl_message_type_support_t * ts = ROSIDL_GET_MSG_TYPE_SUPPORT(std_msgs, msg, String);
    rcl_publisher_options_t pub_options = rcl_publisher_get_default_options();
    ret = rcl_publisher_init(&publisher, &node, ts, "chatter", &pub_options);

    // Create message
    std_msgs__msg__String msg;
    std_msgs__msg__String__init(&msg);
    msg.data.capacity = 10;

    const char * str = "Hello";

    // Loop: publish + list topics
    for (int i = 0; i < 10; ++i) {
        if (i < 3) {
            // msg.data.data = static_cast<char*>(malloc(strlen(str) + 1));
            strcpy(msg.data.data, str);
            msg.data.size = strlen(str);

            // Publish
            ret = rcl_publish(&publisher, &msg, NULL);
            if (ret != RCL_RET_OK) {
                fprintf(stderr, "Failed to publish: %s\n", rcl_get_error_string().str);
            } else {
                printf("Published: %s\n", msg.data.data);
            }
        } else {
            ret = rcl_publisher_fini(&publisher, &node);
            printf("rcl_publisher_fini\n");
        }
        // Call rcl_get_topic_names_and_types
        rcl_names_and_types_t nat = rcl_get_zero_initialized_names_and_types();
        auto allocator = rcl_get_default_allocator();
        ret = rcl_get_topic_names_and_types(&node, &allocator, false, &nat);
        if (ret == RCL_RET_OK) {
            printf("Available topics:\n");
            for (size_t i = 0; i < nat.names.size; ++i) {
                printf("- %s: ", nat.names.data[i]);
                for (size_t j = 0; j < nat.types[i].size; ++j) {
                    printf("%s", nat.types[i].data[j]);
                    if (j + 1 < nat.types[i].size) printf(", ");
                }
                printf("\n");
            }
            ret = rcl_names_and_types_fini(&nat);
        } else {
            fprintf(stderr, "Failed to list topics: %s\n", rcl_get_error_string().str);
        }

        sleep(1);
    }

    // Cleanup
    std_msgs__msg__String__fini(&msg);
    ret = rcl_publisher_fini(&publisher, &node);
    ret = rcl_node_fini(&node);
    ret = rcl_shutdown(&context);
    ret = rcl_context_fini(&context);

    return 0;
}
