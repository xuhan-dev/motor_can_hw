#include "motor_can_hw/motor_manager.hpp"

#include "motor_can_hw/protocol/elmo_protocol.hpp"
#include "motor_can_hw/protocol/maxon_protocol.hpp"
#include "motor_can_hw/protocol/tmotor_protocol.hpp"
#include "motor_can_hw/protocol/hollysys_protocol.hpp"
#include "motor_can_hw/protocol/ti5cra_protocol.hpp"

#include <stdexcept>

namespace motor_can_hw {

/**
 * @brief 协议工厂函数
 * 
 * 根据配置中的协议类型字符串创建对应的协议实例。
 * 支持的协议类型：
 * - TMotor/tmotor
 * - Maxon/maxon
 * - Elmo/elmo
 * - Hollysys/hollysys：使用 CANopen 节点 ID（cfg.can_id & 0x7F）
 * - Ti5cra/ti5cra/Ti5CRA：使用完整 CAN ID（cfg.can_id & 0xFF）
 * 
 * @param cfg 电机配置，包含协议类型和 CAN ID
 * @return 协议实例指针
 * @throw std::runtime_error 如果协议类型未知
 */
static std::unique_ptr<MotorProtocol> makeProtocolByType(const MotorConfig& cfg) {
  const std::string& type = cfg.type;
  if (type == "TMotor" || type == "tmotor") {
    return std::make_unique<TMotorProtocol>();
  }
  if (type == "Maxon" || type == "maxon") {
    return std::make_unique<MaxonProtocol>();
  }
  if (type == "Elmo" || type == "elmo") {
    return std::make_unique<ElmoProtocol>();
  }
  if (type == "Hollysys" || type == "hollysys") {
    return std::make_unique<HollysysProtocol>(cfg.can_id & 0x7F);  // 提取 CANopen 节点 ID (1-127)
  }
  if (type == "Ti5cra" || type == "ti5cra" || type == "Ti5CRA") {
    return std::make_unique<Ti5craProtocol>(cfg.can_id & 0xFF);    // 完整 CAN ID
  }
  throw std::runtime_error("Unknown motor protocol type: " + type);
}

/**
 * @brief 构造电机管理器
 * @param can CAN 接口实例（通常为 SocketCanInterface）
 * @throw std::invalid_argument 如果 CAN 接口为空
 */
MotorManager::MotorManager(std::unique_ptr<CanInterface> can) : can_(std::move(can)) {
  if (!can_) {
    throw std::invalid_argument("CanInterface is null");
  }
}

/**
 * @brief 配置电机列表
 * @param configs 电机配置列表
 * 
 * 根据配置创建每个电机的协议实例和运行时状态。
 * 会清除之前的所有电机配置。
 */
void MotorManager::configure(const std::vector<MotorConfig>& configs) {
  motors_.clear();
  motors_.reserve(configs.size());

  for (const auto& cfg : configs) {
    MotorInstance m;
    m.name = cfg.name;
    m.can_id = cfg.can_id;
    m.reduction = cfg.reduction;
    m.protocol = makeProtocolByType(cfg);  // 创建协议实例
    motors_.push_back(std::move(m));
  }
}

/**
 * @brief 根据 CAN ID 查找电机
 * @param can_id CAN 帧 ID
 * @return 电机实例指针，如果未找到返回 nullptr
 */
MotorInstance* MotorManager::findMotorById(uint32_t can_id) {
  for (auto& m : motors_) {
    if (m.can_id == can_id) {
      return &m;
    }
  }
  return nullptr;
}

/**
 * @brief 从 CAN 总线读取电机反馈数据
 * 
 * 非阻塞地读取所有可用的 CAN 帧，最多处理 200 帧以避免长时间占用。
 * 根据 CAN ID 匹配电机，调用对应协议的 parse() 方法解析帧。
 * 解析后通过 dynamic_cast 获取协议内部状态并更新到 MotorInstance。
 */
void MotorManager::read() {
  CanFrame f;
  // 批量读取 CAN 帧，最多 200 帧
  for (int i = 0; i < 200; ++i) {
    if (!can_->receive(f)) {
      break;  // 无更多数据可读
    }
    // 根据 CAN ID 查找对应的电机
    auto* m = findMotorById(f.id);
    if (!m || !m->protocol) {
      continue;  // 跳过未知的 CAN ID
    }

    // 调用协议解析函数
    m->protocol->parse(f);

    // 从协议对象提取状态到 MotorInstance
    // 注：这里使用 dynamic_cast 进行类型分发
    if (auto* p = dynamic_cast<TMotorProtocol*>(m->protocol.get())) {
      m->position = p->position();
      m->velocity = p->velocity();
      m->effort = p->effort();
    } else if (auto* p2 = dynamic_cast<MaxonProtocol*>(m->protocol.get())) {
      m->position = p2->position();
      m->velocity = p2->velocity();
      m->effort = p2->effort();
    } else if (auto* p3 = dynamic_cast<ElmoProtocol*>(m->protocol.get())) {
      m->position = p3->position();
      m->velocity = p3->velocity();
      m->effort = p3->effort();
    } else if (auto* p4 = dynamic_cast<HollysysProtocol*>(m->protocol.get())) {
      m->position = p4->position();
      m->velocity = p4->velocity();
      m->effort = p4->effort();
    } else if (auto* p5 = dynamic_cast<Ti5craProtocol*>(m->protocol.get())) {
      m->position = p5->position();
      m->velocity = p5->velocity();
      m->effort = p5->effort();
    }
  }
}

/**
 * @brief 向所有电机发送控制命令
 * 
 * 遍历所有电机，调用协议的 makeCommand() 方法生成 CAN 帧。
 * 将电机的 CAN ID 设置到帧中并发送到总线。
 */
void MotorManager::write() {
  for (auto& m : motors_) {
    if (!m.protocol) {
      continue;
    }
    // 生成控制命令帧
    auto f = m.protocol->makeCommand(m.cmd_position, m.cmd_velocity, m.cmd_effort);
    f.id = m.can_id;  // 设置 CAN ID
    (void)can_->send(f);  // 发送到总线
  }
}

}  // namespace motor_can_hw
