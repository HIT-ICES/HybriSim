#include "bridge/bridge_transport.hpp"

#include <atomic>
#include <deque>
#include <mutex>
#include <stdexcept>
#include <thread>
#include <utility>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#endif

namespace hybrisim::bridge {

#ifdef _WIN32
namespace {

class WinSockRuntime {
 public:
  WinSockRuntime() {
    WSADATA data{};
    if (WSAStartup(MAKEWORD(2, 2), &data) != 0) throw std::runtime_error("bridge transport: WSAStartup failed");
  }
  ~WinSockRuntime() { WSACleanup(); }
};

class WindowsIocpBridgeTransport final : public BridgeTransport {
 public:
  ~WindowsIocpBridgeTransport() override { shutdown(); }

  void start(TransportConfig config, FrameHandler frame_handler,
             FailureHandler failure_handler) override {
    if (config.host.empty() || config.port == 0 || config.lane_count == 0 ||
        config.lane_count > 32 || config.max_frame_bytes < kFrameHeaderSize ||
        config.send_queue_frames_per_lane == 0 || config.connect_timeout_ms == 0) {
      throw std::invalid_argument("bridge transport: invalid configuration");
    }
    bool expected = false;
    if (!started_.compare_exchange_strong(expected, true)) {
      throw std::logic_error("bridge transport: already started");
    }
    config_ = std::move(config);
    frame_handler_ = std::move(frame_handler);
    failure_handler_ = std::move(failure_handler);
    completion_port_ = CreateIoCompletionPort(INVALID_HANDLE_VALUE, nullptr, 0, 1);
    if (completion_port_ == nullptr) throw std::runtime_error("bridge transport: CreateIoCompletionPort failed");
    try {
      connect_lanes();
      worker_ = std::thread([this] { completion_loop(); });
      for (auto& lane : lanes_) post_receive(lane.get());
    } catch (...) {
      shutdown();
      throw;
    }
  }

  bool send(std::uint32_t lane_index, Frame frame) override {
    if (stopping_.load(std::memory_order_acquire) || lane_index >= lanes_.size()) return false;
    std::shared_ptr<std::vector<std::byte>> bytes;
    try {
      bytes = std::make_shared<std::vector<std::byte>>(serialize_frame(frame, config_.max_frame_bytes));
    } catch (...) {
      return false;
    }
    auto* lane = lanes_[lane_index].get();
    std::string failure;
    {
      std::lock_guard lock(lane->send_mutex);
      if (lane->send_queue.size() >= config_.send_queue_frames_per_lane) {
        send_queue_rejections_.fetch_add(1, std::memory_order_relaxed);
        return false;
      }
      lane->send_queue.push_back(std::move(bytes));
      if (!lane->send_active) {
        lane->send_active = true;
        failure = post_next_send_locked(lane);
      }
    }
    if (!failure.empty()) fail(std::move(failure));
    return failure.empty();
  }

  void shutdown() noexcept override {
    if (!started_.load(std::memory_order_acquire)) return;
    const bool first = !stopping_.exchange(true, std::memory_order_acq_rel);
    if (first) {
      for (auto& lane : lanes_) {
        if (lane->socket != INVALID_SOCKET) {
          CancelIoEx(reinterpret_cast<HANDLE>(lane->socket), nullptr);
          ::shutdown(lane->socket, SD_BOTH);
          closesocket(lane->socket);
          lane->socket = INVALID_SOCKET;
        }
      }
      if (completion_port_ != nullptr) PostQueuedCompletionStatus(completion_port_, 0, 0, nullptr);
    }
    if (worker_.joinable() && worker_.get_id() != std::this_thread::get_id()) worker_.join();
    if (completion_port_ != nullptr) {
      CloseHandle(completion_port_);
      completion_port_ = nullptr;
    }
    lanes_.clear();
  }

