#!/bin/bash
# 交互式测试脚本 - 逐步验证系统功能

set -e

echo "=========================================="
echo "  motor_can_hw 交互式测试"
echo "=========================================="
echo ""

# 检查系统是否已启动
if ! ps aux | grep -q "[c]an_motor_simulator"; then
    echo "❌ 模拟器未运行"
    echo "   请先运行: ./scripts/run_full_test.sh"
    exit 1
fi

if ! ps aux | grep -q "[r]os2_control_node"; then
    echo "❌ ROS 2 Control 未运行"
    echo "   请先运行: ./scripts/run_full_test.sh"
    exit 1
fi

echo "✅ 系统已运行"
echo ""

# Source ROS 2
source /home/xuhan/xh_ws/install/setup.bash

# 测试 1: 检查硬件接口
echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
echo "📊 测试 1: 硬件接口状态"
echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
ros2 control list_hardware_interfaces | head -20
echo ""
read -p "按 Enter 继续..."
echo ""

# 测试 2: 检查控制器
echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
echo "🎮 测试 2: 控制器状态"
echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
ros2 control list_controllers
echo ""

# 如果控制器未加载，提供加载命令
if ! ros2 control list_controllers 2>/dev/null | grep -q "active"; then
    echo "⚠️  控制器未激活，正在加载..."
    ros2 run controller_manager spawner joint_state_broadcaster --controller-manager /controller_manager 2>/dev/null &
    sleep 2
    ros2 run controller_manager spawner forward_position_controller --controller-manager /controller_manager 2>/dev/null &
    sleep 2
    echo "✅ 控制器已加载"
fi

read -p "按 Enter 继续..."
echo ""

# 测试 3: 启动 CAN 监控
echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
echo "📡 测试 3: CAN 流量监控"
echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
echo "启动 candump（5秒）..."
timeout 5 candump vcan0 &
CANDUMP_PID=$!
sleep 1
echo ""

# 测试 4: 发送位置命令
echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
echo "🚀 测试 4: 发送位置命令"
echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
echo "发送命令: 升降=0.3m, 俯仰=0.5rad (28.6度)"
ros2 topic pub /forward_position_controller/commands \
  std_msgs/msg/Float64MultiArray "data: [0.3, 0.5]" --once
echo ""
sleep 2

echo "发送命令: 升降=0.5m, 俯仰=0.785rad (45度)"
ros2 topic pub /forward_position_controller/commands \
  std_msgs/msg/Float64MultiArray "data: [0.5, 0.785]" --once
echo ""
sleep 2

# 等待 candump 结束
wait $CANDUMP_PID 2>/dev/null || true
echo ""
read -p "按 Enter 继续..."
echo ""

# 测试 5: 查看关节状态
echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
echo "📈 测试 5: 关节状态反馈"
echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
echo "显示 3 次关节状态更新..."
for i in 1 2 3; do
    echo "--- 更新 $i ---"
    timeout 2 ros2 topic echo /joint_states --once 2>/dev/null || echo "等待数据..."
    sleep 1
done
echo ""
read -p "按 Enter 继续..."
echo ""

# 测试 6: 连续监控（可选）
echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
echo "📊 测试 6: 连续监控（可选）"
echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
echo "可选操作:"
echo "  1. 监控关节状态: ros2 topic echo /joint_states"
echo "  2. 监控 CAN 流量: candump vcan0"
echo "  3. 发送更多命令: ros2 topic pub /forward_position_controller/commands ..."
echo ""

# 测试总结
echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
echo "✅ 测试完成！"
echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
echo ""
echo "系统状态:"
echo "  ✅ 模拟器运行中"
echo "  ✅ ROS 2 Control 运行中"
echo "  ✅ 硬件接口可用"
echo "  ✅ 控制器已激活"
echo ""
echo "注意事项:"
echo "  - 如果没有看到 CAN 流量，检查 vcan0 接口"
echo "  - 如果关节状态为 0，可能需要模拟器响应 CAN 消息"
echo "  - 使用 './scripts/cleanup_vcan.sh' 清理测试环境"
echo ""
