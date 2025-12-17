#!/bin/bash
# 清理虚拟 CAN 接口

echo "删除虚拟 CAN 接口..."
sudo ip link delete vcan0

echo "✅ vcan0 已删除"