  TransportDiagnostics diagnostics() const noexcept override {
    return TransportDiagnostics{bytes_sent_.load(std::memory_order_relaxed),
                                bytes_received_.load(std::memory_order_relaxed),
                                frames_sent_.load(std::memory_order_relaxed),
                                frames_received_.load(std::memory_order_relaxed),
                                iocp_wakeups_.load(std::memory_order_relaxed),
                                send_queue_rejections_.load(std::memory_order_relaxed)};
  }

 private:
  struct Lane;
  enum class OperationKind { Receive, Send };
  struct Operation {
    OVERLAPPED overlapped{};
    OperationKind kind;
    Lane* lane = nullptr;
    std::shared_ptr<std::vector<std::byte>> bytes;
    std::size_t offset = 0;
    WSABUF buffer{};
  };
  struct Lane {
    std::uint32_t index = 0;
    SOCKET socket = INVALID_SOCKET;
    std::mutex send_mutex;
    std::deque<std::shared_ptr<std::vector<std::byte>>> send_queue;
    bool send_active = false;
    std::vector<std::byte> inbound;
    std::size_t consumed = 0;
  };

  void connect_lanes() {
    addrinfo hints{};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;
    addrinfo* addresses = nullptr;
    const auto port = std::to_string(config_.port);
    if (getaddrinfo(config_.host.c_str(), port.c_str(), &hints, &addresses) != 0) {
      throw std::runtime_error("bridge transport: resolve failed");
    }
    for (std::uint32_t index = 0; index < config_.lane_count; ++index) {
      auto lane = std::make_unique<Lane>();
      lane->index = index;
      for (auto* address = addresses; address != nullptr; address = address->ai_next) {
        SOCKET candidate = WSASocketW(address->ai_family, address->ai_socktype,
                                      address->ai_protocol, nullptr, 0, WSA_FLAG_OVERLAPPED);
        if (candidate == INVALID_SOCKET) continue;
        if (connect_with_timeout(candidate, address->ai_addr,
                                 static_cast<int>(address->ai_addrlen))) {
          lane->socket = candidate;
          break;
        }
        closesocket(candidate);
      }
      if (lane->socket == INVALID_SOCKET) {
        freeaddrinfo(addresses);
        throw std::runtime_error("bridge transport: connect failed");
      }
      BOOL no_delay = TRUE;
      setsockopt(lane->socket, IPPROTO_TCP, TCP_NODELAY,
                 reinterpret_cast<const char*>(&no_delay), sizeof(no_delay));
      if (CreateIoCompletionPort(reinterpret_cast<HANDLE>(lane->socket), completion_port_,
                                 reinterpret_cast<ULONG_PTR>(lane.get()), 0) == nullptr) {
        freeaddrinfo(addresses);
        throw std::runtime_error("bridge transport: associate socket with IOCP failed");
      }
      lanes_.push_back(std::move(lane));
    }
    freeaddrinfo(addresses);
  }

  bool connect_with_timeout(SOCKET socket, const sockaddr* address, int address_size) const {
    u_long nonblocking = 1;
    if (ioctlsocket(socket, FIONBIO, &nonblocking) != 0) return false;
    int result = ::connect(socket, address, address_size);
    if (result != 0) {
      const int error = WSAGetLastError();
      if (error != WSAEWOULDBLOCK && error != WSAEINPROGRESS) return false;
      fd_set writable;
      fd_set failed;
      FD_ZERO(&writable);
      FD_ZERO(&failed);
      FD_SET(socket, &writable);
      FD_SET(socket, &failed);
      timeval timeout{};
      timeout.tv_sec = static_cast<long>(config_.connect_timeout_ms / 1000U);
      timeout.tv_usec = static_cast<long>((config_.connect_timeout_ms % 1000U) * 1000U);
      result = select(0, nullptr, &writable, &failed, &timeout);
      if (result <= 0 || FD_ISSET(socket, &failed)) return false;
      int socket_error = 0;
      int error_size = sizeof(socket_error);
      if (getsockopt(socket, SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&socket_error),
                     &error_size) != 0 || socket_error != 0) return false;
    }
    nonblocking = 0;
    return ioctlsocket(socket, FIONBIO, &nonblocking) == 0;
  }

