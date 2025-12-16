#pragma once

#include <cstdint>

namespace motor_can_hw {

// CAN 帧结构（8 字节数据）
struct CanFrame {
  uint32_t id{0};      // CAN ID（标准帧 11 位或扩展帧 29 位）
  uint8_t data[8]{};   // 数据载荷（最多 8 字节）
};

// CAN 接口抽象基类
// 只负责收发 CAN 帧，不解析协议内容
class CanInterface {
public:
  virtual ~CanInterface() = default;
  
  // 发送 CAN 帧
  // @param frame 要发送的 CAN 帧
  // @return 成功返回 true，失败返回 false
  virtual bool send(const CanFrame& frame) = 0;
  
  // 接收 CAN 帧（非阻塞）
  // @param frame 输出参数，接收到的 CAN 帧
  // @return 接收到帧返回 true，无帧返回 false
  virtual bool receive(CanFrame& frame) = 0;
};

}  // namespace motor_can_hw
