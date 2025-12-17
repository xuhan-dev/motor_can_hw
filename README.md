# motor_can_hw

基于 ROS 2 Control 的 CAN 总线多协议电机硬件接口。

## 核心特性

- ✅ 单 CAN 总线，多协议电机共存（TMotor / Maxon / Elmo / Hollysys / Ti5CRA）
- ✅ 协议解耦设计，易扩展
- ✅ 标准 ros2_control 接口
- ✅ 故障隔离，单电机异常不影响整体
- ✅ 支持虚拟 CAN 测试

## 系统架构

```
ROS 2 Controller Manager
         ↓
MotorHardwareInterface (插件)
         ↓
    MotorManager (多电机管理)
         ↓
  Protocol Instances (协议实现)
         ↓
      CAN Bus (SocketCAN)
```

## 快速开始

### 1. 编译

```bash
cd ~/ros2_ws
colcon build --packages-select motor_can_hw --symlink-install
source install/setup.bash
```

### 2. 虚拟测试（无需硬件）

```bash
cd ~/ros2_ws/src/motor_can_hw
./scripts/run_full_test.sh
```

### 3. 真实硬件

#### 配置 URDF

**基础配置**（使用协议默认值）：
```xml
<ros2_control name="motor_system" type="system">
  <hardware>
    <plugin>motor_can_hw/MotorHardware</plugin>
    <param name="can_interface">can0</param>
  </hardware>
  
  <joint name="joint1">
    <command_interface name="position"/>
    <state_interface name="position"/>
    <param name="can_id">0x01</param>
    <param name="type">Hollysys</param>
    <param name="reduction">1.0</param>
  </joint>
</ros2_control>
```

**自定义编码器配置**（适用于特殊导程/分辨率）：
```xml
<joint name="joint1">
  <command_interface name="position"/>
  <state_interface name="position"/>
  <param name="can_id">0x01</param>
  <param name="type">Hollysys</param>
  <param name="reduction">1.0</param>
  
  <!-- 编码器配置（可选，不配置则使用协议默认值） -->
  <param name="encoder_type">linear</param>         <!-- angular 或 linear -->
  <param name="encoder_resolution">10000</param>    <!-- 脉冲/圈 -->
  <param name="encoder_units_per_rev">5.0</param>   <!-- 5cm/圈导程（示例：修改默认的 4cm） -->
  <param name="encoder_scale">1.0</param>
</joint>
```

**默认编码器参数：**
- **Hollysys**: 10000 脉冲/圈, 4cm/圈导程（基于 motor_lift_sdk 实际硬件）
- **Ti5CRA**: 262144 分辨率, 360°/圈（基于 motor_pitch_sdk 实际硬件）

#### 启动 CAN

```bash
sudo ip link set can0 type can bitrate 1000000
sudo ip link set can0 up
```

#### 启动系统

```bash
ros2 launch my_robot bringup.launch.py
```

## 支持的协议

| 协议 | 类型 | 状态 |
|------|------|------|
| TMotor | 直驱电机 | ✅ |
| Maxon | 伺服电机 | ✅ |
| Elmo | 伺服驱动器 | ✅ |
| Hollysys | CANopen CiA 402 | ✅ 已验证 |
| Ti5CRA | 自定义协议 | ✅ 已验证 |

## 文档

| 文档 | 说明 |
|------|------|
| [QUICKSTART.md](docs/QUICKSTART.md) | 快速测试指南 |
| [HOW_TO_ADD_PROTOCOL.md](docs/HOW_TO_ADD_PROTOCOL.md) | 添加新协议 |
| [VCAN_TESTING_GUIDE.md](docs/VCAN_TESTING_GUIDE.md) | 虚拟 CAN 测试 |
| [HOLLYSYS_TI5CRA_PROTOCOL.md](docs/HOLLYSYS_TI5CRA_PROTOCOL.md) | Hollysys/Ti5CRA 协议详解 |
| [BUG_FIXES.md](docs/BUG_FIXES.md) | 已知问题修复 |
| [TEST_RESULTS.md](docs/TEST_RESULTS.md) | 测试结果 |

## 文档

| 文档 | 说明 |
|------|------|
| [QUICKSTART.md](docs/QUICKSTART.md) | 快速测试指南 |
| [HOW_TO_ADD_PROTOCOL.md](docs/HOW_TO_ADD_PROTOCOL.md) | 添加新协议 |
| [VCAN_TESTING_GUIDE.md](docs/VCAN_TESTING_GUIDE.md) | 虚拟 CAN 测试 |
| [HOLLYSYS_TI5CRA_PROTOCOL.md](docs/HOLLYSYS_TI5CRA_PROTOCOL.md) | Hollysys/Ti5CRA 协议详解 |
| [BUG_FIXES.md](docs/BUG_FIXES.md) | 已知问题修复 |
| [TEST_RESULTS.md](docs/TEST_RESULTS.md) | 测试结果 |

## 常见问题

### CAN 接口打开失败
```bash
sudo ip link set can0 type can bitrate 1000000
sudo ip link set can0 up
```

### 电机无响应
- 检查 CAN ID 配置：`candump can0`
- 检查协议类型参数
- 确认电机上电且使能
- 验证波特率一致

### 调试协议
```bash
# 实时监控 CAN
candump can0

# 启用详细日志
ros2 run controller_manager ros2_control_node --ros-args --log-level motor_can_hw:=debug
```

## 许可证

Apache-2.0

