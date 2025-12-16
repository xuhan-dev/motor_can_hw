#pragma once

#include "motor_can_hw/can_interface.hpp"

#include <string>

namespace motor_can_hw {

/**
 * @brief SocketCAN 接口实现类
 * 
 * 基于 Linux SocketCAN 驱动实现的 CAN 总线通信接口。
 * 使用 PF_CAN 套接字与内核 CAN 驱动交互，支持非阻塞收发。
 * 
 * 职责：
 * - 打开并绑定指定的 CAN 网络接口（如 can0、can1）
 * - 发送 CAN 帧到总线
 * - 非阻塞接收 CAN 帧（O_NONBLOCK 模式）
 * - 管理套接字生命周期
 */
class SocketCanInterface final : public CanInterface {
public:
  /**
   * @brief 构造函数，打开并配置 SocketCAN 接口
   * @param ifname CAN 网络接口名称，如 "can0"、"can1" 等
   * @throw std::runtime_error 如果打开接口失败、接口名过长或绑定失败
   * 
   * 构造时会：
   * 1. 创建 PF_CAN 套接字
   * 2. 设置为非阻塞模式（O_NONBLOCK）
   * 3. 绑定到指定的 CAN 接口
   */
  explicit SocketCanInterface(std::string ifname);

  /**
   * @brief 析构函数，关闭套接字
   */
  ~SocketCanInterface() override;

  /**
   * @brief 发送 CAN 帧到总线
   * @param frame 要发送的 CAN 帧
   * @return true 发送成功，false 失败（套接字无效或写入失败）
   */
  bool send(const CanFrame& frame) override;

  /**
   * @brief 非阻塞接收 CAN 帧
   * @param frame 用于存储接收到的 CAN 帧的引用
   * @return true 成功接收到帧，false 无数据可读或接收失败
   * 
   * 非阻塞模式下，如果没有数据会立即返回 false。
   */
  bool receive(CanFrame& frame) override;

  // 禁止拷贝和赋值
  SocketCanInterface(const SocketCanInterface&) = delete;
  SocketCanInterface& operator=(const SocketCanInterface&) = delete;

private:
  int fd_{-1};  ///< SocketCAN 套接字文件描述符，-1 表示无效
};

}  // namespace motor_can_hw
