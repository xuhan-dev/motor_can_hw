# ROS 2 使用指南

本文档说明如何在 ROS 2 环境中编译、配置和运行 `motor_can_hw` 硬件插件。

---

## 前置条件

- **ROS 2** (Humble/Iron/Jazzy 或更新版本)
- **ros2_control** 及相关包
- **SocketCAN** 支持（Linux 内核已集成）
- **CAN 硬件**（USB-CAN 适配器或板载 CAN 接口）

---

## 1. 编译安装

### 克隆仓库到工作区

```bash
mkdir -p ~/ros2_ws/src
cd ~/ros2_ws/src
# 假设当前仓库已经在此处
```

### 编译

```bash
cd ~/ros2_ws
source /opt/ros/humble/setup.bash  # 或 iron/jazzy
colcon build --packages-select motor_can_hw --symlink-install
source install/setup.bash
```

编译成功后会生成：
- 硬件插件库：`install/motor_can_hw/lib/libmotor_can_hw.so`
- 插件描述文件：`install/motor_can_hw/share/motor_can_hw/plugin.xml`

---

## 2. 配置 URDF

在机器人的 URDF 文件中添加 `ros2_control` 标签，指定使用 `motor_can_hw` 插件。

### 完整示例（minimal_robot.urdf.xacro）

```xml
<?xml version="1.0"?>
<robot xmlns:xacro="http://www.ros.org/wiki/xacro" name="my_robot">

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

  <!-- 机器人物理模型（link/joint）略 -->

</robot>
```

### 参数说明

| 参数 | 位置 | 说明 |
|------|------|------|
| `plugin` | `<hardware>` | 插件类名，固定为 `motor_can_hw/MotorHardware` |
| `can_interface` | `<hardware>` | CAN 接口名称（如 `can0`、`can1`） |
| `can_id` | `<joint>` | 电机 CAN ID（支持十六进制 `0x01` 或十进制 `1`） |
| `type` | `<joint>` | 协议类型（`TMotor`/`Maxon`/`Elmo` 等） |
| `reduction` | `<joint>` | 减速比（可选，默认 `1.0`） |

---

## 3. 配置 Controller Manager

创建 `controller_manager.yaml` 配置文件：

```yaml
controller_manager:
  ros__parameters:
    update_rate: 100  # Hz

    joint_state_broadcaster:
      type: joint_state_broadcaster/JointStateBroadcaster

    position_controller:
      type: forward_command_controller/ForwardCommandController

position_controller:
  ros__parameters:
    joints:
      - joint1
      - joint2
    interface_name: position
```

### 可选控制器类型

- **joint_state_broadcaster**：发布 `/joint_states` 话题
- **forward_command_controller**：直接透传位置/速度/力矩命令
- **joint_trajectory_controller**：轨迹跟踪控制
- **admittance_controller**：阻抗控制（需额外安装）

---

## 4. 启动系统

### 4.1 准备 CAN 接口

```bash
# 设置 CAN 接口（需 root 权限或 udev 规则）
sudo ip link set can0 type can bitrate 1000000
sudo ip link set can0 up

# 验证
ip link show can0
```

### 4.2 启动 Controller Manager

```bash
ros2 launch controller_manager controller_manager.launch.py \
  robot_description:=$(xacro /path/to/minimal_robot.urdf.xacro) \
  controller_config:=/path/to/controller_manager.yaml
```

或创建自定义 launch 文件（推荐）：

```python
# robot_bringup.launch.py
from launch import LaunchDescription
from launch_ros.actions import Node
import xacro

def generate_launch_description():
    urdf_path = '/path/to/minimal_robot.urdf.xacro'
    robot_desc = xacro.process_file(urdf_path).toxml()

    return LaunchDescription([
        Node(
            package='controller_manager',
            executable='ros2_control_node',
            parameters=[
                {'robot_description': robot_desc},
                '/path/to/controller_manager.yaml'
            ],
            output='screen'
        ),
        Node(
            package='controller_manager',
            executable='spawner',
            arguments=['joint_state_broadcaster'],
            output='screen'
        ),
        Node(
            package='controller_manager',
            executable='spawner',
            arguments=['position_controller'],
            output='screen'
        ),
    ])
```

启动：

```bash
ros2 launch my_robot robot_bringup.launch.py
```

---

## 5. 运行与测试

### 5.1 查看关节状态

```bash
# 查看 /joint_states 话题
ros2 topic echo /joint_states
```

