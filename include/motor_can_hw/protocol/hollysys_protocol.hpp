#pragma once

#include "motor_can_hw/protocol/motor_protocol.hpp"

#include <vector>
#include <cstdint>

namespace motor_can_hw {

/**
 * @brief 和利时（Hollysys）电机协议实现类
 * 
 * 基于 CANopen CiA 402 标准实现的升降电机控制协议。
 * 使用 SDO（Service Data Object）通信方式读写对象字典。
 * 
 * 协议特点：
 * - 遵循 CANopen CiA 402 驱动器规范
 * - SDO 通信：COB-ID = 0x600 + node_id（发送），0x580 + node_id（接收）
 * - 位置单位：厘米（cm）
 * - 速度单位：0.1 RPM
 * - 支持位置模式（Profile Position Mode, 0x01）
 * - 支持回零模式（Homing Mode, 0x06）
 * 
 * 基于 motor_lift_sdk 实现。
 */
class HollysysProtocol final : public MotorProtocol {
public:
  /**
   * @brief 构造函数
   * @param canopen_id CANopen 节点 ID（1-127），用于生成 SDO 通信的 COB-ID
   * @param config 编码器配置参数（默认：LINEAR, 10000脉冲/圈, 4cm/圈）
   */
  explicit HollysysProtocol(uint8_t canopen_id, const EncoderConfig& config = EncoderConfig{});

  /**
   * @brief 解析 SDO 响应帧，更新电机状态
   * @param frame 收到的 CAN 帧（SDO 响应，COB-ID = 0x580 + node_id）
   */
  void parse(const CanFrame& frame) override;

  /**
   * @brief 生成位置控制命令
   * @param position 目标位置（单位：厘米）
   * @param velocity 轮廓速度（单位：0.1 RPM）
   * @param effort 未使用（CANopen 位置模式不直接控制力矩）
   * @return SDO 写命令帧，设置目标位置和轮廓速度
   */
  CanFrame makeCommand(double position, double velocity, double effort) override;

  /**
   * @brief 获取当前位置
   * @return 位置值（单位：厘米）
   */
  double position() const { return position_; }

  /**
   * @brief 获取当前速度
   * @return 速度值（单位：0.1 RPM）
   */
  double velocity() const { return velocity_; }

  /**
   * @brief 获取当前力矩
   * @return 力矩值（单位取决于驱动器配置）
   */
  double effort() const { return effort_; }

  /**
   * @brief 生成初始化命令序列
   * @return SDO 命令帧序列，包括：
   *         1. 设置工作模式为位置模式（0x6060 = 0x01）
   *         2. 状态机切换：Shutdown → Switch On → Enable Operation
   */
  std::vector<CanFrame> makeInitSequence();

  /**
   * @brief 生成回零命令序列
   * @return SDO 命令帧序列，包括：
   *         1. 设置工作模式为回零模式（0x6060 = 0x06）
   *         2. 启动回零操作（0x6040 控制字）
   */
  std::vector<CanFrame> makeHomingSequence();

private:
  uint8_t canopen_id_;    ///< CANopen 节点 ID (1-127)
  double position_{0.0};  ///< 当前位置（单位：厘米）
  double velocity_{0.0};  ///< 当前速度（单位：0.1 RPM）
  double effort_{0.0};    ///< 当前力矩

  /**
   * @brief CANopen CiA 402 对象字典索引
   * 
   * 定义驱动器配置文件中的标准对象索引。
   * 通过 SDO 通信访问这些对象来控制和监控电机。
   */
  enum CanDict : uint16_t {
    CONTROL_WORD = 0x6040,          ///< 控制字：状态机切换、使能等
    STATUS_WORD = 0x6041,           ///< 状态字：电机当前状态
    MODES_OF_OPERATION = 0x6060,    ///< 工作模式：位置模式(0x01)、回零模式(0x06) 等
    POSITION_ACTUAL_VALUE = 0x6063, ///< 实际位置值（反馈）
    VELOCITY_ACTUAL_VALUE = 0x606C, ///< 实际速度值（反馈）
    TARGET_POSITION = 0x607A,       ///< 目标位置（设定值）
    PROFILE_VELOCITY = 0x6081,      ///< 轮廓速度（运动速度限制）
  };

  /**
   * @brief SDO 命令码
   * 
   * SDO (Service Data Object) 用于读写对象字典。
   * 命令码指定写入/读取的数据长度。
   */
  enum CanCode : char {
    SDO_W4 = 0x23,        ///< SDO 写 4 字节（Expedited Transfer）
    SDO_W2 = 0x2B,        ///< SDO 写 2 字节
    SDO_W1 = 0x2F,        ///< SDO 写 1 字节
    SDO_READ = 0x40,      ///< SDO 读请求
    SDO_READ_RESP = 0x43, ///< SDO 读响应（4 字节数据）
  };

  /**
   * @brief 生成 SDO 写命令帧
   * @param cmd SDO 命令码（SDO_W1/SDO_W2/SDO_W4）
   * @param index 对象字典索引
   * @param sub_index 子索引
   * @param data 要写入的数据值（有符号整数，自动转换为字节流）
   * @return SDO 写命令帧（COB-ID = 0x600 + node_id）
   */
  CanFrame sdoWrite(uint8_t cmd, uint16_t index, uint8_t sub_index, int32_t data);

  /**
   * @brief 生成 SDO 读命令帧
   * @param index 对象字典索引
   * @param sub_index 子索引
   * @return SDO 读请求帧（COB-ID = 0x600 + node_id）
   */
  CanFrame sdoRead(uint16_t index, uint8_t sub_index);

  /**
   * @brief 解析 SDO 读响应帧
   * @param frame 收到的 CAN 帧（COB-ID = 0x580 + node_id）
   * @param expected_index 期望的对象字典索引
   * @param value 输出参数，解析出的数据值
   * @return true 解析成功，false 帧格式错误或索引不匹配
   */
  bool parseSdoResponse(const CanFrame& frame, uint16_t expected_index, int32_t& value);
};

}  // namespace motor_can_hw
