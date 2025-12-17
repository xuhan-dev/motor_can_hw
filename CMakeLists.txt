cmake_minimum_required(VERSION 3.16)
project(motor_can_hw)

if(NOT CMAKE_CXX_STANDARD)
  set(CMAKE_CXX_STANDARD 17)
endif()

find_package(ament_cmake REQUIRED)
find_package(hardware_interface REQUIRED)
find_package(pluginlib REQUIRED)
find_package(rclcpp REQUIRED)

include_directories(include)

add_library(motor_can_hw SHARED
  src/motor_manager.cpp
  src/socket_can_interface.cpp
  src/protocol/tmotor_protocol.cpp
  src/protocol/maxon_protocol.cpp
  src/protocol/elmo_protocol.cpp
  src/protocol/hollysys_protocol.cpp
  src/protocol/ti5cra_protocol.cpp
  src/motor_hw.cpp
)

target_include_directories(motor_can_hw PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:include>)

target_link_libraries(motor_can_hw)

ament_target_dependencies(motor_can_hw
  hardware_interface
  pluginlib
  rclcpp
)

pluginlib_export_plugin_description_file(hardware_interface plugin.xml)

install(
  DIRECTORY include/
  DESTINATION include
)

install(
  TARGETS motor_can_hw
  ARCHIVE DESTINATION lib
  LIBRARY DESTINATION lib
  RUNTIME DESTINATION bin
)

install(
  DIRECTORY config launch
  DESTINATION share/${PROJECT_NAME}
)

install(
  FILES plugin.xml
  DESTINATION share/${PROJECT_NAME}
)

ament_package()
