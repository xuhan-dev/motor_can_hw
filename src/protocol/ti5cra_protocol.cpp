#include "motor_can_hw/protocol/ti5cra_protocol.hpp"

#include <cstring>
#include <cmath>

namespace motor_can_hw {

// Ti5CRA 编码器分辨率常量
static constexpr int32_t POSITION_ENCODER_RESOLUTION = 262144;  // 2^18
static constexpr float DEGREES_PER_CIRCLE = 360.0f;

Ti5craProtocol::Ti5craProtocol(uint8_t can_id) : can_id_(can_id) {}

void Ti5craProtocol::parse(const CanFrame& frame) {
  // Ti5CRA 协议：帧头 0xAA，帧尾 0x55
  if (frame.data[0] != FRAME_HEAD || frame.data[7] != FRAME_TAIL) {
    return;
  }

  const uint8_t func_code = frame.data[1];
  
  switch (func_code) {
    case GET_POSITION: {
      // 位置反馈：data[2..5] = 32位编码器值
      int32_t encoder = 0;
      std::memcpy(&encoder, &frame.data[2], sizeof(int32_t));
      position_ = encoderToDeg(encoder);
      break;
    }
    case GET_VELOCITY: {
      // 速度反馈：data[2..5] = 32位速度值 (单位：0.01 RPM)
      int32_t vel_raw = 0;
      std::memcpy(&vel_raw, &frame.data[2], sizeof(int32_t));
      velocity_ = static_cast<double>(vel_raw) * 0.01;  // 转为 RPM
      break;
    }
    default:
      break;
  }
}

CanFrame Ti5craProtocol::makeCommand(double position, double velocity, double effort) {
  CanFrame f;
  f.id = can_id_;
  
  // 同时设置位置和速度 (功能码 0x58)
  f.data[0] = FRAME_HEAD;
  f.data[1] = SET_POSITION_AND_VELOCITY;
  
  // 位置：度 -> 编码器值
  const int32_t target_pos = degToEncoder(position);
  std::memcpy(&f.data[2], &target_pos, sizeof(int32_t));
  
  // 速度：RPM -> 0.1 RPM (Ti5CRA 速度单位)
  const uint8_t vel_cmd = static_cast<uint8_t>(std::abs(velocity) * 10.0);
  f.data[6] = (vel_cmd > 50) ? 50 : vel_cmd;  // 限制最大 5 RPM
  
  f.data[7] = FRAME_TAIL;
  
  return f;
}

CanFrame Ti5craProtocol::makeSetZeroCommand() {
  CanFrame f;
  f.id = can_id_;
  f.data[0] = FRAME_HEAD;
  f.data[1] = SET_POSITION_OFFSET;
  f.data[2] = 0;
  f.data[3] = 0;
  f.data[4] = 0;
  f.data[5] = 0;
  f.data[6] = 0;
  f.data[7] = FRAME_TAIL;
  return f;
}

CanFrame Ti5craProtocol::makeStopCommand() {
  CanFrame f;
  f.id = can_id_;
  f.data[0] = FRAME_HEAD;
  f.data[1] = SET_STOP;
  f.data[2] = 0;
  f.data[3] = 0;
  f.data[4] = 0;
  f.data[5] = 0;
  f.data[6] = 0;
  f.data[7] = FRAME_TAIL;
  return f;
}

int32_t Ti5craProtocol::degToEncoder(double deg) const {
  // 角度 -> 编码器值
  return static_cast<int32_t>(deg / DEGREES_PER_CIRCLE * POSITION_ENCODER_RESOLUTION);
}

double Ti5craProtocol::encoderToDeg(int32_t enc) const {
  // 编码器值 -> 角度
  return static_cast<double>(enc) * DEGREES_PER_CIRCLE / POSITION_ENCODER_RESOLUTION;
}

uint8_t Ti5craProtocol::calculateChecksum(const uint8_t* data, size_t len) const {
  uint8_t sum = 0;
  for (size_t i = 0; i < len; ++i) {
    sum += data[i];
  }
  return sum;
}

}  // namespace motor_can_hw
