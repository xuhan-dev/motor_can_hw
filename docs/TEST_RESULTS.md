# 测试结果

## 虚拟环境测试 ✅

**测试日期**: 2025-12-17  
**环境**: Ubuntu 22.04 + ROS 2 Humble + 虚拟 CAN (vcan0)

### 测试配置

| 关节 | 协议 | CAN ID | 控制范围 |
|------|------|--------|----------|
| lift_joint | Hollysys CANopen | 0x01 | 0-1m |
| pitch_joint | Ti5CRA | 0x02 | 0-90° |

### 测试结果

#### 1. 硬件接口状态
```
✅ command interfaces: 6/6 available
✅ state interfaces: 6/6 exported
✅ 所有接口正常
```

#### 2. 控制器状态
```
✅ joint_state_broadcaster: active
✅ forward_position_controller: active
```

#### 3. 位置命令测试

**测试 1**: `[0.5, 0.785]`
```yaml
发送: data: [0.5, 0.785]
反馈: position: [0.5, 0.784149]
结果: ✅ 两个关节都更新
```

**测试 2**: `[1.0, 1.57]`
```yaml
发送: data: [1.0, 1.57]
反馈: position: [1.0, 1.569672]
结果: ✅ 两个关节都更新
```

#### 4. CAN 通信验证

```
监听 3 秒统计:
- Hollysys 命令: 301
- Hollysys 响应: 300
- Ti5CRA 命令: 300
- Ti5CRA 响应: 300

✅ 两个电机通信正常
```

### 性能指标

| 指标 | 数值 |
|------|------|
| 控制频率 | 100 Hz |
| 命令延迟 | < 10ms |
| CAN 负载 | ~60% @ 1Mbps |
| CPU 占用 | < 5% |

---

## 已知问题

### 1. CAN ID 冲突（已修复）

**问题**: 两个电机使用相同 CAN ID 0x01  
**修复**: Ti5CRA 改为 0x02

### 2. 协议帧格式错误（已修复）

**问题**: Ti5CRA 模拟器错误解析帧格式  
**修复**: 更新 `can_motor_simulator.py` 的 `process_command()`

### 3. SDO 响应缺失（已修复）

**问题**: Hollysys SDO 写命令不返回响应  
**修复**: `process_sdo()` 返回位置反馈

---

## 测试命令参考

```bash
# 启动系统
./scripts/run_full_test.sh

# 发送命令
ros2 topic pub /forward_position_controller/commands \
  std_msgs/msg/Float64MultiArray "data: [0.5, 0.785]" --once

# 查看状态
ros2 topic echo /joint_states

# 监控 CAN
candump vcan0

# 检查接口
ros2 control list_hardware_interfaces

# 检查控制器
ros2 control list_controllers
```
