cmake_minimum_required(VERSION 3.18)
project(rcl_tester_rcl)

find_package(ament_cmake REQUIRED)
find_package(rcl REQUIRED)
find_package(rcutils REQUIRED)
find_package(std_msgs REQUIRED)
find_package(example_interfaces REQUIRED)

# add_executable(main src/main.cpp)
# ament_target_dependencies(main rcl rcutils std_msgs)
#
# add_executable(pub src/pub.cpp)
# ament_target_dependencies(pub rcl rcutils std_msgs)
#
# add_executable(sub src/sub.cpp)
# ament_target_dependencies(sub rcl rcutils std_msgs)
#
# add_executable(ping src/ping.cpp)
# ament_target_dependencies(ping rcl rcutils std_msgs)
#
# add_executable(pong src/pong.cpp)
# ament_target_dependencies(pong rcl rcutils std_msgs)
#
# add_executable(server src/server.cpp)
# ament_target_dependencies(server rcl rcutils example_interfaces)
#
# add_executable(client src/client.cpp)
# ament_target_dependencies(client rcl rcutils example_interfaces)

add_executable(timer src/timer.cpp)
target_link_libraries(timer PUBLIC
  ${example_interfaces_TARGETS}
  rcl::rcl
  rcutils::rcutils
)

add_executable(pubsub src/pubsub.cpp)
target_link_libraries(pubsub PUBLIC
  ${std_msgs_TARGETS}
  rcl::rcl
  rcutils::rcutils
)

add_executable(graph src/graph.cpp)
target_link_libraries(graph PUBLIC
  ${std_msgs_TARGETS}
  rcl::rcl
  rcutils::rcutils
)

add_executable(dual_pubsub src/dual_pubsub.cpp)
target_link_libraries(dual_pubsub PUBLIC
  ${std_msgs_TARGETS}
  rcl::rcl
  rcutils::rcutils
)

add_executable(pingpong src/pingpong.cpp)
target_link_libraries(pingpong PUBLIC
  ${std_msgs_TARGETS}
  rcl::rcl
  rcutils::rcutils
)

# install(
#   TARGETS pub
#           sub
#           ping
#           pong
#           main
#           server
#           client
#           timer
#   DESTINATION lib/${PROJECT_NAME})
install(
  TARGETS timer pubsub graph dual_pubsub pingpong
  DESTINATION lib/${PROJECT_NAME})

ament_package()
