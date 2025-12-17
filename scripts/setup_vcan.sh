#!/bin/bash
# 设置虚拟 CAN 接口用于测试

set -e

echo "创建虚拟 CAN 接口..."

# 加载 vcan 内核模块
sudo modprobe vcan

# 创建 vcan0 接口
sudo ip link add dev vcan0 type vcan

# 启动接口
sudo ip link set up vcan0

echo "✅ vcan0 已就绪"
echo ""
echo "查看接口状态:"
ip link show vcan0

echo ""
echo "提示: 使用 'candump vcan0' 监听 CAN 消息"
echo "     使用 'cansend vcan0 <id>#<data>' 发送测试消息"
