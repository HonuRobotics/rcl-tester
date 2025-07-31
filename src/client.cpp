#include <stdio.h>

#include "example_interfaces/srv/add_two_ints.h"
#include "rcl/graph.h"
#include "rcl/rcl.h"
#include "rcutils/error_handling.h"
#include <thread>
#include <chrono>

int main() {
    rcl_ret_t rc;

    // Context & Init Options
    rcl_context_t context = rcl_get_zero_initialized_context();
    rcl_init_options_t init_options = rcl_get_zero_initialized_init_options();

    rc = rcl_init_options_init(&init_options, rcl_get_default_allocator());
    if (rc != RCL_RET_OK) {
        printf("rcl_init_options_init failed: %s\n", rcutils_get_error_string().str);
        return -1;
    }

    rc = rcl_init(0, NULL, &init_options, &context);
    if (rc != RCL_RET_OK) {
        printf("rcl_init failed: %s\n", rcutils_get_error_string().str);
        return -1;
    }

    // Node
    rcl_node_t node = rcl_get_zero_initialized_node();
    rcl_node_options_t node_opts = rcl_node_get_default_options();

    rc = rcl_node_init(&node, "add_two_ints_client", "", &context, &node_opts);
    if (rc != RCL_RET_OK) {
        printf("rcl_node_init failed: %s\n", rcutils_get_error_string().str);
        return -1;
    }

    // Client
    const rosidl_service_type_support_t* ts = ROSIDL_GET_SRV_TYPE_SUPPORT(example_interfaces, srv, AddTwoInts);
    rcl_client_t client = rcl_get_zero_initialized_client();
    rcl_client_options_t client_opts = rcl_client_get_default_options();

    rc = rcl_client_init(&client, &node, ts, "add_two_ints", &client_opts);
    if (rc != RCL_RET_OK) {
        printf("rcl_client_init failed: %s\n", rcutils_get_error_string().str);
        return -1;
    }
    bool is_available = false;
    int retries = 10;
    do {
        rc = rcl_service_server_is_available(&node, &client, &is_available);
        if (rc != RCL_RET_OK) {
            printf("rcl_service_server_is_available failed: %s\n", rcutils_get_error_string().str);
            return -1;
        }
        if (!is_available) {
            printf("Waiting for service to become available...\n");
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
    } while (!is_available && --retries > 0);

    // Request
    example_interfaces__srv__AddTwoInts_Request req;
    example_interfaces__srv__AddTwoInts_Request__init(&req);
    req.a = 42;
    req.b = 58;

    int64_t seq = 0;
    rc = rcl_send_request(&client, &req, &seq);
    if (rc != RCL_RET_OK) {
        printf("rcl_send_request failed: %s\n", rcutils_get_error_string().str);
        return -1;
    }

    // Wait set
    rcl_wait_set_t wait_set = rcl_get_zero_initialized_wait_set();
    rc = rcl_wait_set_init(&wait_set, 0, 0, 0, 1, 0, 0, &context, rcl_get_default_allocator());
    if (rc != RCL_RET_OK) {
        printf("rcl_wait_set_init failed: %s\n", rcutils_get_error_string().str);
        return -1;
    }

    rc = rcl_wait_set_clear(&wait_set);
    if (rc != RCL_RET_OK) {
        printf("rcl_wait_set_clear failed: %s\n", rcutils_get_error_string().str);
        return -1;
    }

    size_t index;
    rc = rcl_wait_set_add_client(&wait_set, &client, &index);
    if (rc != RCL_RET_OK) {
        printf("rcl_wait_set_add_client failed: %s\n", rcutils_get_error_string().str);
        return -1;
    }

    printf("Waiting for response...\n");
    rc = rcl_wait(&wait_set, RCL_S_TO_NS(1));
    if (rc != RCL_RET_OK && rc != RCL_RET_TIMEOUT) {
        printf("rcl_wait failed: %s\n", rcutils_get_error_string().str);
        return -1;
    }

    if (rc == RCL_RET_OK && wait_set.clients[0]) {
        example_interfaces__srv__AddTwoInts_Response res;
        example_interfaces__srv__AddTwoInts_Response__init(&res);
        rmw_request_id_t header;

        rc = rcl_take_response(&client, &header, &res);
        if (rc == RCL_RET_OK) {
            printf("Response: %ld\n", res.sum);
        } else {
            printf("rcl_take_response failed: %s\n", rcutils_get_error_string().str);
        }
    } else {
        printf("No response received in time.\n");
    }

    return 0;
}
