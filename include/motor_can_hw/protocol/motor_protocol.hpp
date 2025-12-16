#pragma once

#include "motor_can_hw/can_interface.hpp"

namespace motor_can_hw {

/**
 * @brief 电机协议抽象基类
 * 
 * 定义所有电机协议必须实现的接口，支持多种电机厂商协议的统一管理。
 * 具体协议实现类需要继承此类并实现 parse() 和 makeCommand() 方法。
 * 
 * 职责：
 * - 解析 CAN 帧并更新电机状态（位置、速度、力矩）
 * - 根据控制命令生成对应的 CAN 帧
 * - 提供协议无关的统一访问接口
 */
class MotorProtocol {
public:
  virtual ~MotorProtocol() = default;

  /**
   * @brief 解析收到的 CAN 帧
   * @param frame 收到的 CAN 帧，包含电机反馈数据
   * 
   * 从 CAN 帧中提取电机状态信息（位置、速度、力矩等），
   * 并更新内部状态变量供外部读取。
   */
  virtual void parse(const CanFrame& frame) = 0;

  /**
   * @brief 根据控制命令生成 CAN 帧
   * @param position 目标位置（单位取决于具体协议，如度、厘米等）
   * @param velocity 目标速度（单位取决于具体协议，如 RPM、0.1 RPM 等）
   * @param effort 目标力矩（单位取决于具体协议，如 Nm、mNm 等）
   * @return 生成的 CAN 命令帧
   * 
   * 将控制命令打包成符合协议格式的 CAN 帧。
   * 不同协议对参数单位和打包方式有不同要求。
   */
  virtual CanFrame makeCommand(double position, double velocity, double effort) = 0;
};

}  // namespace motor_can_hw
