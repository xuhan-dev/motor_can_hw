#include "motor_can_hw/motor_manager.hpp"

#include <cassert>
#include <cstring>
#include <deque>
#include <iostream>
#include <memory>
#include <vector>

using motor_can_hw::CanFrame;
using motor_can_hw::CanInterface;
using motor_can_hw::MotorConfig;
using motor_can_hw::MotorManager;

namespace {

class FakeCan final : public CanInterface {
public:
  bool send(const CanFrame& frame) override {
    sent_.push_back(frame);
    return true;
  }

  bool receive(CanFrame& frame) override {
    if (rx_.empty()) {
      return false;
    }
    frame = rx_.front();
    rx_.pop_front();
    return true;
  }

  void pushRx(const CanFrame& f) { rx_.push_back(f); }
  const std::vector<CanFrame>& sent() const { return sent_; }

private:
  std::deque<CanFrame> rx_;
  std::vector<CanFrame> sent_;
};

}  // namespace

int main() {
  auto fake = std::make_unique<FakeCan>();
  auto* fake_ptr = fake.get();
  MotorManager mgr(std::move(fake));

  std::vector<MotorConfig> cfgs;
  cfgs.push_back(MotorConfig{"joint1", 0x01, "TMotor", 9.0});
  cfgs.push_back(MotorConfig{"joint2", 0x02, "Maxon", 100.0});
  mgr.configure(cfgs);

  // 模拟收到 joint1 的回传
  CanFrame fb;
  fb.id = 0x01;
  // 位置=1.0, 速度=2.0, 力矩=3.0（协议示例缩放 1000）
  const int16_t p = 1000, v = 2000, t = 3000;
  std::memcpy(&fb.data[0], &p, sizeof(int16_t));
  std::memcpy(&fb.data[2], &v, sizeof(int16_t));
  std::memcpy(&fb.data[4], &t, sizeof(int16_t));
  fake_ptr->pushRx(fb);

  mgr.read();
  assert(mgr.motors().size() == 2);
  assert(mgr.motors()[0].name == "joint1");
  assert(mgr.motors()[0].position > 0.99 && mgr.motors()[0].position < 1.01);

  // 下发命令
  mgr.motors()[0].cmd_position = 4.0;
  mgr.motors()[0].cmd_velocity = 5.0;
  mgr.motors()[0].cmd_effort = 6.0;
  mgr.write();

  const auto& sent = fake_ptr->sent();
  assert(!sent.empty());
  assert(sent[0].id == 0x01);

  std::cout << "smoketest ok (sent=" << sent.size() << ")\n";
  return 0;
}
