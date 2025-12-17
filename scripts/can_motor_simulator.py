#!/usr/bin/env python3
"""
CAN 总线电机模拟器
模拟 Ti5CRA 和 Hollysys 电机的 CAN 通信响应
"""

try:
    import can
except ImportError:
    print("❌ 错误: 未安装 python-can 库")
    print("请运行: pip3 install python-can")
    exit(1)

import struct
import time
import threading
from typing import Dict, Optional

class Ti5craMotorSimulator:
    """Ti5CRA 电机模拟器"""
    
    def __init__(self, can_id: int):
        self.can_id = can_id
        self.position = 0  # 当前位置（编码器值）
        self.velocity = 0  # 当前速度
        self.target_position = 0
        self.target_velocity = 0
        
        # Ti5CRA 协议常量
        self.FRAME_HEAD = 0xAA
        self.FRAME_TAIL = 0x55
        self.ENCODER_RESOLUTION = 262144  # 18位编码器
        
    def process_command(self, data: bytes) -> Optional[bytes]:
        """处理接收到的命令并返回响应"""
        if len(data) != 8:
            return None
            
        # 检查帧头和帧尾
        if data[0] != self.FRAME_HEAD or data[7] != self.FRAME_TAIL:
            return None
            
        # Ti5CRA 帧格式：[帧头][功能码][位置4字节][速度][帧尾]
        func_code = data[1]
            
        # 功能码处理
        if func_code == 0x58:  # SET_POSITION_AND_VELOCITY
            # 解析位置和速度命令
            self.target_position = struct.unpack('<i', data[2:6])[0]
            # 模拟运动：立即到达目标位置
            self.position = self.target_position
            print(f"  [Ti5CRA] 收到位置命令: {self.target_position} -> {self.position/262144.0*360.0:.3f} deg")
            
            # 返回位置反馈
            return self._make_position_feedback()
            
        elif func_code == 0x53:  # SET_POSITION_OFFSET (零点设置)
            self.position = 0
            print(f"  [Ti5CRA] 零点设置")
            return self._make_position_feedback()
            
        elif func_code == 0x02:  # SET_STOP
            self.velocity = 0
            print(f"  [Ti5CRA] 急停")
            return self._make_position_feedback()
            
        return None
    
    def _make_position_feedback(self) -> bytes:
        """生成位置反馈帧：[帧头][功能码][位置4字节][保留][帧尾]"""
        frame = bytearray(8)
        frame[0] = self.FRAME_HEAD
        frame[1] = 0x08  # GET_POSITION 功能码
        
        # 编码器值（4字节，data[2:6]）
        frame[2:6] = struct.pack('<i', self.position)
        
        frame[6] = 0x00  # 保留字节
        frame[7] = self.FRAME_TAIL
        
        return bytes(frame)


class HollysysMotorSimulator:
    """和利时（Hollysys）电机模拟器 - CANopen CiA 402"""
    
    def __init__(self, canopen_id: int):
        self.canopen_id = canopen_id
        self.position = 0  # 位置（厘米）
        self.velocity = 0  # 速度（0.1 RPM）
        self.control_word = 0
        self.status_word = 0x0637  # Ready to switch on
        self.mode = 0x01  # Position mode
        
    def process_sdo(self, data: bytes) -> Optional[bytes]:
        """处理 SDO 命令并返回响应"""
        if len(data) != 8:
            return None
            
        cmd = data[0]
        index = struct.unpack('<H', data[1:3])[0]
        sub_index = data[3]
        
        # SDO 写命令
        if cmd in [0x23, 0x2B, 0x2F]:  # SDO_W4, SDO_W2, SDO_W1
            value = struct.unpack('<I', data[4:8])[0]
            
            if index == 0x6040:  # CONTROL_WORD
                self.control_word = value
                # 更新状态字（简化的状态机）
                if value & 0x0F == 0x0F:  # Enable operation
                    self.status_word = 0x0637
                    
            elif index == 0x6060:  # MODES_OF_OPERATION
                self.mode = value
                
            elif index == 0x607A:  # TARGET_POSITION
                # 模拟运动：立即到达目标位置
                self.position = value
                print(f"  [Hollysys] 收到位置命令: {value} -> {value/10000.0*4.0:.3f} cm")
                
            elif index == 0x6081:  # PROFILE_VELOCITY
                self.velocity = value
                
            # SDO 写响应：发送位置反馈
            return self._make_sdo_response(0x6063, 0, int(self.position))
            
        # SDO 读命令
        elif cmd == 0x40:  # SDO_READ
            if index == 0x6063:  # POSITION_ACTUAL_VALUE
                return self._make_sdo_response(index, sub_index, int(self.position))
            elif index == 0x606C:  # VELOCITY_ACTUAL_VALUE
                return self._make_sdo_response(index, sub_index, int(self.velocity))
            elif index == 0x6041:  # STATUS_WORD
                return self._make_sdo_response(index, sub_index, self.status_word)
                
        return None
    
    def _make_sdo_response(self, index: int, sub_index: int, value: int) -> bytes:
        """生成 SDO 读响应"""
        frame = bytearray(8)
        frame[0] = 0x43  # SDO_READ_RESP (4 bytes)
        frame[1:3] = struct.pack('<H', index)
        frame[3] = sub_index
        frame[4:8] = struct.pack('<i', value)
        return bytes(frame)