  void post_receive(Lane* lane) {
    auto* operation = new Operation{};
    operation->kind = OperationKind::Receive;
    operation->lane = lane;
    operation->bytes = std::make_shared<std::vector<std::byte>>(64U << 10U);
    operation->buffer.buf = reinterpret_cast<char*>(operation->bytes->data());
    operation->buffer.len = static_cast<ULONG>(operation->bytes->size());
    DWORD flags = 0;
    DWORD received = 0;
    outstanding_.fetch_add(1, std::memory_order_relaxed);
    const int result = WSARecv(lane->socket, &operation->buffer, 1, &received, &flags,
                               &operation->overlapped, nullptr);
    if (result == SOCKET_ERROR && WSAGetLastError() != WSA_IO_PENDING) {
      finish_operation(operation);
      fail("bridge transport: WSARecv failed");
    }
  }

  std::string post_next_send_locked(Lane* lane) {
    auto* operation = new Operation{};
    operation->kind = OperationKind::Send;
    operation->lane = lane;
    operation->bytes = lane->send_queue.front();
    operation->buffer.buf = reinterpret_cast<char*>(operation->bytes->data());
    operation->buffer.len = static_cast<ULONG>(operation->bytes->size());
    DWORD sent = 0;
    outstanding_.fetch_add(1, std::memory_order_relaxed);
    const int result = WSASend(lane->socket, &operation->buffer, 1, &sent, 0,
                               &operation->overlapped, nullptr);
    if (result == SOCKET_ERROR && WSAGetLastError() != WSA_IO_PENDING) {
      finish_operation(operation);
      lane->send_active = false;
      return "bridge transport: WSASend failed";
    }
    return {};
  }

  void completion_loop() noexcept {
    for (;;) {
      DWORD transferred = 0;
      ULONG_PTR key = 0;
      OVERLAPPED* overlapped = nullptr;
      const BOOL success = GetQueuedCompletionStatus(completion_port_, &transferred, &key,
                                                     &overlapped, INFINITE);
      iocp_wakeups_.fetch_add(1, std::memory_order_relaxed);
      if (overlapped == nullptr) {
        if (stopping_.load(std::memory_order_acquire) &&
            outstanding_.load(std::memory_order_acquire) == 0) break;
        continue;
      }
      auto* operation = reinterpret_cast<Operation*>(overlapped);
      if (!success || transferred == 0) {
        finish_operation(operation);
        if (!stopping_.load(std::memory_order_acquire)) fail("bridge transport: socket completion failed");
        continue;
      }
      if (operation->kind == OperationKind::Receive) {
        handle_receive(operation, transferred);
      } else {
        handle_send(operation, transferred);
      }
    }
  }

  void handle_receive(Operation* operation, DWORD transferred) {
    Lane* lane = operation->lane;
    bytes_received_.fetch_add(transferred, std::memory_order_relaxed);
    lane->inbound.insert(lane->inbound.end(), operation->bytes->begin(),
                         operation->bytes->begin() + transferred);
    finish_operation(operation);
    try {
      parse_available(lane);
    } catch (const std::exception& error) {
      fail(error.what());
      return;
    }
    if (!stopping_.load(std::memory_order_acquire)) post_receive(lane);
  }

  void parse_available(Lane* lane) {
    while (lane->inbound.size() - lane->consumed >= kFrameHeaderSize) {
      std::array<std::byte, kFrameHeaderSize> raw{};
      std::copy_n(lane->inbound.begin() + static_cast<std::ptrdiff_t>(lane->consumed), raw.size(),
                  raw.begin());
      const auto header = decode_frame_header(raw, config_.max_frame_bytes);
      const auto frame_size = kFrameHeaderSize + header.metadata_bytes + header.body_bytes;
      if (lane->inbound.size() - lane->consumed < frame_size) break;
      const auto begin = lane->inbound.begin() + static_cast<std::ptrdiff_t>(lane->consumed);
      Frame frame = parse_frame(std::span<const std::byte>(&*begin, frame_size),
                                config_.max_frame_bytes);
      lane->consumed += frame_size;
      frames_received_.fetch_add(1, std::memory_order_relaxed);
      frame_handler_(lane->index, std::move(frame));
    }
    if (lane->consumed == lane->inbound.size()) {
      lane->inbound.clear();
      lane->consumed = 0;
    } else if (lane->consumed >= (1U << 20U)) {
      lane->inbound.erase(lane->inbound.begin(),
                          lane->inbound.begin() + static_cast<std::ptrdiff_t>(lane->consumed));
      lane->consumed = 0;
    }
  }

