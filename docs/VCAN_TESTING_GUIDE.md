# 虚拟 CAN 测试指南

## 准备工作

### 安装依赖
```bash
sudo apt install can-utils
pip3 install python-can
```

### 创建虚拟 CAN
```bash
cd ~/ros2_ws/src/motor_can_hw
./scripts/setup_vcan.sh
```

---

## 测试方法

### 方法 1: 使用模拟器（推荐）

#### 启动模拟器
```bash
python3 scripts/can_motor_simulator.py
```

#### 启动 ROS 2 Control
```bash
source ~/ros2_ws/install/setup.bash
ros2 launch motor_can_hw test_launch.py
```

#### 发送测试命令
```bash
# 位置命令
ros2 topic pub /forward_position_controller/commands \
  std_msgs/msg/Float64MultiArray "data: [0.5, 0.785]" --once

# 查看状态
ros2 topic echo /joint_states
```

### 方法 2: 手动发送 CAN 帧

#### Ti5CRA 命令
```bash
# 位置命令（0度）
cansend vcan0 002#AA58000000000055

# 帧格式:
# 002      - CAN ID
# AA       - 帧头
# 58       - SET_POSITION_AND_VELOCITY
# 00000000 - 位置（编码器值）
# 00       - 速度
# 55       - 帧尾
```

#### Hollysys CANopen 命令
```bash
# SDO 写目标位置
cansend vcan0 601#237A0600E2040000

# 帧格式:
# 601      - COB-ID (0x600 + node_id)
# 23       - SDO_W4 (写4字节)
# 7A06     - 索引 0x607A (TARGET_POSITION)
# 00       - 子索引
# E2040000 - 数据值 (0x04E2 = 1250 → 0.5cm)
```

---

## 监控和调试

### 实时监控 CAN
```bash
candump vcan0
```

### 过滤特定 ID
```bash
# 只看 Hollysys
candump vcan0,601:7FF,581:7FF

# 只看 Ti5CRA
candump vcan0,002:7FF
```

### 统计消息
```bash
python3 -c "
import can
import time

bus = can.interface.Bus(channel='vcan0', interface='socketcan')
counts = {}

for _ in range(300):  # 3秒
    msg = bus.recv(timeout=0.01)
    if msg:
        id_hex = f'0x{msg.arbitration_id:03X}'
        counts[id_hex] = counts.get(id_hex, 0) + 1

for id, count in sorted(counts.items()):
    print(f'{id}: {count} msgs')
"
```

---

## 验证清单

### ✅ 硬件接口
```bash
ros2 control list_hardware_interfaces
# 期望: 6 个 command interfaces + 6 个 state interfaces
```

### ✅ 控制器
```bash
ros2 control list_controllers
# 期望: joint_state_broadcaster + forward_position_controller
```

### ✅ CAN 通信
```bash
candump vcan0
# 期望看到:
# - 0x601: Hollysys 命令
# - 0x581: Hollysys 响应
# - 0x002: Ti5CRA 命令/响应
```

### ✅ 关节状态
```bash
ros2 topic echo /joint_states
# 期望: position 随命令更新
```

---

## 故障排查

### 问题: vcan0 不存在
```bash
sudo modprobe vcan
sudo ip link add dev vcan0 type vcan
sudo ip link set vcan0 up
```

### 问题: python-can 错误
```bash
pip3 uninstall -y can
pip3 install python-can
```

### 问题: 没有 CAN 消息
```bash
# 检查模拟器是否运行
ps aux | grep can_motor_simulator

# 检查 ROS 2 Control 是否运行
ps aux | grep ros2_control_node
```

### 问题: 关节状态不更新
```bash
# 查看调试日志
tail -f /tmp/ros2_control.log | grep -E "(Ti5CRA|Hollysys|motor_manager)"
```

---

## 清理

```bash
# 停止进程
pkill -f "can_motor_simulator|ros2_control"

# 删除虚拟接口
./scripts/cleanup_vcan.sh
```
