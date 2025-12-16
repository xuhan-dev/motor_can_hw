#include "motor_can_hw/socket_can_interface.hpp"

#include <errno.h>
#include <fcntl.h>
#include <linux/can.h>
#include <linux/can/raw.h>
#include <net/if.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>

#include <stdexcept>

namespace motor_can_hw {

/**
 * @brief 构造 SocketCAN 接口
 * 
 * 打开并配置 Linux SocketCAN 接口的步骤：
 * 1. 创建 PF_CAN 域的 SOCK_RAW 套接字
 * 2. 设置为非阻塞模式（O_NONBLOCK）
 * 3. 查询网络接口索引
 * 4. 绑定到指定的 CAN 接口
 */
SocketCanInterface::SocketCanInterface(std::string ifname) {
  // 创建 CAN 套接字
  fd_ = ::socket(PF_CAN, SOCK_RAW, CAN_RAW);
  if (fd_ < 0) {
    throw std::runtime_error("socket(PF_CAN) failed");
  }

  // 设置非阻塞模式，使 receive() 立即返回
  const int flags = ::fcntl(fd_, F_GETFL, 0);
  ::fcntl(fd_, F_SETFL, flags | O_NONBLOCK);

  // 获取网络接口索引
  struct ifreq ifr;
  ::memset(&ifr, 0, sizeof(ifr));
  if (ifname.size() >= sizeof(ifr.ifr_name)) {
    ::close(fd_);
    fd_ = -1;
    throw std::runtime_error("CAN interface name too long");
  }
  ::strncpy(ifr.ifr_name, ifname.c_str(), sizeof(ifr.ifr_name) - 1);

  if (::ioctl(fd_, SIOCGIFINDEX, &ifr) < 0) {
    ::close(fd_);
    fd_ = -1;
    throw std::runtime_error("ioctl(SIOCGIFINDEX) failed");
  }

  // 绑定到 CAN 接口
  struct sockaddr_can addr;
  ::memset(&addr, 0, sizeof(addr));
  addr.can_family = AF_CAN;
  addr.can_ifindex = ifr.ifr_ifindex;

  if (::bind(fd_, reinterpret_cast<struct sockaddr*>(&addr), sizeof(addr)) < 0) {
    ::close(fd_);
    fd_ = -1;
    throw std::runtime_error("bind(AF_CAN) failed");
  }
}

/**
 * @brief 析构函数，关闭套接字
 */
SocketCanInterface::~SocketCanInterface() {
  if (fd_ >= 0) {
    ::close(fd_);
    fd_ = -1;
  }
}

/**
 * @brief 发送 CAN 帧到总线
 * 
 * 将 CanFrame 结构转换为 Linux can_frame 结构并发送。
 * 固定发送 8 字节数据（can_dlc = 8）。
 */
bool SocketCanInterface::send(const CanFrame& frame) {
  if (fd_ < 0) {
    return false;
  }

  // 转换为 Linux can_frame 结构
  struct can_frame cf;
  ::memset(&cf, 0, sizeof(cf));
  cf.can_id = frame.id;
  cf.can_dlc = 8;  // 固定 8 字节
  ::memcpy(cf.data, frame.data, 8);

  const ssize_t n = ::write(fd_, &cf, sizeof(cf));
  return n == static_cast<ssize_t>(sizeof(cf));
}

/**
 * @brief 非阻塞接收 CAN 帧
 * 
 * 从套接字读取 CAN 帧并转换为 CanFrame 结构。
 * 非阻塞模式下，如果没有数据会立即返回 false。
 */
bool SocketCanInterface::receive(CanFrame& frame) {
  if (fd_ < 0) {
    return false;
  }

  struct can_frame cf;
  const ssize_t n = ::read(fd_, &cf, sizeof(cf));
  if (n < 0) {
    // EAGAIN/EWOULDBLOCK 表示没有数据可读（非阻塞模式）
    if (errno == EAGAIN || errno == EWOULDBLOCK) {
      return false;
    }
    return false;
  }
  if (n != static_cast<ssize_t>(sizeof(cf))) {
    return false;
  }

  frame.id = cf.can_id;
  ::memcpy(frame.data, cf.data, 8);
  return true;
}

}  // namespace motor_can_hw
