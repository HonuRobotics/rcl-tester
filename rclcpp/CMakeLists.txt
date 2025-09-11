cmake_minimum_required(VERSION 3.18)
project(rcl_tester_rclcpp)

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(std_msgs REQUIRED)
find_package(rosidl_default_generators REQUIRED)

add_executable(rclcpp_pub src/pub.cpp)
target_link_libraries(rclcpp_pub rclcpp::rclcpp ${std_msgs_TARGETS})

add_executable(rclcpp_sub src/sub.cpp)
target_link_libraries(rclcpp_sub rclcpp::rclcpp ${std_msgs_TARGETS})

add_executable(rclcpp_ping src/ping.cpp)
target_link_libraries(rclcpp_ping rclcpp::rclcpp ${std_msgs_TARGETS})

add_executable(rclcpp_pong src/pong.cpp)
target_link_libraries(rclcpp_pong rclcpp::rclcpp ${std_msgs_TARGETS})

add_executable(rclcpp_pingpong src/pingpong.cpp)
target_link_libraries(rclcpp_pingpong rclcpp::rclcpp ${std_msgs_TARGETS})

add_executable(rclcpp_pubsub src/pubsub.cpp)
target_link_libraries(rclcpp_pubsub rclcpp::rclcpp ${std_msgs_TARGETS})

# Service definition
rosidl_generate_interfaces(${PROJECT_NAME} "srv/HugePayload.srv" DEPENDENCIES
                           std_msgs)

# Include generated files
ament_export_dependencies(rosidl_default_runtime)
# include_directories(include)

rosidl_get_typesupport_target(cpp_typesupport_target ${PROJECT_NAME}
                              "rosidl_typesupport_cpp")

# Server node
add_executable(huge_payload_server src/huge_payload_server.cpp)
target_link_libraries(huge_payload_server rclcpp::rclcpp
                      ${cpp_typesupport_target})
target_include_directories(
  huge_payload_server
  PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}/rosidl_generator_cpp>)

# Client node
add_executable(huge_payload_client src/huge_payload_client.cpp)
target_link_libraries(huge_payload_client rclcpp::rclcpp
                      ${cpp_typesupport_target})
target_include_directories(
  huge_payload_client
  PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}/rosidl_generator_cpp>)

# add_dependencies(huge_payload_server ${PROJECT_NAME}
# ${cpp_typesupport_target}) add_dependencies(huge_payload_client
# ${PROJECT_NAME} ${cpp_typesupport_target})

# Install
install(TARGETS huge_payload_server huge_payload_client
        DESTINATION lib/${PROJECT_NAME})

# Install service file
install(DIRECTORY srv DESTINATION share/${PROJECT_NAME})

install(TARGETS rclcpp_pub rclcpp_sub rclcpp_ping rclcpp_pong rclcpp_pingpong rclcpp_pubsub DESTINATION lib/${PROJECT_NAME})

ament_package()
