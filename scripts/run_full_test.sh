#!/bin/bash
# 完整测试流程脚本

set -e

echo "=========================================="
echo "  motor_can_hw 完整测试流程"
echo "=========================================="
echo ""

# 1. 检查虚拟 CAN
echo "1️⃣  检查虚拟 CAN 接口..."
if ! ip link show vcan0 &> /dev/null; then
    echo "   ⚠️  vcan0 不存在，正在创建..."
    sudo modprobe vcan
    sudo ip link add dev vcan0 type vcan
    sudo ip link set up vcan0
fi
echo "   ✅ vcan0 已就绪"
echo ""

# 2. 启动模拟器
echo "2️⃣  启动电机模拟器..."
cd /home/xuhan/xh_ws/src/motor_can_hw
python3 scripts/can_motor_simulator.py > /tmp/can_simulator.log 2>&1 &
SIMULATOR_PID=$!
sleep 2

if ps -p $SIMULATOR_PID > /dev/null; then
    echo "   ✅ 模拟器已启动 (PID: $SIMULATOR_PID)"
    echo "   📋 日志: /tmp/can_simulator.log"
else
    echo "   ❌ 模拟器启动失败"
    cat /tmp/can_simulator.log
    exit 1
fi
echo ""

# 3. 启动 ROS 2 Control
echo "3️⃣  启动 ROS 2 Control..."
cd /home/xuhan/xh_ws
source install/setup.bash
ros2 launch motor_can_hw test_launch.py > /tmp/ros2_control.log 2>&1 &
ROS2_PID=$!
sleep 3

if ps -p $ROS2_PID > /dev/null; then
    echo "   ✅ ROS 2 Control 已启动 (PID: $ROS2_PID)"
    echo "   📋 日志: /tmp/ros2_control.log"
else
    echo "   ❌ ROS 2 Control 启动失败"
    cat /tmp/ros2_control.log
    kill $SIMULATOR_PID 2>/dev/null || true
    exit 1
fi
echo ""

# 4. 等待初始化
echo "4️⃣  等待系统初始化..."
sleep 2
echo "   ✅ 系统已就绪"
echo ""

# 5. 检查硬件接口
echo "5️⃣  检查硬件接口..."
ros2 control list_hardware_interfaces 2>/dev/null || echo "   ⚠️  硬件接口查询失败"
echo ""

# 6. 检查控制器
echo "6️⃣  检查控制器状态..."
ros2 control list_controllers 2>/dev/null || echo "   ⚠️  控制器查询失败"
echo ""

# 7. 输出测试命令
echo "=========================================="
echo "  ✅ 系统已启动！"
echo "=========================================="
echo ""
echo "进程信息:"
echo "  - 模拟器 PID: $SIMULATOR_PID"
echo "  - ROS 2 Control PID: $ROS2_PID"
echo ""
echo "测试命令:"
echo ""
echo "  # 发送位置命令"
echo "  ros2 topic pub /forward_position_controller/commands \\"
echo "    std_msgs/msg/Float64MultiArray \"data: [0.5, 0.785]\" --once"
echo ""
echo "  # 查看关节状态"
echo "  ros2 topic echo /joint_states"
echo ""
echo "  # 监控 CAN 流量"
echo "  candump vcan0"
echo ""
echo "停止系统:"
echo "  kill $SIMULATOR_PID $ROS2_PID"
echo ""

# 保持脚本运行
echo "按 Ctrl+C 停止所有进程..."
trap "echo ''; echo '⏹️  停止中...'; kill $SIMULATOR_PID $ROS2_PID 2>/dev/null || true; exit 0" INT TERM

while true; do
    sleep 1
done
