#include <stdio.h>
#include <stdlib.h>
#include "rcutils/error_handling.h"

#include "example_interfaces/srv/add_two_ints.h"
#include "rcl/rcl.h"

int main() {
    rcl_ret_t rc;

    // Init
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

    rc = rcl_node_init(&node, "add_two_ints_server", "", &context, &node_opts);
    if (rc != RCL_RET_OK) {
        printf("rcl_node_init failed: %s\n", rcutils_get_error_string().str);
        return -1;
    }

    // Service
    const rosidl_service_type_support_t *ts = ROSIDL_GET_SRV_TYPE_SUPPORT(example_interfaces, srv, AddTwoInts);

    rcl_service_t service = rcl_get_zero_initialized_service();
    rcl_service_options_t service_opts = rcl_service_get_default_options();

    rc = rcl_service_init(&service, &node, ts, "add_two_ints", &service_opts);
    if (rc != RCL_RET_OK) {
        printf("rcl_service_init failed: %s\n", rcutils_get_error_string().str);
        return -1;
    }

    // Wait set
    rcl_wait_set_t wait_set = rcl_get_zero_initialized_wait_set();

    printf("Service ready. Waiting for requests...\n");

    while (true) {
        rc = rcl_wait_set_fini(&wait_set);  // always clean up before reuse
        if (rc != RCL_RET_OK && rc != RCL_RET_WAIT_SET_INVALID) {
            printf("rcl_wait_set_fini failed: %s\n", rcutils_get_error_string().str);
            return -1;
        }

        rc = rcl_wait_set_init(&wait_set, 0, 0, 0, 0, 1, 0, &context, rcl_get_default_allocator());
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
        rc = rcl_wait_set_add_service(&wait_set, &service, &index);
        if (rc != RCL_RET_OK) {
            printf("rcl_wait_set_add_service failed: %s\n", rcutils_get_error_string().str);
            return -1;
        }

        // XXX: check the memory assess
        if (wait_set.services && wait_set.services[0]) {
            printf("[DBG] check the memory assess: %p\n", wait_set.services[0]);
        } else {
            printf("[DBG] check passed: null ptr\n");
        }

        rc = rcl_wait(&wait_set, RCL_S_TO_NS(1));  // wait up to 1 second
        if (rc != RCL_RET_OK && rc != RCL_RET_TIMEOUT) {
            printf("rcl_wait failed: %s\n", rcutils_get_error_string().str);
            return -1;
        }

        if (rc == RCL_RET_OK && wait_set.services[0]) {
            example_interfaces__srv__AddTwoInts_Request req;
            example_interfaces__srv__AddTwoInts_Request__init(&req);
            example_interfaces__srv__AddTwoInts_Response res;
            example_interfaces__srv__AddTwoInts_Response__init(&res);
            rmw_request_id_t header;

            rc = rcl_take_request(&service, &header, &req);
            // if (rc != RCL_RET_OK) {
            //     printf("rcl_take_request failed: %s\n", rcutils_get_error_string().str);
            //     continue;
            // }

            printf("Received request: %ld + %ld\n", req.a, req.b);
            res.sum = req.a + req.b;

            rc = rcl_send_response(&service, &header, &res);
            if (rc != RCL_RET_OK) {
                printf("rcl_send_response failed: %s\n", rcutils_get_error_string().str);
            }
        }
    }

    // (Optional cleanup should go here)

    return 0;
}
