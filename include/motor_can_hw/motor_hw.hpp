#pragma once

#include "motor_can_hw/motor_manager.hpp"

#include <hardware_interface/system_interface.hpp>
#include <hardware_interface/types/hardware_interface_return_values.hpp>
#include <hardware_interface/types/hardware_interface_type_values.hpp>
#include <rclcpp/logger.hpp>

#include <memory>
#include <string>
#include <vector>

namespace motor_can_hw {

/**
 * @brief ROS 2 Control 系统接口实现
 * 
 * 将 motor_can_hw 的电机管理功能桥接到 ROS 2 Control 框架。
 * 实现 hardware_interface::SystemInterface 接口，使电机能够被
 * ROS 2 控制器管理器（controller_manager）调用。
 * 
 * 职责：
 * - 从 URDF/YAML 解析电机配置
 * - 导出状态接口（position, velocity, effort）
 * - 导出命令接口（position, velocity, effort）
 * - 周期性调用 read() 和 write() 与电机通信
 * - 管理硬件生命周期（初始化、启动、停止）
 */
class MotorHardware final : public hardware_interface::SystemInterface {
public:
  /**
   * @brief 初始化硬件
   * @param info 从 URDF 解析的硬件配置信息
   * @return CallbackReturn::SUCCESS 成功，CallbackReturn::ERROR 失败
   * 
   * 该方法在 controller_manager 加载硬件时调用。
   * 会解析 URDF 中的 <hardware> 标签，提取：
   * - CAN 接口名（如 can0）
   * - 电机配置（名称、CAN ID、协议类型）
   */
  hardware_interface::CallbackReturn on_init(const hardware_interface::HardwareInfo& info) override;

  /**
   * @brief 导出状态接口
   * @return 状态接口列表（position, velocity, effort）
   * 
   * 为每个电机创建只读的状态接口，供 ROS 2 控制器读取。
   * 接口名称格式：<motor_name>/<interface_type>
   */
  std::vector<hardware_interface::StateInterface> export_state_interfaces() override;

  /**
   * @brief 导出命令接口
   * @return 命令接口列表（position, velocity, effort）
   * 
   * 为每个电机创建可写入的命令接口，供 ROS 2 控制器写入。
   * 接口名称格式：<motor_name>/<interface_type>
   */
  std::vector<hardware_interface::CommandInterface> export_command_interfaces() override;

  /**
   * @brief 从电机读取数据
   * @param time 当前 ROS 时间
   * @param period 上次调用到现在的时间间隔
   * @return return_type::OK 成功，return_type::ERROR 失败
   * 
   * 周期性调用（通常 1kHz），从 CAN 总线接收电机反馈数据并更新状态接口。
   */
  hardware_interface::return_type read(const rclcpp::Time&, const rclcpp::Duration&) override;

  /**
   * @brief 向电机写入命令
   * @param time 当前 ROS 时间
   * @param period 上次调用到现在的时间间隔
   * @return return_type::OK 成功，return_type::ERROR 失败
   * 
   * 周期性调用（通常 1kHz），将命令接口的值打包成 CAN 帧并发送。
   */
  hardware_interface::return_type write(const rclcpp::Time&, const rclcpp::Duration&) override;

private:
  rclcpp::Logger logger_{rclcpp::get_logger("motor_can_hw")};  ///< ROS 2 日志输出
  std::unique_ptr<MotorManager> manager_;                       ///< 电机管理器实例
};

}  // namespace motor_can_hw
