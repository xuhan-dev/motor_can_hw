# 如何适配新的电机协议

本文档说明如何在现有模板基础上添加自定义电机协议（如 ODrive、MIT Cheetah 等）。

---

## 整体流程（3 步）

1. **创建协议类**：继承 `MotorProtocol`，实现 `parse()` 和 `makeCommand()`
2. **注册协议类型**：在 `MotorManager::makeProtocolByType()` 添加工厂分支
3. **编译/配置**：修改 `CMakeLists.txt` 和 YAML 配置

---

## 步骤 1：创建协议头文件

在 `src/motor_can_hw/include/motor_can_hw/protocol/` 下新建 `xxx_protocol.hpp`（例如 `odrive_protocol.hpp`）：

```cpp
#pragma once

#include "motor_can_hw/protocol/motor_protocol.hpp"

namespace motor_can_hw {

class OdriveProtocol final : public MotorProtocol {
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
```

**关键点**：
- 继承 `MotorProtocol` 并实现 2 个纯虚函数
- 内部存储解析后的状态（position/velocity/effort）
- 只处理协议编解码，**不处理 CAN 收发**

---

## 步骤 2：实现协议源文件

在 `src/motor_can_hw/src/protocol/` 下新建 `odrive_protocol.cpp`：

```cpp
#include "motor_can_hw/protocol/odrive_protocol.hpp"

#include <cstring>

namespace motor_can_hw {

void OdriveProtocol::parse(const CanFrame& frame) {
  // 根据 ODrive CAN 协议文档解析 frame.data[0..7]
  // 示例（需替换为真实协议）：
  float pos = 0.0f, vel = 0.0f;
  std::memcpy(&pos, &frame.data[0], sizeof(float));
  std::memcpy(&vel, &frame.data[4], sizeof(float));
  position_ = static_cast<double>(pos);
  velocity_ = static_cast<double>(vel);
  effort_ = 0.0;  // ODrive 可能不直接回传力矩
}

CanFrame OdriveProtocol::makeCommand(double position, double velocity, double effort) {
  CanFrame f;
  // 根据 ODrive CAN 协议文档打包命令
  // 示例（需替换为真实协议）：
  float pos_cmd = static_cast<float>(position);
  float vel_cmd = static_cast<float>(velocity);
  std::memcpy(&f.data[0], &pos_cmd, sizeof(float));
  std::memcpy(&f.data[4], &vel_cmd, sizeof(float));
  return f;
}

}  // namespace motor_can_hw
```

**关键点**：
- `parse()`：从 `CanFrame` 解码反馈数据，更新内部状态
- `makeCommand()`：从控制量编码出 `CanFrame`（CAN ID 由调用方填充）
- 字节序、数据格式、缩放因子等需严格对照电机厂商文档

---

## 步骤 3：注册协议工厂

编辑 `src/motor_can_hw/src/motor_manager.cpp`，在 `makeProtocolByType()` 函数添加新分支：

```cpp
#include "motor_can_hw/protocol/odrive_protocol.hpp"  // 新增

static std::unique_ptr<MotorProtocol> makeProtocolByType(const std::string& type) {
  if (type == "TMotor" || type == "tmotor") {
    return std::make_unique<TMotorProtocol>();
  }
  if (type == "Maxon" || type == "maxon") {
    return std::make_unique<MaxonProtocol>();
  }
  if (type == "Elmo" || type == "elmo") {
    return std::make_unique<ElmoProtocol>();
  }
  // 新增 ODrive
  if (type == "ODrive" || type == "odrive") {
    return std::make_unique<OdriveProtocol>();
  }
  throw std::runtime_error("Unknown motor protocol type: " + type);
}
```

---

## 步骤 4：更新 CMakeLists.txt

编辑 `src/motor_can_hw/CMakeLists.txt`，把新协议源文件添加到编译目标：

```cmake
add_library(motor_can_hw SHARED
  src/motor_manager.cpp
  src/socket_can_interface.cpp
  src/protocol/tmotor_protocol.cpp
  src/protocol/maxon_protocol.cpp
  src/protocol/elmo_protocol.cpp
  src/protocol/odrive_protocol.cpp  # 新增
  src/motor_hw.cpp
)
```

