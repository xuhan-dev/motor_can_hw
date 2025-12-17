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
  /**
   * @param can_id 电机 CAN ID
   * @param config 编码器配置（可选，使用默认值如果未指定）
   */
  explicit MyMotorProtocol(uint8_t can_id, const EncoderConfig& config = EncoderConfig{})
    : can_id_(can_id) {
    // 设置默认编码器配置（如果未自定义）
    if (config.resolution == 1) {
      encoder_config_.type = EncoderConfig::Type::ANGULAR;  // 或 LINEAR
      encoder_config_.resolution = 16384;  // 编码器分辨率
      encoder_config_.units_per_revolution = 360.0;  // 360°/圈 或 导程(cm/圈)
      encoder_config_.scale = 1.0;
    } else {
      encoder_config_ = config;
    }
  }
  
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
  // 示例: 假设前 4 字节是编码器原始值，后 4 字节是速度
  int32_t encoder;
  float vel;
  std::memcpy(&encoder, &frame.data[0], 4);
  std::memcpy(&vel, &frame.data[4], 4);
  
  // 使用编码器配置进行单位转换
  position_ = encoder_config_.toPhysical(encoder);
  velocity_ = static_cast<double>(vel);
}

CanFrame MyMotorProtocol::makeCommand(
    double position, double velocity, double effort) {
  CanFrame f;
  f.id = can_id_;
  
  // 使用编码器配置将物理量转换为编码器值
  int32_t encoder_cmd = encoder_config_.toEncoder(position);
  float vel_cmd = static_cast<float>(velocity);
  
  std::memcpy(&f.data[0], &encoder_cmd, 4);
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
    auto protocol = std::make_unique<MyMotorProtocol>(
      cfg.can_id,
      cfg.use_custom_encoder ? cfg.encoder_config : EncoderConfig{}
    );
    return protocol;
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

#### 基础配置（使用协议默认值）
```xml
<joint name="my_joint">
  <command_interface name="position"/>
  <state_interface name="position"/>
  <param name="can_id">0x10</param>
  <param name="type">MyMotor</param>
  <param name="reduction">1.0</param>
</joint>
```

#### 自定义编码器配置
```xml
<joint name="my_joint">
  <command_interface name="position"/>
  <state_interface name="position"/>
  <param name="can_id">0x10</param>
  <param name="type">MyMotor</param>
  <param name="reduction">1.0</param>
  
  <!-- 编码器配置（可选） -->
  <param name="encoder_type">angular</param>        <!-- angular 或 linear -->
  <param name="encoder_resolution">16384</param>    <!-- 脉冲/圈 -->
  <param name="encoder_units_per_rev">360.0</param> <!-- 360°/圈 或 导程(cm/圈) -->
  <param name="encoder_scale">1.0</param>           <!-- 缩放比例 -->
</joint>
```

**参数说明：**
- `encoder_type`: `angular`（旋转关节，单位度）或 `linear`（平移关节，单位 cm）
- `encoder_resolution`: 编码器分辨率（脉冲/圈）
- `encoder_units_per_rev`: 每圈对应的物理单位（360° 或 导程）
- `encoder_scale`: 额外的缩放系数（通常为 1.0）

---

## 协议实现要点

### 编码器配置
- 使用 `EncoderConfig` 结构体管理单位转换
- `toPhysical()`: 编码器原始值 → 物理量（度/cm）
- `toEncoder()`: 物理量 → 编码器原始值
- 支持 ANGULAR（旋转）和 LINEAR（平移）两种模式

### parse() 函数
- 从 `CanFrame::data[0..7]` 解码反馈数据
- 使用 `encoder_config_.toPhysical()` 转换编码器值
- 更新内部状态（position/velocity/effort）
- 处理字节序（大端/小端）

### makeCommand() 函数
- 使用 `encoder_config_.toEncoder()` 转换物理量
- 从控制量生成 CAN 帧
- 设置 CAN ID (`f.id`)
- 打包数据到 `f.data[0..7]`
- 应用限幅和安全检查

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