### 5.2 发送位置命令

```bash
# 使用 forward_command_controller
ros2 topic pub /position_controller/commands std_msgs/msg/Float64MultiArray \
  "data: [1.0, 2.0]"
```

### 5.3 使用 rqt_joint_trajectory_controller

```bash
ros2 run rqt_joint_trajectory_controller rqt_joint_trajectory_controller
```

图形化界面中选择控制器，拖动滑块发送命令。

---

## 6. 调试与诊断

### 6.1 查看 CAN 总线流量

```bash
# 安装 can-utils
sudo apt install can-utils

# 实时监控
candump can0
```

### 6.2 查看硬件接口状态

```bash
ros2 control list_hardware_interfaces
```

输出示例：
```
motor_can_system[motor_can_hw/MotorHardware]
  joint1/position [available] [claimed]
  joint1/velocity [available] [claimed]
  joint1/effort [available] [claimed]
  ...
```

### 6.3 查看控制器状态

```bash
ros2 control list_controllers
```

### 6.4 启用详细日志

```bash
ros2 run controller_manager ros2_control_node \
  --ros-args --log-level motor_can_hw:=debug
```

---

## 7. 常见问题

### Q1：`Failed to open CAN socket` 错误

**原因**：CAN 接口未启动或权限不足。

**解决**：
```bash
sudo ip link set can0 up
# 或添加 udev 规则允许普通用户访问
```

### Q2：电机无响应

**检查清单**：
1. CAN ID 是否正确（`candump can0` 查看实际 ID）
2. 协议类型是否匹配（`type` 参数）
3. 电机是否上电且进入使能状态
4. CAN 波特率是否一致（1Mbps 最常见）

### Q3：关节状态不更新

**原因**：硬件接口 `read()` 失败或协议解析错误。

**调试**：
```bash
# 查看原始 CAN 帧
candump can0

# 启用调试日志
ros2 run controller_manager ros2_control_node \
  --ros-args --log-level motor_can_hw:=debug
```

### Q4：如何支持多 CAN 总线？

修改 URDF，为不同 `ros2_control` 实例指定不同 `can_interface`：

```xml
<ros2_control name="left_arm" type="system">
  <hardware>
    <plugin>motor_can_hw/MotorHardware</plugin>
    <param name="can_interface">can0</param>
  </hardware>
  ...
</ros2_control>

<ros2_control name="right_arm" type="system">
  <hardware>
    <plugin>motor_can_hw/MotorHardware</plugin>
    <param name="can_interface">can1</param>
  </hardware>
  ...
</ros2_control>
```

---

## 8. 性能优化

### 提高实时性

1. **使能实时内核**（PREEMPT_RT patch）
2. **设置进程优先级**：
   ```bash
   sudo chrt -f 90 ros2 run controller_manager ros2_control_node ...
   ```
3. **锁定内存**（避免页面交换）：
   在代码中调用 `mlockall(MCL_CURRENT | MCL_FUTURE)`

### 降低延迟

- 提高 `update_rate`（如 1000 Hz）
- 使用 CAN FD（需硬件支持）
- 减少日志输出

---

## 9. 进阶功能

### 9.1 急停实现

在 `MotorHardware::write()` 中检测急停信号：

```cpp
if (emergency_stop_active_) {
  // 发送零力矩命令或使能关闭帧
  for (auto& m : manager_->motors()) {
    m.cmd_effort = 0.0;
  }
}
```

### 9.2 故障检测

在 `MotorManager::read()` 中检测超时：

```cpp
auto now = std::chrono::steady_clock::now();
for (auto& m : motors_) {
  if (now - m.last_recv_time > timeout_) {
    // 标记电机掉线，触发安全停止
    m.faulted = true;
  }
}
```

### 9.3 多控制模式切换

通过服务切换位置/速度/力矩模式：

```cpp
// 在 MotorHardware 中添加服务
rclcpp::Service<...>::SharedPtr mode_switch_srv_;
```

---

## 10. 参考资源

- [ros2_control 官方文档](https://control.ros.org/)
- [SocketCAN 使用指南](https://www.kernel.org/doc/html/latest/networking/can.html)
- [如何添加新协议](./HOW_TO_ADD_PROTOCOL.md)
- [ROS 2 实时性指南](https://design.ros2.org/articles/realtime_background.html)

---

**完整示例代码**见仓库 `src/motor_can_hw/`。
