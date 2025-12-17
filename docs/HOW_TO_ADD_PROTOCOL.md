# 如何添加新电机协议

## 5 步完成扩展

### 步骤 1: 创建协议头文件

`include/motor_can_hw/protocol/mymotor_protocol.hpp`

```cpp
#pragma once
#include "motor_can_hw/protocol/motor_protocol.hpp"

namespace motor_can_hw {

class MyMotorProtocol : public MotorProtocol {
public:
  explicit MyMotorProtocol(uint8_t can_id) : can_id_(can_id) {}
  
  void parse(const CanFrame& frame) override;
  CanFrame makeCommand(double position, double velocity, double effort) override;
  
  double position() const { return position_; }
  double velocity() const { return velocity_; }
  double effort() const { return effort_; }

private:
  uint8_t can_id_;
  double position_{0.0};
  double velocity_{0.0};
  double effort_{0.0};
};

}
```

---

### 步骤 2: 实现协议源文件

`src/protocol/mymotor_protocol.cpp`

```cpp
#include "motor_can_hw/protocol/mymotor_protocol.hpp"
#include <cstring>

namespace motor_can_hw {

void MyMotorProtocol::parse(const CanFrame& frame) {
  // 根据厂商协议文档解析反馈帧
  // 示例: 假设前 4 字节是位置，后 4 字节是速度
  float pos, vel;
  std::memcpy(&pos, &frame.data[0], 4);
  std::memcpy(&vel, &frame.data[4], 4);
  
  position_ = static_cast<double>(pos);
  velocity_ = static_cast<double>(vel);
}

CanFrame MyMotorProtocol::makeCommand(
    double position, double velocity, double effort) {
  CanFrame f;
  f.id = can_id_;
  
  // 根据厂商协议文档打包命令帧
  float pos_cmd = static_cast<float>(position);
  float vel_cmd = static_cast<float>(velocity);
  std::memcpy(&f.data[0], &pos_cmd, 4);
  std::memcpy(&f.data[4], &vel_cmd, 4);
  
  return f;
}

}
```

---

### 步骤 3: 注册协议工厂

编辑 `src/motor_manager.cpp`

```cpp
// 1. 添加头文件
#include "motor_can_hw/protocol/mymotor_protocol.hpp"

// 2. 在 makeProtocolByType() 添加分支
std::unique_ptr<MotorProtocol> MotorManager::makeProtocolByType(
    const MotorConfig& cfg) {
  // ... 现有代码 ...
  
  if (cfg.type == "MyMotor" || cfg.type == "mymotor") {
    return std::make_unique<MyMotorProtocol>(cfg.can_id);
  }
  
  throw std::runtime_error("Unknown motor type: " + cfg.type);
}
```

---

### 步骤 4: 更新 CMakeLists.txt

```cmake
add_library(${PROJECT_NAME} SHARED
  # ... 现有文件 ...
  src/protocol/mymotor_protocol.cpp  # 新增
)
```

---

### 步骤 5: 配置 URDF

```xml
<joint name="my_joint">
  <command_interface name="position"/>
  <state_interface name="position"/>
  <param name="can_id">0x10</param>
  <param name="type">MyMotor</param>
  <param name="reduction">1.0</param>
</joint>
```

---

## 协议实现要点

### parse() 函数
- 从 `CanFrame::data[0..7]` 解码反馈数据
- 更新内部状态（position/velocity/effort）
- 处理字节序（大端/小端）
- 应用单位转换和减速比

### makeCommand() 函数
- 从控制量生成 CAN 帧
- 设置 CAN ID (`f.id`)
- 打包数据到 `f.data[0..7]`
- 应用单位转换和限幅

---

## 调试技巧

### 1. 查看 CAN 流量
```bash
candump can0
```

### 2. 启用详细日志
```cpp
// parse() 中添加
RCLCPP_DEBUG(rclcpp::get_logger("mymotor"), 
  "Parsed: pos=%.3f vel=%.3f", position_, velocity_);
```

### 3. 对比厂商工具
- 用厂商软件发送命令
- 用 `candump` 抓包
- 对比自己实现的帧格式

---

## 示例: CANopen CiA 402

参考 `src/protocol/hollysys_protocol.cpp`：
- SDO 通信（0x600/0x580）
- 对象字典访问
- 状态机管理

## 示例: 自定义协议

参考 `src/protocol/ti5cra_protocol.cpp`：
- 自定义帧头/帧尾
- 功能码分发
- 编码器转换
