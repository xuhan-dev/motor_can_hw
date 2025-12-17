#include "motor_can_hw/motor_hw.hpp"

#include "motor_can_hw/socket_can_interface.hpp"

#include <hardware_interface/handle.hpp>
#include <rclcpp/logging.hpp>

#include <chrono>
#include <cstdlib>
#include <stdexcept>

namespace motor_can_hw {

namespace {

/**
 * @brief 解析无符号整数字符串
 * @param str 字符串，支持十进制和 0x 开头的十六进制
 * @return 解析后的整数
 * @throw std::runtime_error 如果字符串格式无效
 */
uint32_t parseUnsigned(const std::string& str) {
  char* end = nullptr;
  const unsigned long value = std::strtoul(str.c_str(), &end, 0);  // base=0 自动检测进制
  if (end == str.c_str() || *end != '\0') {
    throw std::runtime_error("Invalid integer format: " + str);
  }
  return static_cast<uint32_t>(value);
}

}  // anonymous namespace

/**
 * @brief 初始化硬件接口
 * 
 * 从 URDF 解析配置参数：
 * - hardware_parameters.can_interface: CAN 接口名（默认 "can0"）
 * - joints[].parameters.can_id: 电机 CAN ID（十进制或 0x 开头的十六进制）
 * - joints[].parameters.type: 协议类型（默认 "TMotor"）
 * - joints[].parameters.reduction: 减速比（默认 1.0）
 * 
 * 创建 SocketCanInterface 和 MotorManager，配置所有电机。
 */
hardware_interface::CallbackReturn MotorHardware::on_init(const hardware_interface::HardwareInfo& info) {
  // 调用父类初始化
  if (hardware_interface::SystemInterface::on_init(info) != hardware_interface::CallbackReturn::SUCCESS) {
    return hardware_interface::CallbackReturn::ERROR;
  }

  try {
    // 解析 CAN 接口名
    const auto it = info_.hardware_parameters.find("can_interface");
    const std::string can_if = (it == info_.hardware_parameters.end()) ? "can0" : it->second;

    // 创建 CAN 接口和电机管理器
    auto can = std::make_unique<SocketCanInterface>(can_if);
    manager_ = std::make_unique<MotorManager>(std::move(can));

    // 解析每个电机的配置
    std::vector<MotorConfig> configs;
    configs.reserve(info_.joints.size());

    for (const auto& joint : info_.joints) {
      MotorConfig cfg;
      cfg.name = joint.name;

      auto it_id = joint.parameters.find("can_id");
      auto it_type = joint.parameters.find("type");
      auto it_red = joint.parameters.find("reduction");

      cfg.can_id = (it_id == joint.parameters.end()) ? 0 : parseUnsigned(it_id->second);
      cfg.type = (it_type == joint.parameters.end()) ? "TMotor" : it_type->second;
      cfg.reduction = (it_red == joint.parameters.end()) ? 1.0 : std::stod(it_red->second);
      
      // 解析编码器配置（可选）
      auto it_enc_type = joint.parameters.find("encoder_type");
      auto it_enc_res = joint.parameters.find("encoder_resolution");
      auto it_enc_units = joint.parameters.find("encoder_units_per_rev");
      auto it_enc_scale = joint.parameters.find("encoder_scale");
      
      if (it_enc_type != joint.parameters.end() && it_enc_res != joint.parameters.end()) {
        cfg.use_custom_encoder = true;
        
        // 编码器类型：angular 或 linear
        if (it_enc_type->second == "angular" || it_enc_type->second == "ANGULAR") {
          cfg.encoder_config.type = EncoderConfig::Type::ANGULAR;
        } else if (it_enc_type->second == "linear" || it_enc_type->second == "LINEAR") {
          cfg.encoder_config.type = EncoderConfig::Type::LINEAR;
        } else {
          RCLCPP_WARN(logger_, "Unknown encoder_type '%s' for joint '%s', using ANGULAR",
                      it_enc_type->second.c_str(), joint.name.c_str());
          cfg.encoder_config.type = EncoderConfig::Type::ANGULAR;
        }
        
        cfg.encoder_config.resolution = std::stoi(it_enc_res->second);
        cfg.encoder_config.units_per_revolution = 
          (it_enc_units != joint.parameters.end()) ? std::stod(it_enc_units->second) : 360.0;
        cfg.encoder_config.scale = 
          (it_enc_scale != joint.parameters.end()) ? std::stod(it_enc_scale->second) : 1.0;
        
        RCLCPP_INFO(logger_, "Custom encoder config for '%s': type=%s, res=%d, units_per_rev=%.2f, scale=%.2f",
                    joint.name.c_str(),
                    (cfg.encoder_config.type == EncoderConfig::Type::ANGULAR ? "ANGULAR" : "LINEAR"),
                    cfg.encoder_config.resolution,
                    cfg.encoder_config.units_per_revolution,
                    cfg.encoder_config.scale);
      }

      configs.push_back(std::move(cfg));
    }

    manager_->configure(configs);
    return hardware_interface::CallbackReturn::SUCCESS;
  } catch (const std::exception& e) {
    RCLCPP_ERROR(logger_, "on_init failed: %s", e.what());
    return hardware_interface::CallbackReturn::ERROR;
  }
}

/**
 * @brief 导出状态接口
 * 
 * 为每个电机创建 position/velocity/effort 状态接口。
 * 接口直接指向 MotorInstance 的状态变量地址。
 */
std::vector<hardware_interface::StateInterface> MotorHardware::export_state_interfaces() {
  std::vector<hardware_interface::StateInterface> state_interfaces;
  if (!manager_) {
    return state_interfaces;
  }

  for (auto& m : manager_->motors()) {
    state_interfaces.emplace_back(m.name, hardware_interface::HW_IF_POSITION, &m.position);
    state_interfaces.emplace_back(m.name, hardware_interface::HW_IF_VELOCITY, &m.velocity);
    state_interfaces.emplace_back(m.name, hardware_interface::HW_IF_EFFORT, &m.effort);
  }
  return state_interfaces;
}

/**
 * @brief 导出命令接口
 * 
 * 为每个电机创建 position/velocity/effort 命令接口。
 * 接口直接指向 MotorInstance 的命令变量地址。
 */
std::vector<hardware_interface::CommandInterface> MotorHardware::export_command_interfaces() {
  std::vector<hardware_interface::CommandInterface> cmd_interfaces;
  if (!manager_) {
    return cmd_interfaces;
  }

  for (auto& m : manager_->motors()) {
    cmd_interfaces.emplace_back(m.name, hardware_interface::HW_IF_POSITION, &m.cmd_position);
    cmd_interfaces.emplace_back(m.name, hardware_interface::HW_IF_VELOCITY, &m.cmd_velocity);
    cmd_interfaces.emplace_back(m.name, hardware_interface::HW_IF_EFFORT, &m.cmd_effort);
  }
  return cmd_interfaces;
}

/**
 * @brief 读取电机状态
 * 
 * 从 CAN 总线读取电机反馈，更新状态接口的值。
 * ROS 2 Control 框架会周期性调用（通常 1kHz）。
 */
hardware_interface::return_type MotorHardware::read(const rclcpp::Time&, const rclcpp::Duration&) {
  if (!manager_) {
    return hardware_interface::return_type::ERROR;
  }
  manager_->read();  // 读取所有电机反馈
  return hardware_interface::return_type::OK;
}

/**
 * @brief 向电机写入命令
 * 
 * 将命令接口的值发送到 CAN 总线。
 * ROS 2 Control 框架会在 read() 后调用。
 */
hardware_interface::return_type MotorHardware::write(const rclcpp::Time&, const rclcpp::Duration&) {
  if (!manager_) {
    return hardware_interface::return_type::ERROR;
  }
  
  // 调试：打印命令值（每秒一次）
  static auto last_log = std::chrono::steady_clock::now();
  auto now = std::chrono::steady_clock::now();
  if (std::chrono::duration_cast<std::chrono::seconds>(now - last_log).count() >= 1) {
    for (const auto& m : manager_->motors()) {
      RCLCPP_INFO(logger_, "[%s] cmd: pos=%.3f vel=%.3f eff=%.3f | state: pos=%.3f vel=%.3f eff=%.3f",
                  m.name.c_str(), m.cmd_position, m.cmd_velocity, m.cmd_effort,
                  m.position, m.velocity, m.effort);
    }
    last_log = now;
  }
  
  manager_->write();  // 发送所有电机命令
  return hardware_interface::return_type::OK;
}

}  // namespace motor_can_hw

// 导出为 ROS 2 Control 插件
#include <pluginlib/class_list_macros.hpp>
PLUGINLIB_EXPORT_CLASS(motor_can_hw::MotorHardware, hardware_interface::SystemInterface)