class CANMotorSimulator:
    """CAN 总线电机模拟器主类"""
    
    def __init__(self, channel='vcan0', interface='socketcan'):
        try:
            self.bus = can.Bus(channel=channel, interface=interface)
        except Exception as e:
            print(f"❌ 无法打开 CAN 接口 '{channel}': {e}")
            print("\n请确保:")
            print("1. 已安装 python-can: pip3 install python-can")
            print("2. 已创建虚拟 CAN 接口: ./scripts/setup_vcan.sh")
            print("3. vcan0 已启动: ip link show vcan0")
            raise
        self.running = False
        self.motors: Dict[int, object] = {}
        
    def add_ti5cra_motor(self, can_id: int):
        """添加 Ti5CRA 电机"""
        self.motors[can_id] = Ti5craMotorSimulator(can_id)
        print(f"✅ 添加 Ti5CRA 电机: CAN ID = {can_id}")
        
    def add_hollysys_motor(self, canopen_id: int):
        """添加 Hollysys 电机"""
        # Hollysys 使用 0x600 + node_id (发送) 和 0x580 + node_id (接收)
        rx_id = 0x600 + canopen_id
        tx_id = 0x580 + canopen_id
        self.motors[rx_id] = HollysysMotorSimulator(canopen_id)
        print(f"✅ 添加 Hollysys 电机: CANopen ID = {canopen_id} (RX: 0x{rx_id:03X}, TX: 0x{tx_id:03X})")
        
    def start(self):
        """启动模拟器"""
        self.running = True
        self.thread = threading.Thread(target=self._run, daemon=True)
        self.thread.start()
        print("🚀 CAN 电机模拟器已启动")
        
    def stop(self):
        """停止模拟器"""
        self.running = False
        if hasattr(self, 'thread'):
            self.thread.join(timeout=1.0)
        self.bus.shutdown()
        print("⏹️  CAN 电机模拟器已停止")
        
    def _run(self):
        """主循环：接收命令并响应"""
        print("📡 模拟器监听循环已启动")
        while self.running:
            msg = self.bus.recv(timeout=0.1)
            if msg is None:
                continue
            
            print(f"📥 收到消息: ID=0x{msg.arbitration_id:03X} Data={msg.data.hex()}")
                
            # 查找对应的电机（需要处理 CANopen 的特殊情况）
            motor = self.motors.get(msg.arbitration_id)
            
            # CANopen 特殊处理：0x600+ID 发送，0x580+ID 接收
            if motor is None and 0x600 <= msg.arbitration_id < 0x680:
                canopen_id = msg.arbitration_id - 0x600
                motor = self.motors.get(0x600 + canopen_id)
                
            if motor is None:
                print(f"  ⚠️  未找到电机 (ID=0x{msg.arbitration_id:03X})")
                continue
                
            # 处理命令
            response_data = None
            tx_id = None
            
            if isinstance(motor, Ti5craMotorSimulator):
                response_data = motor.process_command(msg.data)
                tx_id = motor.can_id
            elif isinstance(motor, HollysysMotorSimulator):
                response_data = motor.process_sdo(msg.data)
                tx_id = 0x580 + motor.canopen_id
                
            # 发送响应
            if response_data:
                response = can.Message(
                    arbitration_id=tx_id,
                    data=response_data,
                    is_extended_id=False
                )
                try:
                    self.bus.send(response)
                    print(f"📤 发送响应: ID=0x{tx_id:03X} Data={response_data.hex()}")
                except can.CanError as e:
                    print(f"❌ 发送失败: {e}")


def main():
    """示例：模拟两个电机"""
    print("=" * 60)
    print("CAN 电机模拟器")
    print("=" * 60)
    
    simulator = CANMotorSimulator(channel='vcan0')
    
    # 添加电机
    simulator.add_ti5cra_motor(can_id=0x02)      # Ti5CRA 俯仰电机 (改为 0x02)
    simulator.add_hollysys_motor(canopen_id=1)   # Hollysys 升降电机 (node ID=1)
    
    simulator.start()
    
    print("\n💡 提示:")
    print("   - 使用 'candump vcan0' 监控 CAN 流量")
    print("   - 使用 'ros2 control list_hardware_interfaces' 查看接口")
    print("   - 按 Ctrl+C 退出")
    print("")
    
    try:
        while True:
            time.sleep(1)
    except KeyboardInterrupt:
        print("\n\n⚡ 收到中断信号")
        simulator.stop()


if __name__ == '__main__':
    main()
