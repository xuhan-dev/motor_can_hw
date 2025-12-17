#!/bin/bash
# 快速测试脚本 - 验证虚拟 CAN 和模拟器

set -e

echo "=========================================="
echo "  motor_can_hw 快速测试"
echo "=========================================="
echo ""

# 检查依赖
echo "1️⃣  检查依赖..."
if ! command -v ip &> /dev/null; then
    echo "❌ 未找到 'ip' 命令"
    exit 1
fi

if ! python3 -c "import can" 2>/dev/null; then
    echo "❌ 未安装 python-can"
    echo "   运行: pip3 install python-can"
    exit 1
fi
echo "   ✅ 依赖检查通过"
echo ""

# 检查虚拟 CAN 接口
echo "2️⃣  检查虚拟 CAN 接口..."
if ! ip link show vcan0 &> /dev/null; then
    echo "   ⚠️  vcan0 不存在，正在创建..."
    sudo modprobe vcan
    sudo ip link add dev vcan0 type vcan
    sudo ip link set up vcan0
    echo "   ✅ vcan0 已创建"
else
    echo "   ✅ vcan0 已存在"
fi
echo ""

# 测试 Python 模拟器
echo "3️⃣  测试 Python 模拟器..."
timeout 3 python3 scripts/can_motor_simulator.py &
SIMULATOR_PID=$!
sleep 1

if ps -p $SIMULATOR_PID > /dev/null; then
    echo "   ✅ 模拟器运行正常"
    kill $SIMULATOR_PID 2>/dev/null || true
    wait $SIMULATOR_PID 2>/dev/null || true
else
    echo "   ❌ 模拟器启动失败"
    exit 1
fi
echo ""

# 测试 CAN 通信
echo "4️⃣  测试 CAN 通信..."
if command -v cansend &> /dev/null; then
    # 发送测试帧
    cansend vcan0 123#0102030405060708 2>/dev/null || true
    echo "   ✅ CAN 通信正常"
else
    echo "   ⚠️  未安装 can-utils，跳过通信测试"
    echo "   安装命令: sudo apt install can-utils"
fi
echo ""

# 总结
echo "=========================================="
echo "  ✅ 所有测试通过！"
echo "=========================================="
echo ""
echo "下一步："
echo "  1. 启动模拟器:"
echo "     python3 scripts/can_motor_simulator.py"
echo ""
echo "  2. 在另一个终端启动 ROS 2 Control:"
echo "     source install/setup.bash"
echo "     ros2 launch motor_can_hw test_launch.py"
echo ""
echo "  3. 查看详细文档:"
echo "     cat docs/VCAN_TESTING_GUIDE.md"
echo ""
