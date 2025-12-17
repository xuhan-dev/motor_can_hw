# Bug 修复记录

## 问题 1: CAN ID 冲突导致 Ti5CRA 无响应

### 症状
- Hollysys 电机正常更新
- Ti5CRA 电机状态始终为 0

### 原因
两个电机配置了相同的 CAN ID：
```xml
<param name="can_id">0x01</param>  <!-- Hollysys -->
<param name="can_id">0x01</param>  <!-- Ti5CRA，冲突！-->
```

### 修复
```xml
<!-- Hollysys 保持 0x01 -->
<joint name="lift_joint">
  <param name="can_id">0x01</param>
  <param name="type">Hollysys</param>
</joint>

<!-- Ti5CRA 改为 0x02 -->
<joint name="pitch_joint">
  <param name="can_id">0x02</param>
  <param name="type">Ti5cra</param>
</joint>
```

---

## 问题 2: Ti5CRA 协议帧格式错误

### 症状
CAN 总线能看到 Ti5CRA 命令，但没有响应

### 原因
模拟器错误解析帧格式：
```python
# ❌ 错误：认为 data[1] 是 CAN ID
can_id = data[1]
func_code = data[2]
```

Ti5CRA 实际帧格式：
```
[0xAA][功能码][位置4字节][速度][0x55]
      ↑ 这是功能码，不是 CAN ID
```

### 修复
```python
# ✅ 正确：data[1] 是功能码
func_code = data[1]
# 位置数据在 data[2:6]
position = struct.unpack('<i', data[2:6])[0]
```

---

## 问题 3: Hollysys SDO 写命令无响应

### 症状
Hollysys 发送命令但关节状态不更新

### 原因
`process_sdo()` 对写命令返回 `None`：
```python
if cmd in [0x23, 0x2B, 0x2F]:  # SDO 写命令
    self.position = value
    return None  # ❌ 不发送响应
```

### 修复
```python
if cmd in [0x23, 0x2B, 0x2F]:
    self.position = value
    # ✅ 立即返回位置反馈
    return self._make_sdo_response(0x6063, 0, int(self.position))
```

---

## 问题 4: motor_manager 覆盖协议 CAN ID

### 症状
CANopen 消息发送到错误的 ID

### 原因
```cpp
// motor_manager.cpp::write()
auto f = m.protocol->makeCommand(...);
f.id = m.can_id;  // ❌ 覆盖了协议设置的 ID
can_->send(f);
```

CANopen 协议已正确设置 `f.id = 0x600 + node_id`，但被覆盖。

### 修复
```cpp
auto f = m.protocol->makeCommand(...);
// ✅ 不覆盖协议设置的 ID
can_->send(f);
```

---

## 问题 5: CANopen 响应 ID 匹配失败

### 症状
接收不到 Hollysys 电机反馈

### 原因
CANopen 协议使用不同 ID 发送/接收：
- 发送: `0x600 + node_id`
- 接收: `0x580 + node_id`

`findMotorById()` 只匹配 `m.can_id`，无法识别 `0x580 + node_id`。

### 修复
```cpp
MotorInstance* findMotorById(uint32_t can_id) {
  for (auto& m : motors_) {
    if (m.can_id == can_id) return &m;
    
    // ✅ CANopen 特殊处理
    if (can_id >= 0x580 && can_id < 0x600) {
      uint8_t node_id = can_id - 0x580;
      if (m.can_id == node_id) return &m;
    }
  }
  return nullptr;
}
```

---

## 修复文件清单

| 文件 | 修改内容 |
|------|----------|
| `src/motor_manager.cpp` | 1. 移除 CAN ID 覆盖<br>2. 添加 CANopen RX ID 匹配<br>3. 添加调试日志 |
| `scripts/can_motor_simulator.py` | 1. 修复 Ti5CRA 帧格式解析<br>2. Hollysys 返回 SDO 响应<br>3. 改 Ti5CRA CAN ID 为 0x02 |
| `config/test_motors.urdf` | 修改 Ti5CRA can_id: 0x01 → 0x02 |

---

## 验证测试

```bash
# 启动系统
./scripts/run_full_test.sh

# 发送命令
ros2 topic pub /forward_position_controller/commands \
  std_msgs/msg/Float64MultiArray "data: [0.5, 0.785]" --once

# 验证结果
ros2 topic echo /joint_states --once
# 输出: position: [0.5, 0.784]  ✅ 两个关节都更新
```
