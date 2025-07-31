#include <rcl/rcl.h>
#include <iostream>

int main(int argc, char** argv)
{
  std::cout << "Init" << std::endl;
  rcl_context_t context = rcl_get_zero_initialized_context();
  rcl_init_options_t options = rcl_get_zero_initialized_init_options();
  rcl_ret_t ret = rcl_init_options_init(&options, rcl_get_default_allocator());
  rcl_init(0, nullptr, &options, &context);
  rcl_shutdown(&context);
  rcl_context_fini(&context);
  std::cout << "Done" << std::endl;
  return 0;
}
