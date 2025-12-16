# Hollysys 和 Ti5CRA 电机协议集成说明

本文档说明如何在 `motor_can_hw` 框架中使用 Hollysys（和利时）和 Ti5CRA 电机协议。

---

## 协议概览

### Hollysys 电机（和利时）

- **协议标准**: CANopen CiA 402
- **通信方式**: SDO (Service Data Object)
- **CAN ID 规则**: 
  - 发送: `0x600 + CANopen_ID`
  - 接收: `0x580 + CANopen_ID`
- **控制范围**: -46cm ~ 0cm
- **单位转换**: 10000 脉冲 = 1 圈 = 4cm
- **特性**: 
  - 支持回零功能（方式17：向下找下限位）
  - 位置精度阈值 0.3cm
  - 完整 CANopen 状态机

### Ti5CRA 电机

- **协议标准**: Ti5CRA 自定义协议
- **通信方式**: 功能码 + 数据帧
- **CAN ID**: 用户指定（单字节）
- **帧格式**: `[0xAA][功能码][数据4字节][速度][0x55]`
- **控制范围**: 5° ~ 80°
- **编码器分辨率**: 262144 (2^18) / 圈
- **特性**:
  - 超速保护（> 8 RPM 自动急停）
  - 位置精度阈值 0.5°
  - 支持自定义零点标定

---

## URDF 配置示例

### Hollysys 电机配置

```xml
<ros2_control name="hollysys_system" type="system">
  <hardware>
    <plugin>motor_can_hw/MotorHardware</plugin>
    <param name="can_interface">can0</param>
  </hardware>
  
  <joint name="lift_joint">
    <command_interface name="position"/>
    <command_interface name="velocity"/>
    <state_interface name="position"/>
    <state_interface name="velocity"/>
    <param name="can_id">0x01</param>
    <param name="type">Hollysys</param>
    <param name="reduction">1.0</param>
  </joint>
</ros2_control>
```

**参数说明**：
- `can_id`: CANopen 节点 ID（0x01~0x7F），框架会自动计算 SDO ID
- `type`: 固定为 `Hollysys` 或 `hollysys`
- 位置单位：厘米（cm）

### Ti5CRA 电机配置

```xml
<ros2_control name="ti5cra_system" type="system">
  <hardware>
    <plugin>motor_can_hw/MotorHardware</plugin>
    <param name="can_interface">can0</param>
  </hardware>
  
  <joint name="pitch_joint">
    <command_interface name="position"/>
    <command_interface name="velocity"/>
    <state_interface name="position"/>
    <state_interface name="velocity"/>
    <param name="can_id">0x10</param>
    <param name="type">Ti5cra</param>
    <param name="reduction">1.0</param>
  </joint>
</ros2_control>
```

**参数说明**：
- `can_id`: Ti5CRA CAN ID（0x01~0xFF）
- `type`: 固定为 `Ti5cra`、`ti5cra` 或 `Ti5CRA`
- 位置单位：度（degree）
- 速度单位：RPM

---

## 协议实现细节

### Hollysys 协议关键点

1. **初始化序列** (`makeInitSequence()`)：
   - 设置位置模式（0x6060 = 1）
   - 设置速度（0x6081）
   - 使能电机（控制字：Shutdown → Switch On → Enable Operation）

2. **位置控制**：
   - 厘米 → 脉冲：`pulse = cm / 4.0 * 10000`
   - 发送 SDO 写命令到 0x607A（目标位置）

3. **反馈解析**：
   - 监听 0x580 + ID 的 SDO 响应
   - 解析 0x6063（位置实际值）和 0x606C（速度实际值）

### Ti5CRA 协议关键点

1. **帧格式**：
   ```
   [0xAA][0x58][位置32位][速度8位][0x55]
   ```
   - 0x58：同时设置位置和速度
   - 位置：角度 → 编码器值 = `deg / 360.0 * 262144`

2. **速度限制**：
   - 最大 5 RPM（协议单位 0.1 RPM，值 50）
   - 超过自动限幅

3. **特殊命令**：
   - 急停：功能码 0x02
   - 设置零点：功能码 0x53

---

## 使用示例

### 1. 基本位置控制

```bash
# Hollysys 电机：移动到 -20cm
ros2 topic pub /hollysys_controller/commands std_msgs/msg/Float64MultiArray \
  "data: [-20.0]"

# Ti5CRA 电机：移动到 45°
ros2 topic pub /ti5cra_controller/commands std_msgs/msg/Float64MultiArray \
  "data: [45.0]"
```

### 2. 查看状态

```bash
# 查看关节状态
ros2 topic echo /joint_states
```

### 3. 调试

```bash
# 查看 CAN 流量
candump can0

# Hollysys 电机 SDO 通信示例
# 发送: 0x601 [23 7A 60 00 XX XX XX XX]  # 设置位置
# 接收: 0x581 [60 7A 60 00 00 00 00 00]  # 确认

# Ti5CRA 电机通信示例
# 发送: 0x10 [AA 58 XX XX XX XX VV 55]   # 设置位置+速度
# 接收: 0x10 [AA 08 XX XX XX XX 00 55]   # 位置反馈
```

---

## 常见问题

### Q1：Hollysys 电机不响应

**检查清单**：
1. CAN ID 是否正确（0x01~0x7F）
2. 是否完成初始化序列（需发送使能命令）
3. 使用 `candump` 查看是否收到 0x580+ID 的 SDO 响应
4. 检查电机是否处于 Operation Enabled 状态

**解决**：
```bash
# 查看完整 SDO 通信
candump can0 | grep "581\|601"
```

### Q2：Ti5CRA 电机响应慢

**原因**：Ti5CRA 协议需要等待位置到位（容差 0.5°）。

**优化**：
- 降低位置精度要求
- 提高速度设置（但不超过 5 RPM）

### Q3：如何实现 Hollysys 回零？

Hollysys 协议支持 CANopen 标准回零（Homing Mode 6，方式 17）：

```cpp
// 在初始化时调用
auto homing_seq = hollysys_protocol->makeHomingSequence();
for (const auto& frame : homing_seq) {
  can_interface->send(frame);
}
```

### Q4：Ti5CRA 零点如何设置？

```cpp
// 当电机移动到零点位置后
auto zero_cmd = ti5cra_protocol->makeSetZeroCommand();
can_interface->send(zero_cmd);
```

---

## 性能参数

### Hollysys 电机

- **响应时间**: < 50ms（SDO 往返）
- **位置精度**: 0.3cm
- **最大速度**: 取决于 Profile Velocity 设置（默认 50 = 5 RPM）

### Ti5CRA 电机

- **响应时间**: < 20ms
- **位置精度**: 0.5°
- **最大速度**: 5 RPM（硬限制）
- **超速保护**: > 8 RPM 自动急停

---

## 扩展开发

### 添加新的 CANopen 电机（类似 Hollysys）

1. 创建新协议类继承 `MotorProtocol`
2. 实现 SDO 通信逻辑
3. 参考 `hollysys_protocol.cpp` 中的对象字典定义

### 添加新的自定义协议电机（类似 Ti5CRA）

1. 分析电机 CAN 帧格式
2. 实现帧编解码函数
3. 定义功能码枚举

---

## 参考资料

- [CANopen CiA 402 规范](https://www.can-cia.org/can-knowledge/canopen/cia402/)
- [motor_lift_sdk 源码](../../../motor_lift_sdk/)
- [motor_pitch_sdk 源码](../../../motor_pitch_sdk/)
- [HOW_TO_ADD_PROTOCOL.md](./HOW_TO_ADD_PROTOCOL.md)