  void handle_send(Operation* operation, DWORD transferred) {
    bytes_sent_.fetch_add(transferred, std::memory_order_relaxed);
    operation->offset += transferred;
    if (operation->offset < operation->bytes->size()) {
      operation->overlapped = {};
      operation->buffer.buf = reinterpret_cast<char*>(operation->bytes->data() + operation->offset);
      operation->buffer.len = static_cast<ULONG>(operation->bytes->size() - operation->offset);
      DWORD sent = 0;
      const int result = WSASend(operation->lane->socket, &operation->buffer, 1, &sent, 0,
                                 &operation->overlapped, nullptr);
      if (result == SOCKET_ERROR && WSAGetLastError() != WSA_IO_PENDING) {
        finish_operation(operation);
        fail("bridge transport: partial WSASend failed");
      }
      return;
    }
    Lane* lane = operation->lane;
    finish_operation(operation);
    frames_sent_.fetch_add(1, std::memory_order_relaxed);
    std::string failure;
    {
      std::lock_guard lock(lane->send_mutex);
      if (!lane->send_queue.empty()) lane->send_queue.pop_front();
      if (lane->send_queue.empty()) {
        lane->send_active = false;
      } else {
        failure = post_next_send_locked(lane);
      }
    }
    if (!failure.empty()) fail(std::move(failure));
  }

  void finish_operation(Operation* operation) noexcept {
    delete operation;
    if (outstanding_.fetch_sub(1, std::memory_order_acq_rel) == 1 &&
        stopping_.load(std::memory_order_acquire) && completion_port_ != nullptr) {
      PostQueuedCompletionStatus(completion_port_, 0, 0, nullptr);
    }
  }

  void fail(std::string reason) noexcept {
    bool expected = false;
    if (!failed_.compare_exchange_strong(expected, true)) return;
    try {
      failure_handler_(std::move(reason));
    } catch (...) {
    }
  }

  WinSockRuntime winsock_;
  TransportConfig config_;
  FrameHandler frame_handler_;
  FailureHandler failure_handler_;
  HANDLE completion_port_ = nullptr;
  std::vector<std::unique_ptr<Lane>> lanes_;
  std::thread worker_;
  std::atomic<bool> started_{false};
  std::atomic<bool> stopping_{false};
  std::atomic<bool> failed_{false};
  std::atomic<std::uint64_t> outstanding_{0};
  std::atomic<std::uint64_t> bytes_sent_{0};
  std::atomic<std::uint64_t> bytes_received_{0};
  std::atomic<std::uint64_t> frames_sent_{0};
  std::atomic<std::uint64_t> frames_received_{0};
  std::atomic<std::uint64_t> iocp_wakeups_{0};
  std::atomic<std::uint64_t> send_queue_rejections_{0};
};

}  // namespace

std::unique_ptr<BridgeTransport> make_bridge_transport() {
  return std::make_unique<WindowsIocpBridgeTransport>();
}

#else

namespace {
class UnsupportedBridgeTransport final : public BridgeTransport {
 public:
  void start(TransportConfig, FrameHandler, FailureHandler) override {
    throw std::runtime_error("bridge transport is not implemented on Linux yet");
  }
  bool send(std::uint32_t, Frame) override { return false; }
  void shutdown() noexcept override {}
  TransportDiagnostics diagnostics() const noexcept override { return {}; }
};
}  // namespace

std::unique_ptr<BridgeTransport> make_bridge_transport() {
  return std::make_unique<UnsupportedBridgeTransport>();
}

#endif

}  // namespace hybrisim::bridge
