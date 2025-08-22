#include <stdio.h>
#include <unistd.h>
#include <rcl/rcl.h>
#include <rcl/node.h>
#include <rcl/publisher.h>
#include <rcl/subscription.h>
#include <rcl/graph.h>
#include <rcl/error_handling.h>
#include <std_msgs/msg/string.h>
#include <rcl/types.h>
#include <rcutils/time.h>
#include <rmw/rmw.h>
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
    ret = rcl_node_init(&node, "graph_test_node", "", &context, &node_options);

    // Create publisher
    rcl_publisher_t publisher = rcl_get_zero_initialized_publisher();
    const rosidl_message_type_support_t * ts = ROSIDL_GET_MSG_TYPE_SUPPORT(std_msgs, msg, String);
    rcl_publisher_options_t pub_options = rcl_publisher_get_default_options();
    ret = rcl_publisher_init(&publisher, &node, ts, "chatter", &pub_options);

    // Message
    std_msgs__msg__String msg;
    std_msgs__msg__String__init(&msg);
    msg.data.capacity = 100;
    msg.data.data = (char *)malloc(msg.data.capacity);

    const char * str = "Hello ROS 2 Graph!";

    // Loop
    for (int i = 0; i < 5; ++i) {
        // Publish
        strcpy(msg.data.data, str);
        msg.data.size = strlen(str);
        ret = rcl_publish(&publisher, &msg, NULL);
        if (ret == RCL_RET_OK) {
            printf("Published: %s\n", msg.data.data);
        }

        // === 1. Topic list ===
        rcl_names_and_types_t nat = rcl_get_zero_initialized_names_and_types();
        auto allocator = rcl_get_default_allocator();
        ret = rcl_get_topic_names_and_types(&node, &allocator, false, &nat);
        if (ret == RCL_RET_OK) {
            printf("\nAvailable topics:\n");
            for (size_t i = 0; i < nat.names.size; ++i) {
                printf("- %s: ", nat.names.data[i]);
                for (size_t j = 0; j < nat.types[i].size; ++j) {
                    printf("%s", nat.types[i].data[j]);
                    if (j + 1 < nat.types[i].size) printf(", ");
                }
                printf("\n");
            }
            ret = rcl_names_and_types_fini(&nat);
            if (ret != RCL_RET_OK) {
                fprintf(stderr, "Failed to finalize names and types\n");
            }
        } else {
            fprintf(stderr, "Failed to list topics: %s\n", rcl_get_error_string().str);
            rcl_reset_error();
        }

        // === 2. Publisher info for chatter ===
        rcl_topic_endpoint_info_array_t pub_info_array =
            rcl_get_zero_initialized_topic_endpoint_info_array();

        ret = rcl_get_publishers_info_by_topic(&node, &allocator, "chatter", false, &pub_info_array);
        if (ret == RCL_RET_OK) {
            printf("\nPublishers info for 'chatter':\n");
            for (size_t i = 0; i < pub_info_array.size; ++i) {
                const rcl_topic_endpoint_info_t * info = &pub_info_array.info_array[i];
                printf("- Node: %s (ns: %s)\n",
                       info->node_name, info->node_namespace);
                printf("  Endpoint type: %s\n",
                       info->endpoint_type == RMW_ENDPOINT_PUBLISHER
                           ? "Publisher" : "Subscriber");
                printf("  QoS: depth=%zu, reliability=%d, durability=%d\n",
                       info->qos_profile.depth, info->qos_profile.reliability, info->qos_profile.durability);
            }
            ret = rmw_topic_endpoint_info_array_fini(&pub_info_array, &allocator);
            if (ret != RMW_RET_OK) {
                fprintf(stderr, "Failed to finalize topic endpoint info array\n");
            }
        } else {
            fprintf(stderr, "Failed to get publishers info: %s\n", rcl_get_error_string().str);
            rcl_reset_error();
        }

        printf("----\n");
        sleep(1);
    }

    // Cleanup
    std_msgs__msg__String__fini(&msg);
    free(msg.data.data);
    ret = rcl_publisher_fini(&publisher, &node);
    if (ret != RCL_RET_OK) {
        fprintf(stderr, "Failed to finalize publisher\n");
    }
    ret = rcl_node_fini(&node);
    if (ret != RCL_RET_OK) {
        fprintf(stderr, "Failed to finalize node\n");
    }
    ret = rcl_shutdown(&context);
    if (ret != RCL_RET_OK) {
        fprintf(stderr, "Failed to shutdown RCL\n");
    }
    ret = rcl_context_fini(&context);
    if (ret != RCL_RET_OK) {
        fprintf(stderr, "Failed to finalize context\n");
    }

    return 0;
}
