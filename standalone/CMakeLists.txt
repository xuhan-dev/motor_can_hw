cmake_minimum_required(VERSION 3.16)
project(motor_can_hw_smoketest LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 复用 ROS2 包中的核心代码（不依赖 ROS2 头文件）
set(PKG_DIR "${CMAKE_CURRENT_LIST_DIR}/..")

add_executable(motor_can_hw_smoketest
  ${CMAKE_CURRENT_LIST_DIR}/main.cpp
  ${PKG_DIR}/src/motor_manager.cpp
  ${PKG_DIR}/src/protocol/tmotor_protocol.cpp
  ${PKG_DIR}/src/protocol/maxon_protocol.cpp
  ${PKG_DIR}/src/protocol/elmo_protocol.cpp
  ${PKG_DIR}/src/protocol/hollysys_protocol.cpp
  ${PKG_DIR}/src/protocol/ti5cra_protocol.cpp
)

target_include_directories(motor_can_hw_smoketest PRIVATE
  ${PKG_DIR}/include
)

# socketcan 实现不参与冒烟编译，避免对系统头的差异/权限影响
# 如需一起编译，取消注释：
# target_sources(motor_can_hw_smoketest PRIVATE ${PKG_DIR}/src/socket_can_interface.cpp)

