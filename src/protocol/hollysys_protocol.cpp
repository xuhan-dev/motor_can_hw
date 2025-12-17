#include "motor_can_hw/protocol/hollysys_protocol.hpp"

#include <cstring>
#include <stdexcept>

namespace motor_can_hw {

HollysysProtocol::HollysysProtocol(uint8_t canopen_id, const EncoderConfig& config) 
    : canopen_id_(canopen_id) {
  // 默认配置：LINEAR 模式，10000 脉冲/圈，4cm/圈导程
  if (config.resolution == 1) {
    encoder_config_.type = EncoderConfig::Type::LINEAR;
    encoder_config_.resolution = 10000;
    encoder_config_.units_per_revolution = 4.0;  // 4cm/圈
    encoder_config_.scale = 1.0;
  } else {
    encoder_config_ = config;
  }
}

void HollysysProtocol::parse(const CanFrame& frame) {
  // 解析 SDO 响应 (0x580 + CANopen_ID)
  if (frame.id != (0x580 + canopen_id_)) {
    return;
  }

  const uint8_t cmd = frame.data[0];
  const uint16_t index = 
      frame.data[1] | (static_cast<uint16_t>(frame.data[2]) << 8);
  
  // SDO 读响应：0x43 (4字节) 或 0x4B (2字节)
  if (cmd == 0x43 || cmd == 0x4B) {
    int32_t value = 0;
    
    if (cmd == 0x43) {
      // 4 字节数据
      value = frame.data[4] | 
              (static_cast<int32_t>(frame.data[5]) << 8) |
              (static_cast<int32_t>(frame.data[6]) << 16) | 
              (static_cast<int32_t>(frame.data[7]) << 24);
    } else {
      // 2 字节数据
      value = frame.data[4] | (static_cast<int32_t>(frame.data[5]) << 8);
    }

    switch (index) {
      case POSITION_ACTUAL_VALUE:
        position_ = encoder_config_.toPhysical(value);
        break;
        
      case VELOCITY_ACTUAL_VALUE:
        velocity_ = static_cast<double>(value) * 0.1;  // 0.1 rpm -> rpm
        break;
        
      default:
        break;
    }
  }
}

CanFrame HollysysProtocol::makeCommand(double position, double velocity, double effort) {
  // 位置模式：发送目标位置
  // 使用编码器配置进行转换
  const int32_t target_pos = encoder_config_.toEncoder(position);
  
  // 设置目标位置 (0x607A)
  return sdoWrite(SDO_W4, TARGET_POSITION, 0x00, target_pos);
}

CanFrame HollysysProtocol::sdoWrite(uint8_t cmd, uint16_t index, uint8_t sub_index, int32_t data) {
  CanFrame f;
  f.id = 0x600 + canopen_id_;
  f.data[0] = cmd;
  f.data[1] = static_cast<uint8_t>(index & 0xFF);
  f.data[2] = static_cast<uint8_t>((index >> 8) & 0xFF);
  f.data[3] = sub_index;
  f.data[4] = static_cast<uint8_t>(data & 0xFF);
  f.data[5] = static_cast<uint8_t>((data >> 8) & 0xFF);
  f.data[6] = static_cast<uint8_t>((data >> 16) & 0xFF);
  f.data[7] = static_cast<uint8_t>((data >> 24) & 0xFF);
  return f;
}

CanFrame HollysysProtocol::sdoRead(uint16_t index, uint8_t sub_index) {
  CanFrame f;
  f.id = 0x600 + canopen_id_;
  f.data[0] = SDO_READ;
  f.data[1] = static_cast<uint8_t>(index & 0xFF);
  f.data[2] = static_cast<uint8_t>((index >> 8) & 0xFF);
  f.data[3] = sub_index;
  f.data[4] = 0;
  f.data[5] = 0;
  f.data[6] = 0;
  f.data[7] = 0;
  return f;
}

std::vector<CanFrame> HollysysProtocol::makeInitSequence() {
  std::vector<CanFrame> seq;
  
  // 1. 设置位置模式 (0x6060 = 1)
  seq.push_back(sdoWrite(SDO_W1, MODES_OF_OPERATION, 0x00, 0x01));
  
  // 2. 设置速度 (0x6081)，默认 500 (单位：0.1 rpm)
  seq.push_back(sdoWrite(SDO_W4, PROFILE_VELOCITY, 0x00, 500));
  
  // 3. 使能电机：控制字 0x6040 = 0x0F (Shutdown -> Switch On -> Enable Operation)
  seq.push_back(sdoWrite(SDO_W2, CONTROL_WORD, 0x00, 0x06));   // Shutdown
  seq.push_back(sdoWrite(SDO_W2, CONTROL_WORD, 0x00, 0x07));   // Switch On
  seq.push_back(sdoWrite(SDO_W2, CONTROL_WORD, 0x00, 0x0F));   // Enable Operation
  
  return seq;
}

std::vector<CanFrame> HollysysProtocol::makeHomingSequence() {
  std::vector<CanFrame> seq;
  
  // 1. 设置回零模式 (0x6060 = 6)
  seq.push_back(sdoWrite(SDO_W1, MODES_OF_OPERATION, 0x00, 0x06));
  
  // 2. 设置回零方法 (0x6098 = 17: 向下找下限位)
  seq.push_back(sdoWrite(SDO_W1, 0x6098, 0x00, 17));
  
  // 3. 启动回零：控制字 bit4 = 1
  seq.push_back(sdoWrite(SDO_W2, CONTROL_WORD, 0x00, 0x1F));
  
  return seq;
}

}  // namespace motor_can_hw
