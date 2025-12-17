# 快速开始

## 虚拟环境测试（推荐）

无需硬件，使用虚拟 CAN 接口测试完整系统。

### 一键启动

```bash
cd ~/ros2_ws/src/motor_can_hw
./scripts/run_full_test.sh
```

**自动完成**：
- ✅ 创建 vcan0 虚拟接口
- ✅ 启动电机模拟器（Hollysys + Ti5CRA）
- ✅ 启动 ROS 2 Control
- ✅ 加载控制器

### 发送测试命令

```bash
# 发送位置命令 [升降=0.5m, 俯仰=45°]
ros2 topic pub /forward_position_controller/commands \
  std_msgs/msg/Float64MultiArray "data: [0.5, 0.785]" --once

# 查看关节状态
ros2 topic echo /joint_states
```

**预期结果**：
```yaml
position: [0.5, 0.784]  # 升降和俯仰都更新
```

### 监控 CAN 流量（可选）

```bash
candump vcan0
```

看到的消息：
- `0x601`: Hollysys 命令（TX）
- `0x581`: Hollysys 响应（RX）
- `0x002`: Ti5CRA 命令/响应

---

## 手动启动（分步）

### 1. 创建虚拟 CAN

```bash
cd ~/ros2_ws/src/motor_can_hw
./scripts/setup_vcan.sh
```

### 2. 启动模拟器（终端 1）

```bash
python3 scripts/can_motor_simulator.py
```

### 3. 启动 ROS 2 Control（终端 2）

```bash
source ~/ros2_ws/install/setup.bash
ros2 launch motor_can_hw test_launch.py
```

### 4. 发送命令（终端 3）

```bash
ros2 topic pub /forward_position_controller/commands \
  std_msgs/msg/Float64MultiArray "data: [1.0, 1.57]" --once
```

---

## 真实硬件测试

### 1. 启动 CAN 接口

```bash
sudo ip link set can0 type can bitrate 1000000
sudo ip link set can0 up
```

### 2. 配置机器人 URDF

参见 `config/test_motors.urdf` 示例，根据实际电机修改：
- `can_id`: CAN 节点 ID
- `type`: 协议类型（Hollysys / Ti5cra / TMotor 等）
- `reduction`: 减速比

### 3. 启动系统

```bash
ros2 launch my_robot bringup.launch.py
```

---

## 常见问题

### python-can 错误

```bash
pip3 uninstall -y can
pip3 install python-can
```

### vcan0 不存在

```bash
sudo modprobe vcan
sudo ip link add dev vcan0 type vcan
sudo ip link set vcan0 up
```

### 控制器未加载

```bash
# 检查控制器状态
ros2 control list_controllers

# 手动加载
ros2 control load_controller forward_position_controller
ros2 control set_controller_state forward_position_controller active
```

---

## 下一步

- [虚拟 CAN 详细测试](VCAN_TESTING_GUIDE.md)
- [添加新电机协议](HOW_TO_ADD_PROTOCOL.md)
- [Hollysys/Ti5CRA 协议说明](HOLLYSYS_TI5CRA_PROTOCOL.md)
