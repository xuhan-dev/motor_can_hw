#include "motor_can_hw/protocol/tmotor_protocol.hpp"

#include <cstring>

namespace motor_can_hw {

// 最小示例：把 3 个 float(截断/粗略) 打包到 8 字节里（演示用，不代表真实 TMotor 协议）。
static void pack_i16(double v, int16_t& out, double scale) {
  const double x = v * scale;
  if (x > 32767.0) out = 32767;
  else if (x < -32768.0) out = -32768;
  else out = static_cast<int16_t>(x);
}

static double unpack_i16(int16_t v, double inv_scale) {
  return static_cast<double>(v) * inv_scale;
}

void TMotorProtocol::parse(const CanFrame& frame) {
  int16_t p = 0, v = 0, t = 0;
  std::memcpy(&p, &frame.data[0], sizeof(int16_t));
  std::memcpy(&v, &frame.data[2], sizeof(int16_t));
  std::memcpy(&t, &frame.data[4], sizeof(int16_t));
  position_ = unpack_i16(p, 1.0 / 1000.0);
  velocity_ = unpack_i16(v, 1.0 / 1000.0);
  effort_ = unpack_i16(t, 1.0 / 1000.0);
}

CanFrame TMotorProtocol::makeCommand(double position, double velocity, double effort) {
  CanFrame f;
  int16_t p = 0, v = 0, t = 0;
  pack_i16(position, p, 1000.0);
  pack_i16(velocity, v, 1000.0);
  pack_i16(effort, t, 1000.0);
  std::memcpy(&f.data[0], &p, sizeof(int16_t));
  std::memcpy(&f.data[2], &v, sizeof(int16_t));
  std::memcpy(&f.data[4], &t, sizeof(int16_t));
  return f;
}

}  // namespace motor_can_hw
