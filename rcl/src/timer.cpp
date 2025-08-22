#include <rcl/error_handling.h>
#include <rcl/rcl.h>
#include <rcl/time.h>
#include <rcl/timer.h>
#include <rcl/types.h>
#include <rcutils/logging_macros.h>
#include <stdio.h>
#include <stdlib.h>

#include <cstddef>

#define CHECK_RCL_RET(ret, msg)                                         \
    if ((ret) != RCL_RET_OK) {                                          \
        fprintf(stderr, "%s: %s\n", (msg), rcl_get_error_string().str); \
        rcl_reset_error();                                              \
        return 1;                                                       \
    }

void timer_callback(rcl_timer_t* timer, int64_t last_call_time) {
    (void)timer;
    (void)last_call_time;
    printf("Timer callback fired!\n");
}

int main(int argc, char** argv) {
    rcl_ret_t ret;

    // Initialize rcl
    rcl_init_options_t init_options = rcl_get_zero_initialized_init_options();
    ret = rcl_init_options_init(&init_options, rcl_get_default_allocator());
    CHECK_RCL_RET(ret, "Failed to init options");

    rcl_context_t context = rcl_get_zero_initialized_context();
    ret = rcl_init(argc, argv, &init_options, &context);
    CHECK_RCL_RET(ret, "Failed to init context");

    // Create a node
    rcl_node_t node = rcl_get_zero_initialized_node();
    rcl_node_options_t node_ops = rcl_node_get_default_options();
    ret = rcl_node_init(&node, "basic_timer_node", "", &context, &node_ops);
    CHECK_RCL_RET(ret, "Failed to init node");

    // Create a timer
    rcl_timer_t timer = rcl_get_zero_initialized_timer();
    rcl_clock_t clock;
    ret = rcl_clock_init(RCL_STEADY_TIME, &clock, NULL);
    CHECK_RCL_RET(ret, "Failed to init clock");

    // const uint64_t timer_period_ns = 500 * 1000 * 1000;  // 500 ms
    const uint64_t timer_period_ns = 1000 * 1000 * 1000;  // 1s

    ret = rcl_timer_init2(&timer, &clock, &context, timer_period_ns, timer_callback, rcl_get_default_allocator(), true);
    CHECK_RCL_RET(ret, "Failed to init timer");

    // Create wait set
    rcl_wait_set_t wait_set = rcl_get_zero_initialized_wait_set();
    ret = rcl_wait_set_init(&wait_set,
                            0,  // number_of_subscriptions
                            0,  // number_of_guard_conditions
                            0,  // number_of_timers (we will add manually)
                            0,  // number_of_clients
                            0,  // number_of_services
                            0,  // number_of_events
                            &context, rcl_get_default_allocator());
    CHECK_RCL_RET(ret, "Failed to init wait set");

    printf("Starting timer loop...\n");
    while (true) {
        ret = rcl_wait_set_clear(&wait_set);
        CHECK_RCL_RET(ret, "Failed to clear wait set");

        ret = rcl_wait_set_add_timer(&wait_set, &timer, NULL);
        CHECK_RCL_RET(ret, "Failed to add timer to wait set");

        ret = rcl_wait(&wait_set, RCL_MS_TO_NS(1000));  // 1-second timeout
        if (ret != RCL_RET_OK && ret != RCL_RET_TIMEOUT) {
            fprintf(stderr, "rcl_wait() failed: %s\n", rcl_get_error_string().str);
            rcl_reset_error();
            break;
        }

        bool ready = false;
        if (RCL_RET_OK == rcl_timer_is_ready(&timer, &ready)) {
            if (ready) {
                ret = rcl_timer_call(&timer);
                CHECK_RCL_RET(ret, "Failed to call timer");
            }
        }
    }

    // Cleanup
    ret = rcl_timer_fini(&timer);
    ret = rcl_node_fini(&node);
    ret = rcl_shutdown(&context);
    ret = rcl_context_fini(&context);
    ret = rcl_init_options_fini(&init_options);
    ret = rcl_clock_fini(&clock);

    return 0;
}
