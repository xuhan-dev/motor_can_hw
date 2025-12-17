#pragma once

#include "motor_can_hw/protocol/motor_protocol.hpp"

#include <cstddef>
#include <cstdint>

namespace motor_can_hw {

/**
 * @brief Ti5CRA 电机协议实现类
 * 
 * 基于自定义协议的俯仰电机控制协议。
 * 使用固定帧头/帧尾格式和功能码通信。
 * 
 * 协议特点：
 * - 帧格式：[0xAA, CAN_ID, 功能码, 数据0-4, 校验和, 0x55]
 * - 位置单位：度（degree）
 * - 速度单位：RPM（转/分钟）
 * - 编码器分辨率：262144 线/圈（18 位）
 * - 支持位置控制、速度控制、零点设置、急停等功能
 * 
 * 基于 motor_pitch_sdk 实现。
 */
class Ti5craProtocol final : public MotorProtocol {
public:
  /**
   * @brief 构造函数
   * @param can_id 电机 CAN ID（通常为 1-127）
   * @param config 编码器配置参数（默认：ANGULAR, 262144分辨率, 360°/圈）
   */
  explicit Ti5craProtocol(uint8_t can_id, const EncoderConfig& config = EncoderConfig{});

  /**
   * @brief 解析电机反馈帧，更新状态
   * @param frame 收到的 CAN 帧（格式：[0xAA, CAN_ID, 功能码, 数据, 校验和, 0x55]）
   * 
   * 根据功能码解析：
   * - 0x08: 位置反馈（编码器值 → 角度）
   * - 0x06: 速度反馈
   */
  void parse(const CanFrame& frame) override;

  /**
   * @brief 生成位置+速度控制命令
   * @param position 目标位置（单位：度）
   * @param velocity 目标速度（单位：RPM）
   * @param effort 未使用（Ti5CRA 不直接控制力矩）
   * @return CAN 命令帧，功能码 0x58（位置+速度控制）
   */
  CanFrame makeCommand(double position, double velocity, double effort) override;

  /**
   * @brief 获取当前位置
   * @return 位置值（单位：度）
   */
  double position() const { return position_; }

  /**
   * @brief 获取当前速度
   * @return 速度值（单位：RPM）
   */
  double velocity() const { return velocity_; }

  /**
   * @brief 获取当前力矩
   * @return 力矩值（Ti5CRA 协议可能不提供力矩反馈）
   */
  double effort() const { return effort_; }

  /**
   * @brief 生成设置零点命令
   * @return CAN 命令帧，功能码 0x53（设置当前位置为零点）
   */
  CanFrame makeSetZeroCommand();

  /**
   * @brief 生成急停命令
   * @return CAN 命令帧，功能码 0x02（立即停止电机）
   */
  CanFrame makeStopCommand();

private:
  /**
   * @brief 创建 Ti5CRA 标准帧（通用组帧方法）
   * @param func_code 功能码
   * @param data 数据部分（4字节，默认为0）
   * @return CAN 帧，格式：[帧头][功能码][数据4字节][保留][帧尾]
   * 
   * 该方法封装了 Ti5CRA 协议的通用帧结构，避免重复代码。
   */
  CanFrame makeFrame(uint8_t func_code, int32_t data = 0) const;
  
  uint8_t can_id_;        ///< 电机 CAN ID
  double position_{0.0};  ///< 当前位置（单位：度）
  double velocity_{0.0};  ///< 当前速度（单位：RPM）
  double effort_{0.0};    ///< 当前力矩

  /**
   * @brief Ti5CRA 功能码定义
   * 
   * 功能码位于 CAN 帧的第 3 字节，指定命令类型。
   */
  enum FunctionCode : char {
    SET_POSITION = 0x1E,              ///< 设置位置（单独位置控制）
    SET_STOP = 0x02,                  ///< 急停命令
    GET_POSITION = 0x08,              ///< 获取位置反馈
    GET_VELOCITY = 0x06,              ///< 获取速度反馈
    SET_POSITION_OFFSET = 0x53,       ///< 设置位置偏移（零点设置）
    SET_POSITION_AND_VELOCITY = 0x58, ///< 同时设置位置和速度
  };

  /**
   * @brief 帧头/帧尾标识
   * 
   * Ti5CRA 协议使用固定的帧头和帧尾进行帧同步。
   */
  static constexpr uint8_t FRAME_HEAD = 0xAA; ///< 帧头标识
  static constexpr uint8_t FRAME_TAIL = 0x55; ///< 帧尾标识

  /**
   * @brief 计算校验和
   * @param data 数据指针
   * @param len 数据长度
   * @return 校验和（所有字节累加，保留低 8 位）
   * 
   * 校验范围：从 CAN_ID 到数据结束（不包括帧头、校验和、帧尾）
   */
  uint8_t calculateChecksum(const uint8_t* data, size_t len) const;
};

}  // namespace motor_can_hw
