#pragma once

#include "motor_can_hw/can_interface.hpp"
#include "motor_can_hw/protocol/motor_protocol.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace motor_can_hw {

// 电机配置参数
struct MotorConfig {
  std::string name;        // 电机名称（对应 joint name）
  uint32_t can_id{0};      // CAN ID
  std::string type;        // 协议类型（TMotor/Maxon/Elmo/Hollysys/Ti5cra）
  double reduction{1.0};   // 减速比
  
  // 编码器配置参数（可选，使用协议默认值如果未指定）
  bool use_custom_encoder{false};         // 是否使用自定义编码器配置
  EncoderConfig encoder_config;           // 编码器配置
};

// 电机实例（运行时状态）
struct MotorInstance {
  std::string name;        // 电机名称
  uint32_t can_id{0};      // CAN ID
  double reduction{1.0};   // 减速比

  // 状态反馈（从 CAN 解析）
  double position{0.0};    // 位置（单位取决于协议）
  double velocity{0.0};    // 速度
  double effort{0.0};      // 力矩/电流

  // 命令输入（发送到 CAN）
  double cmd_position{0.0};
  double cmd_velocity{0.0};
  double cmd_effort{0.0};

  // 协议解析器实例
  std::unique_ptr<MotorProtocol> protocol;
};

// 多电机管理器（核心类）
// 职责：
//   1. 管理多个电机实例
//   2. 分发 CAN 帧到对应电机
//   3. 统一调度 read/write
class MotorManager {
public:
  // 构造函数
  // @param can CAN 接口实例（接管所有权）
  explicit MotorManager(std::unique_ptr<CanInterface> can);

  // 配置电机列表（根据配置创建协议实例）
  // @param configs 电机配置数组
  void configure(const std::vector<MotorConfig>& configs);
  
  // 读取所有电机状态（接收 CAN 帧并解析）
  void read();
  
  // 写入所有电机命令（打包命令并发送 CAN 帧）
  void write();

  // 访问电机列表
  std::vector<MotorInstance>& motors() { return motors_; }
  const std::vector<MotorInstance>& motors() const { return motors_; }

private:
  // 根据 CAN ID 查找电机
  MotorInstance* findMotorById(uint32_t can_id);

  std::vector<MotorInstance> motors_;         // 电机实例列表
  std::unique_ptr<CanInterface> can_;         // CAN 接口
};

}  // namespace motor_can_hw
