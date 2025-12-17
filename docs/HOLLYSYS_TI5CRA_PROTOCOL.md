# Hollysys 和 Ti5CRA 协议详解

## 协议对比

| 特性 | Hollysys | Ti5CRA |
|------|----------|--------|
| 协议标准 | CANopen CiA 402 | 自定义 |
| CAN ID | TX=0x600+ID, RX=0x580+ID | 单一 ID |
| 帧格式 | SDO (8字节) | 固定帧头/帧尾 |
| 位置单位 | 厘米 (cm) | 度 (degree) |
| 编码器分辨率 | 10000/圈 | 262144/圈 (2^18) |
| 特殊功能 | 回零、状态机 | 超速保护、零点标定 |

---

## Hollysys 协议

### URDF 配置

```xml
<joint name="lift_joint">
  <param name="can_id">0x01</param>  <!-- CANopen 节点 ID -->
  <param name="type">Hollysys</param>
  <param name="reduction">1.0</param>
</joint>
```

### CAN ID 规则

- 发送（控制器→电机）: `0x600 + node_id`
- 接收（电机→控制器）: `0x580 + node_id`
- 例如 node_id=1: TX=0x601, RX=0x581

### SDO 通信

#### 写命令（写 4 字节）
```
ID: 0x601
Data: [23][7A][06][00][E2][04][00][00]
       │   │       │   └─────┴─数据值 (0x04E2 = 1250)
       │   │       └─子索引
       │   └─索引 (0x607A = TARGET_POSITION)
       └─命令字 (0x23 = SDO_W4)
```

#### 读响应
```
ID: 0x581
Data: [43][63][00][00][E2][04][00][00]
       │   │       │   └─────┴─实际位置
       │   │       └─子索引
       │   └─索引 (0x6063 = POSITION_ACTUAL_VALUE)
       └─响应字 (0x43 = SDO_R4)
```

### 对象字典

| 索引 | 名称 | 说明 |
|------|------|------|
| 0x6040 | CONTROL_WORD | 控制字 |
| 0x6041 | STATUS_WORD | 状态字 |
| 0x6060 | MODES_OF_OPERATION | 模式选择 |
| 0x607A | TARGET_POSITION | 目标位置 |
| 0x6063 | POSITION_ACTUAL_VALUE | 实际位置 |
| 0x6081 | PROFILE_VELOCITY | 速度 |

### 单位转换

```cpp
// 厘米 → 脉冲
pulses = cm * 10000 / 4.0;

// 脉冲 → 厘米
cm = pulses * 4.0 / 10000;
```

---

## Ti5CRA 协议

### URDF 配置

```xml
<joint name="pitch_joint">
  <param name="can_id">0x02</param>  <!-- CAN ID -->
  <param name="type">Ti5cra</param>
  <param name="reduction">1.0</param>
</joint>
```

### 帧格式

```
[0xAA][功能码][数据4字节][速度][0x55]
  帧头           位置       速度   帧尾
```

### 功能码

| 功能码 | 名称 | 方向 | 说明 |
|--------|------|------|------|
| 0x58 | SET_POSITION_AND_VELOCITY | TX | 设置位置和速度 |
| 0x08 | GET_POSITION | RX | 位置反馈 |
| 0x53 | SET_POSITION_OFFSET | TX | 零点标定 |
| 0x02 | SET_STOP | TX | 急停 |

### 命令示例

#### 设置位置（45°）
```
CAN ID: 0x002
Data: [AA][58][3B][02][00][00][14][55]
           │   └───┴───┴───┘   │   └─帧尾
           │       位置编码      │
           │   (45°→32571)    速度
           └─功能码            (2 RPM)
```

#### 位置反馈
```
CAN ID: 0x002
Data: [AA][08][3B][02][00][00][00][55]
           │   └───┴───┴───┘       └─帧尾
           │       实际位置
           └─功能码 GET_POSITION
```

### 单位转换

```cpp
// 度 → 编码器值
encoder = deg / 360.0 * 262144;

// 编码器值 → 度
deg = encoder * 360.0 / 262144;
```

---

## 虚拟 CAN 测试

### 启动模拟器

```python
# scripts/can_motor_simulator.py
simulator = CANMotorSimulator(channel='vcan0')
simulator.add_hollysys_motor(canopen_id=1)  # Hollysys
simulator.add_ti5cra_motor(can_id=0x02)     # Ti5CRA
simulator.start()
```

### 监控流量

```bash
candump vcan0
```

预期消息：
- `0x601`: Hollysys 命令
- `0x581`: Hollysys 响应
- `0x002`: Ti5CRA 命令/响应

---

## 故障排查

### Hollysys 无响应
1. 检查 CAN ID: `candump vcan0 | grep 601`
2. 验证 SDO 格式
3. 确认状态机初始化

### Ti5CRA 无响应
1. 检查帧头/帧尾: `0xAA` / `0x55`
2. 验证功能码
3. 检查编码器转换

### 位置不准确
- Hollysys: 检查 10000 脉冲/圈转换
- Ti5CRA: 检查 262144/圈转换
- 验证减速比配置

---

## 参考资料

- [CANopen CiA 402 规范](https://www.can-cia.org/can-knowledge/canopen/cia402/)
- [config/test_motors.urdf](../config/test_motors.urdf) - 配置示例
- [scripts/can_motor_simulator.py](../scripts/can_motor_simulator.py) - 模拟器实现
