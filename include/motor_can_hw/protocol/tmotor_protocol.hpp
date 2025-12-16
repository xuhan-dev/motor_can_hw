#pragma once

#include "motor_can_hw/protocol/motor_protocol.hpp"

namespace motor_can_hw {

class TMotorProtocol final : public MotorProtocol {
public:
  void parse(const CanFrame& frame) override;
  CanFrame makeCommand(double position, double velocity, double effort) override;

  double position() const { return position_; }
  double velocity() const { return velocity_; }
  double effort() const { return effort_; }

private:
  double position_{0.0};
  double velocity_{0.0};
  double effort_{0.0};
};

}  // namespace motor_can_hw
