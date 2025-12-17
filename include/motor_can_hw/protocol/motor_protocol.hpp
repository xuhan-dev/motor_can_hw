#pragma once

#include "motor_can_hw/can_interface.hpp"

namespace motor_can_hw {

/**
 * @brief 编码器配置参数
 * 
 * 定义编码器类型和单位转换关系，支持角度/位移两种工作模式。
 * 协议层使用此配置进行原始编码器值与物理量的转换。
 */
struct EncoderConfig {
  enum class Type {
    ANGULAR,    // 角度控制（旋转关节）
    LINEAR      // 位移控制（平移关节）
  };
  
  Type type{Type::ANGULAR};           // 编码器类型
  int32_t resolution{1};              // 编码器分辨率（脉冲/圈 或 脉冲/单位位移）
  double scale{1.0};                  // 单位转换比例
  
  // 角度模式：360°/圈
  // 位移模式：导程/螺距（如 4cm/圈，5mm/圈）
  double units_per_revolution{360.0}; // 每圈对应的物理单位（度或厘米/毫米）
  
  /**
   * @brief 编码器值转物理量
   * @param encoder 编码器原始值
   * @return 物理量（角度/位移）
   */
  double toPhysical(int32_t encoder) const {
    return static_cast<double>(encoder) / resolution * units_per_revolution * scale;
  }
  
  /**
   * @brief 物理量转编码器值
   * @param physical 物理量（角度/位移）
   * @return 编码器原始值
   */
  int32_t toEncoder(double physical) const {
    return static_cast<int32_t>(physical / units_per_revolution * resolution / scale);
  }
};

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
 * - 管理编码器配置和单位转换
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
  
  /**
   * @brief 设置编码器配置参数
   * @param config 编码器配置
   */
  virtual void setEncoderConfig(const EncoderConfig& config) { encoder_config_ = config; }
  
  /**
   * @brief 获取编码器配置参数
   * @return 编码器配置
   */
  const EncoderConfig& getEncoderConfig() const { return encoder_config_; }
  
protected:
  EncoderConfig encoder_config_;  // 编码器配置参数
};

}  // namespace motor_can_hw
