# motor_can_hw

ROS 2 Control hardware interface for CAN-based multi-protocol motors.

## 概述

本包是基于 **ros2_control** 的硬件接口插件，支持在单个 CAN 总线上控制多种品牌/协议的电机（使用 SocketCAN）。

**核心特性：**
- ✅ 单 CAN 总线，多电机协议共存
- ✅ 协议完全解耦（TMotor / Maxon / Elmo，可扩展）
- ✅ 标准 ros2_control 接口（position/velocity/effort）
- ✅ 单电机故障隔离，互不影响
- ✅ 最小可运行模板，开箱即用

---

## 架构设计

```
controller_manager
        │
        ▼
MotorHardwareInterface   (ros2_control 插件)
        │
        ▼
   MotorManager          (多电机管理)
        │
        ▼
 Protocol Instances      (TMotor/Maxon/Elmo...)
        │
        ▼
     CAN Bus (socketcan)
```

**设计原则：**
- CAN 层只负责收发，不解析协议
- 每个电机独立协议实例
- 新增协议只需添加文件，无需修改核心代码

---

## 快速开始

### 1. 编译安装

```bash
cd ~/ros2_ws
colcon build --packages-select motor_can_hw --symlink-install
source install/setup.bash
```

### 2. 本地验证（无需 ROS 2）

如果你想在没有 ROS 2 环境的机器上验证核心逻辑：

```bash
cd ~/ros2_ws/src/motor_can_hw  # 进入包目录
cmake -S standalone -B build
cmake --build build -j
./build/motor_can_hw_smoketest
```

输出 `smoketest ok (sent=2)` 表示核心代码可正常编译运行。

### 3. 配置 URDF

在机器人 URDF 中添加 `ros2_control` 标签：

```xml
<ros2_control name="motor_can_system" type="system">
  <hardware>
    <plugin>motor_can_hw/MotorHardware</plugin>
    <param name="can_interface">can0</param>
  </hardware>
  
  <joint name="joint1">
    <command_interface name="position"/>
    <command_interface name="velocity"/>
    <command_interface name="effort"/>
    <state_interface name="position"/>
    <state_interface name="velocity"/>
    <state_interface name="effort"/>
    <param name="can_id">0x01</param>
    <param name="type">TMotor</param>
    <param name="reduction">9.0</param>
  </joint>
  
  <joint name="joint2">
    <command_interface name="position"/>
    <command_interface name="velocity"/>
    <command_interface name="effort"/>
    <state_interface name="position"/>
    <state_interface name="velocity"/>
    <state_interface name="effort"/>
    <param name="can_id">0x02</param>
    <param name="type">Maxon</param>
    <param name="reduction">100.0</param>
  </joint>
</ros2_control>
```

### 4. 启动 CAN 接口

```bash
sudo ip link set can0 type can bitrate 1000000
sudo ip link set can0 up
```

### 5. 启动系统

```bash
ros2 launch my_robot robot_bringup.launch.py
```

详细 launch 文件配置见 [ROS 2 使用指南](../../docs/ROS2_USAGE_GUIDE.md)。

---

## 支持的协议

当前已实现（示例）：
- **TMotor**：`src/protocol/tmotor_protocol.cpp`
- **Maxon**：`src/protocol/maxon_protocol.cpp`
- **Elmo**：`src/protocol/elmo_protocol.cpp`
- **Hollysys（和利时）**：`src/protocol/hollysys_protocol.cpp`
- **Ti5CRA**：`src/protocol/ti5cra_protocol.cpp`

> ⚠️ 现有协议实现仅为**演示框架**，实际字节布局需根据电机厂商文档修改。

**添加新协议**：参见 [如何添加新协议](../../docs/HOW_TO_ADD_PROTOCOL.md)（5 步完成扩展）。

---

## 文档导航

| 文档 | 说明 |
|------|------|
| [ROS2_USAGE_GUIDE.md](../../docs/ROS2_USAGE_GUIDE.md) | ROS 2 环境完整使用流程（编译/配置/启动/调试） |
| [HOW_TO_ADD_PROTOCOL.md](../../docs/HOW_TO_ADD_PROTOCOL.md) | 如何适配新电机协议（含完整代码示例） |
| [config/motors.yaml](config/motors.yaml) | 配置文件示例（仅供参考，实际通过 URDF 传参） |

---

## 项目结构

```
motor_can_hw/
├── include/motor_can_hw/
│   ├── can_interface.hpp          # CAN 抽象接口
│   ├── socket_can_interface.hpp   # SocketCAN 实现
│   ├── motor_manager.hpp          # 多电机管理器
│   ├── motor_hw.hpp               # ros2_control 硬件接口
│   └── protocol/
│       ├── motor_protocol.hpp     # 协议基类
│       ├── tmotor_protocol.hpp
│       ├── maxon_protocol.hpp
│       └── elmo_protocol.hpp
├── src/
│   ├── motor_hw.cpp
│   ├── motor_manager.cpp
│   ├── socket_can_interface.cpp
│   └── protocol/                  # 各协议实现
├── config/
│   └── motors.yaml                # 配置示例
├── CMakeLists.txt
├── package.xml
└── plugin.xml                     # pluginlib 插件描述
```

---

## 设计原则

✅ **CAN 层不解析协议**：`CanInterface` 只负责收发原始帧  
✅ **一个电机 = 一个协议实例**：每个电机独立管理  
✅ **协议 bug 不影响其他电机**：故障隔离  
✅ **单电机掉线不拖死系统**：超时检测与恢复  
✅ **可扩展新协议**：只需添加文件，无需修改核心代码

---

## 常见问题

### Q1：CAN 接口打开失败

**错误**：`Failed to open CAN socket`

**解决**：
```bash
# 检查接口状态
ip link show can0

# 启动接口
sudo ip link set can0 type can bitrate 1000000
sudo ip link set can0 up
```

### Q2：电机无响应

**检查清单**：
1. CAN ID 是否匹配（使用 `candump can0` 查看实际流量）
2. 协议类型是否正确（`type` 参数）
3. 电机是否上电且使能
4. 波特率是否一致（默认 1Mbps）

### Q3：如何调试协议解析

```bash
# 实时查看 CAN 流量
candump can0

# 启用详细日志
ros2 run controller_manager ros2_control_node \
  --ros-args --log-level motor_can_hw:=debug
```

### Q4：支持多 CAN 总线吗？

支持。在 URDF 中创建多个 `<ros2_control>` 实例，每个指定不同的 `can_interface` 参数。

---

## 性能指标

- **控制频率**：100-1000 Hz（取决于 `controller_manager` 配置）
- **延迟**：< 1ms（典型值，非实时内核）
- **并发电机数**：理论无限制，实际受 CAN 总线带宽限制（1Mbps 约支持 10-20 个电机@1kHz）

**优化建议**：
- 使用实时内核（PREEMPT_RT）
- 提高进程优先级（`chrt -f 90`）
- 使用 CAN FD（需硬件支持）

---

## 许可证

Apache-2.0

