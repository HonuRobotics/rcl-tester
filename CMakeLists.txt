cmake_minimum_required(VERSION 3.5)
project(rcl_tester)

find_package(ament_cmake REQUIRED)

# Add subdirectories for each test component
add_subdirectory(rcl)
add_subdirectory(rclcpp)

ament_package()