同样修改 `standalone/CMakeLists.txt`（如需本地冒烟测试）：

```cmake
add_executable(motor_can_hw_smoketest
  ${CMAKE_CURRENT_LIST_DIR}/main.cpp
  ${PKG_DIR}/src/motor_manager.cpp
  ${PKG_DIR}/src/protocol/tmotor_protocol.cpp
  ${PKG_DIR}/src/protocol/maxon_protocol.cpp
  ${PKG_DIR}/src/protocol/elmo_protocol.cpp
  ${PKG_DIR}/src/protocol/odrive_protocol.cpp  # 新增
)
```

---

## 步骤 5：配置文件（示例）

在 `config/motors.yaml` 或 URDF 的 `ros2_control` 标签里指定协议类型：

```yaml
hardware:
  can_interface: can0
  motors:
    - name: joint1
      can_id: 0x01
      type: ODrive      # 使用新协议
      reduction: 9.0
    - name: joint2
      can_id: 0x02
      type: TMotor
      reduction: 6.0
```

或在 URDF 中：

```xml
<joint name="joint1">
  <param name="can_id">0x01</param>
  <param name="type">ODrive</param>
  <param name="reduction">9.0</param>
</joint>
```

---

## 验证流程

### 1. 本地验证（无需 ROS 2）

修改 `standalone/main.cpp`，添加你的协议：

```cpp
cfgs.push_back(MotorConfig{"joint3", 0x03, "ODrive", 10.0});
```

重新编译运行：

```bash
cmake -S standalone -B build
cmake --build build -j
./build/motor_can_hw_smoketest
```

### 2. ROS 2 验证

在 ROS 2 工作区编译：

```bash
colcon build --packages-select motor_can_hw
source install/setup.bash
```

通过 `ros2 control` 工具链加载插件并运行。

---

## 常见问题

### Q1：CAN ID 如何分配？

每个电机实例有独立的 CAN ID，由配置文件指定。协议类只负责编解码，ID 由 `MotorManager` 在收发时填充/匹配。

### Q2：不同协议帧格式长度不同怎么办？

目前 `CanFrame` 固定 8 字节。如需 CAN FD（最大 64 字节），可修改 `can_interface.hpp` 中的 `data` 数组大小，并在 `SocketCanInterface` 中适配。

### Q3：协议需要多帧通信（SDO/配置）？

当前模板仅演示单帧实时控制。多帧通信需在协议类内维护状态机，并在 `MotorManager::read()` 中处理多次 `parse()` 调用。

### Q4：如何调试协议解析？

在 `parse()` / `makeCommand()` 中加日志：

```cpp
#include <iostream>
void OdriveProtocol::parse(const CanFrame& frame) {
  std::cout << "Recv ID=" << std::hex << frame.id
            << " data=[" << std::hex;
  for (int i = 0; i < 8; ++i) std::cout << (int)frame.data[i] << " ";
  std::cout << "]\n";
  // ...
}
```

或使用 `candump can0` 查看总线原始流量。

---

## 设计原则（复习）

✅ **协议解耦**：每个协议一个文件，互不依赖  
✅ **CAN 层透明**：`CanInterface` 只管收发，不解析协议  
✅ **单电机隔离**：一个电机协议出错不影响其他电机  
✅ **工厂模式扩展**：新增协议只需修改工厂函数 + 编译列表  

---

## 进阶扩展

- **异步/多线程**：在 `MotorManager` 中启动单独线程处理 CAN 收发
- **故障检测**：超时无反馈时标记电机掉线，触发安全停止
- **参数自动配置**：通过 CAN 总线读取电机 ID/类型，自动识别协议
- **日志/诊断**：集成 ROS 2 diagnostics，实时上报电机状态

---

**完整示例**见仓库 `src/motor_can_hw/` 下现有的 `TMotor`/`Maxon`/`Elmo` 协议实现。
