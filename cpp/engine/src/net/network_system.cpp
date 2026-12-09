#include "b2d/net/network_system.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <thread>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
#endif

namespace b2d {

namespace {

struct WinsockGuard {
  WinsockGuard() {
#ifdef _WIN32
    WSADATA data;
    WSAStartup(MAKEWORD(2, 2), &data);
#endif
  }
  ~WinsockGuard() {
#ifdef _WIN32
    WSACleanup();
#endif
  }
};

WinsockGuard& winsock() {
  static WinsockGuard guard;
  return guard;
}

[[nodiscard]] std::uint16_t mixChecksum(const std::vector<std::uint8_t>& bytes) {
  std::uint32_t hash = 2166136261u;
  for (const std::uint8_t value : bytes) {
    hash ^= value;
    hash *= 16777619u;
  }
  return static_cast<std::uint16_t>((hash >> 16) ^ (hash & 0xffffu));
}

}

std::string NetAddress::toString() const {
  return host + ":" + std::to_string(port);
}

void PacketBuffer::clear() noexcept {
  bytes_.clear();
  position_ = 0;
  valid_ = true;
}

void PacketBuffer::writeByte(std::uint8_t value) { bytes_.push_back(value); }

void PacketBuffer::writeBytes(const void* data, std::size_t size) {
  const auto* bytes = static_cast<const std::uint8_t*>(data);
  bytes_.insert(bytes_.end(), bytes, bytes + size);
}

void PacketBuffer::writeU16(std::uint16_t value) {
  writeByte(static_cast<std::uint8_t>(value & 0xffu));
  writeByte(static_cast<std::uint8_t>((value >> 8) & 0xffu));
}

void PacketBuffer::writeU32(std::uint32_t value) {
  for (int index = 0; index < 4; ++index) writeByte(static_cast<std::uint8_t>((value >> (index * 8)) & 0xffu));
}

void PacketBuffer::writeU64(std::uint64_t value) {
  for (int index = 0; index < 8; ++index) writeByte(static_cast<std::uint8_t>((value >> (index * 8)) & 0xffu));
}

void PacketBuffer::writeFloat(float value) {
  std::uint32_t bits = 0;
  std::memcpy(&bits, &value, sizeof(bits));
  writeU32(bits);
}

void PacketBuffer::writeDouble(double value) {
  std::uint64_t bits = 0;
  std::memcpy(&bits, &value, sizeof(bits));
  writeU64(bits);
}

void PacketBuffer::writeBool(bool value) { writeByte(value ? 1u : 0u); }

void PacketBuffer::writeString(const std::string& value) {
  writeU16(static_cast<std::uint16_t>(value.size()));
  writeBytes(value.data(), value.size());
}

void PacketBuffer::writeVec2(const Vec2& value) {
  writeFloat(value.x);
  writeFloat(value.y);
}

std::uint8_t PacketBuffer::readByte() {
  if (position_ >= bytes_.size()) {
    valid_ = false;
    return 0;
  }
  return bytes_[position_++];
}

void PacketBuffer::readBytes(void* data, std::size_t size) {
  if (position_ + size > bytes_.size()) {
    valid_ = false;
    return;
  }
  std::memcpy(data, bytes_.data() + position_, size);
  position_ += size;
}

std::uint16_t PacketBuffer::readU16() {
  const std::uint16_t low = readByte();
  const std::uint16_t high = readByte();
  return static_cast<std::uint16_t>(low | (high << 8));
}

std::uint32_t PacketBuffer::readU32() {
  std::uint32_t value = 0;
  for (int index = 0; index < 4; ++index) {
    value |= static_cast<std::uint32_t>(readByte()) << (index * 8);
  }
  return value;
}

std::uint64_t PacketBuffer::readU64() {
  std::uint64_t value = 0;
  for (int index = 0; index < 8; ++index) {
    value |= static_cast<std::uint64_t>(readByte()) << (index * 8);
  }
  return value;
}

float PacketBuffer::readFloat() {
  const std::uint32_t bits = readU32();
  float value = 0.0f;
  std::memcpy(&value, &bits, sizeof(value));
  return value;
}

double PacketBuffer::readDouble() {
  const std::uint64_t bits = readU64();
  double value = 0.0;
  std::memcpy(&value, &bits, sizeof(value));
  return value;
}

bool PacketBuffer::readBool() { return readByte() != 0u; }

std::string PacketBuffer::readString() {
  const std::uint16_t length = readU16();
  if (position_ + length > bytes_.size()) {
    valid_ = false;
    return {};
  }
  std::string value(reinterpret_cast<const char*>(bytes_.data() + position_), length);
  position_ += length;
  return value;
}

Vec2 PacketBuffer::readVec2() {
  const float x = readFloat();
  const float y = readFloat();
  return Vec2{x, y};
}

void PacketBuffer::setData(const std::vector<std::uint8_t>& bytes) {
  bytes_ = bytes;
  position_ = 0;
  valid_ = true;
}

std::uint16_t PacketSerializer::checksum(const std::vector<std::uint8_t>& bytes) { return mixChecksum(bytes); }

std::vector<std::uint8_t> PacketSerializer::encode(const Packet& packet) {
  PacketBuffer buffer;
  buffer.writeByte(static_cast<std::uint8_t>(packet.header.kind));
  buffer.writeByte(static_cast<std::uint8_t>(packet.header.channel));
  buffer.writeU16(packet.header.channelId);
  buffer.writeU32(packet.header.sequence);
  buffer.writeU32(packet.header.ack);
  buffer.writeU32(packet.header.ackBits);
  buffer.writeU16(static_cast<std::uint16_t>(packet.payload.size()));
  buffer.writeBytes(packet.payload.data(), packet.payload.size());
  std::vector<std::uint8_t> bytes = buffer.data();
  const std::uint16_t sum = mixChecksum(bytes);
  bytes.push_back(static_cast<std::uint8_t>(sum & 0xffu));
  bytes.push_back(static_cast<std::uint8_t>((sum >> 8) & 0xffu));
  return bytes;
}

bool PacketSerializer::decode(const std::vector<std::uint8_t>& bytes, Packet& out) {
  if (bytes.size() < 18u) return false;
  const std::size_t payloadEnd = bytes.size() - 2u;
  const std::vector<std::uint8_t> body(bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(payloadEnd));
  const std::uint16_t expected =
      static_cast<std::uint16_t>(bytes[payloadEnd] | (static_cast<std::uint16_t>(bytes[payloadEnd + 1u]) << 8));
  if (mixChecksum(body) != expected) return false;
  PacketBuffer buffer;
  buffer.setData(body);
  out.header.kind = static_cast<PacketKind>(buffer.readByte());
  out.header.channel = static_cast<ChannelKind>(buffer.readByte());
  out.header.channelId = buffer.readU16();
  out.header.sequence = buffer.readU32();
  out.header.ack = buffer.readU32();
  out.header.ackBits = buffer.readU32();
  const std::uint16_t size = buffer.readU16();
  if (!buffer.valid()) return false;
  out.payload.clear();
  if (size > 0u) {
    if (buffer.position() + size > body.size()) return false;
    out.payload.assign(body.begin() + static_cast<std::ptrdiff_t>(buffer.position()),
                       body.begin() + static_cast<std::ptrdiff_t>(buffer.position() + size));
  }
  out.header.size = size;
  out.header.checksum = expected;
  return true;
}

std::uint32_t PacketSerializer::sequenceGreater(std::uint32_t a, std::uint32_t b) noexcept {
  return (a > b && a - b <= 0x80000000u) || (b > a && b - a > 0x80000000u) ? 1u : 0u;
}

bool PacketSerializer::isNewer(std::uint32_t incoming, std::uint32_t current) noexcept {
  return sequenceGreater(incoming, current) != 0u;
}

ReliableQueue::ReliableQueue(double timeout) : timeout_(timeout) {}

std::uint32_t ReliableQueue::push(std::vector<std::uint8_t> payload, double now) {
  const std::uint32_t sequence = nextSequence_++;
  Entry entry;
  entry.payload = std::move(payload);
  entry.lastSent = now;
  entry.attempts = 1;
  entries_[sequence] = std::move(entry);
  ++sent_;
  return sequence;
}

bool ReliableQueue::acknowledge(std::uint32_t sequence) {
  const auto found = entries_.find(sequence);
  if (found == entries_.end()) return false;
  entries_.erase(found);
  ++acked_;
  return true;
}

std::vector<std::uint32_t> ReliableQueue::collectResend(double now) {
  std::vector<std::uint32_t> out;
  for (auto& entry : entries_) {
    if (now - entry.second.lastSent < timeout_) continue;
    if (entry.second.attempts >= maxRetries_) {
      ++dropped_;
      continue;
    }
    entry.second.lastSent = now;
    ++entry.second.attempts;
    ++resends_;
    out.push_back(entry.first);
  }
  return out;
}

void ReliableQueue::clear() {
  entries_.clear();
  nextSequence_ = 1;
}

bool LoopbackTransport::open(const NetAddress& address) {
  address_ = address;
  open_ = true;
  return true;
}

void LoopbackTransport::close() {
  open_ = false;
  queue_.clear();
}

double LoopbackTransport::randomUnit() {
  seed_ ^= seed_ << 13;
  seed_ ^= seed_ >> 7;
  seed_ ^= seed_ << 17;
  return static_cast<double>(seed_ % 1000000ull) / 1000000.0;
}

bool LoopbackTransport::send(const NetAddress& to, const std::vector<std::uint8_t>& bytes) {
  if (!open_) return false;
  if (loss_ > 0.0 && randomUnit() < loss_) {
    ++lost_;
    return true;
  }
  Queued entry;
  entry.from = address_;
  entry.bytes = bytes;
  entry.deliverAt = clock_ + latency_ + (jitter_ > 0.0 ? randomUnit() * jitter_ : 0.0);
  queue_.push_back(std::move(entry));
  (void)to;
  return true;
}

bool LoopbackTransport::receive(NetAddress& from, std::vector<std::uint8_t>& bytes) {
  if (queue_.empty()) return false;
  Queued& entry = queue_.front();
  if (entry.deliverAt > clock_) return false;
  from = entry.from;
  bytes = entry.bytes;
  queue_.pop_front();
  ++delivered_;
  return true;
}

void LoopbackTransport::poll(double deltaTime) { clock_ += deltaTime; }

void LoopbackTransport::inject(const NetAddress& from, const std::vector<std::uint8_t>& bytes) {
  Queued entry;
  entry.from = from;
  entry.bytes = bytes;
  entry.deliverAt = clock_;
  queue_.push_back(std::move(entry));
}

UdpTransport::~UdpTransport() { close(); }

bool UdpTransport::open(const NetAddress& address) {
  winsock();
  address_ = address;
#ifdef _WIN32
  const int handle = static_cast<int>(::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP));
  if (handle == static_cast<int>(INVALID_SOCKET)) {
    lastError_ = "socket() failed";
    return false;
  }
  sockaddr_in local{};
  local.sin_family = AF_INET;
  local.sin_port = htons(address.port);
  local.sin_addr.s_addr = INADDR_ANY;
  if (::bind(handle, reinterpret_cast<sockaddr*>(&local), sizeof(local)) != 0) {
    lastError_ = "bind() failed";
    ::closesocket(handle);
    return false;
  }
  u_long mode = nonBlocking_ ? 1ul : 0ul;
  ::ioctlsocket(handle, FIONBIO, &mode);
  socket_ = handle;
  open_ = true;
  return true;
#else
  lastError_ = "udp transport requires a windows build";
  return false;
#endif
}

void UdpTransport::close() {
#ifdef _WIN32
  if (socket_ >= 0) ::closesocket(static_cast<SOCKET>(socket_));
#endif
  socket_ = -1;
  open_ = false;
}

bool UdpTransport::send(const NetAddress& to, const std::vector<std::uint8_t>& bytes) {
  if (!open_) return false;
#ifdef _WIN32
  sockaddr_in remote{};
  remote.sin_family = AF_INET;
  remote.sin_port = htons(to.port);
  ::inet_pton(AF_INET, to.host.c_str(), &remote.sin_addr.s_addr);
  const int sent = ::sendto(static_cast<SOCKET>(socket_), reinterpret_cast<const char*>(bytes.data()),
                            static_cast<int>(bytes.size()), 0, reinterpret_cast<sockaddr*>(&remote), sizeof(remote));
  if (sent < 0) {
    lastError_ = "sendto() failed";
    return false;
  }
  return true;
#else
  (void)to;
  (void)bytes;
  return false;
#endif
}

bool UdpTransport::receive(NetAddress& from, std::vector<std::uint8_t>& bytes) {
  if (!open_) return false;
#ifdef _WIN32
  sockaddr_in remote{};
  int remoteSize = static_cast<int>(sizeof(remote));
  std::uint8_t buffer[2048];
  const int received = ::recvfrom(static_cast<SOCKET>(socket_), reinterpret_cast<char*>(buffer), sizeof(buffer), 0,
                                  reinterpret_cast<sockaddr*>(&remote), &remoteSize);
  if (received <= 0) return false;
  char host[INET_ADDRSTRLEN] = {};
  inet_ntop(AF_INET, &remote.sin_addr, host, sizeof(host));
  from.host = host;
  from.port = ntohs(remote.sin_port);
  bytes.assign(buffer, buffer + received);
  return true;
#else
  (void)from;
  (void)bytes;
  return false;
#endif
}

TcpTransport::~TcpTransport() { close(); }

bool TcpTransport::open(const NetAddress& address) {
  winsock();
  address_ = address;
#ifdef _WIN32
  const SOCKET handle = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
  if (handle == INVALID_SOCKET) {
    lastError_ = "socket() failed";
    return false;
  }
  sockaddr_in remote{};
  remote.sin_family = AF_INET;
  remote.sin_port = htons(address.port);
  ::inet_pton(AF_INET, address.host.c_str(), &remote.sin_addr.s_addr);
  if (::connect(handle, reinterpret_cast<sockaddr*>(&remote), sizeof(remote)) != 0) {
    lastError_ = "connect() failed";
    ::closesocket(handle);
    return false;
  }
  socket_ = static_cast<int>(handle);
  open_ = true;
  return true;
#else
  lastError_ = "tcp transport requires a windows build";
  return false;
#endif
}

bool TcpTransport::listen(const NetAddress& address) {
  winsock();
  address_ = address;
#ifdef _WIN32
  const SOCKET handle = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
  if (handle == INVALID_SOCKET) {
    lastError_ = "socket() failed";
    return false;
  }
  int reuse = 1;
  ::setsockopt(handle, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&reuse), sizeof(reuse));
  sockaddr_in local{};
  local.sin_family = AF_INET;
  local.sin_port = htons(address.port);
  local.sin_addr.s_addr = INADDR_ANY;
  if (::bind(handle, reinterpret_cast<sockaddr*>(&local), sizeof(local)) != 0) {
    lastError_ = "bind() failed";
    ::closesocket(handle);
    return false;
  }
  if (::listen(handle, SOMAXCONN) != 0) {
    lastError_ = "listen() failed";
    ::closesocket(handle);
    return false;
  }
  listenSocket_ = static_cast<int>(handle);
  listening_ = true;
  return true;
#else
  lastError_ = "tcp transport requires a windows build";
  return false;
#endif
}

bool TcpTransport::accept(std::string& peerAddress) {
  if (!listening_) return false;
#ifdef _WIN32
  sockaddr_in remote{};
  int remoteSize = static_cast<int>(sizeof(remote));
  const SOCKET handle =
      ::accept(static_cast<SOCKET>(listenSocket_), reinterpret_cast<sockaddr*>(&remote), &remoteSize);
  if (handle == INVALID_SOCKET) return false;
  char host[INET_ADDRSTRLEN] = {};
  inet_ntop(AF_INET, &remote.sin_addr, host, sizeof(host));
  peerAddress = std::string(host) + ":" + std::to_string(ntohs(remote.sin_port));
  socket_ = static_cast<int>(handle);
  open_ = true;
  return true;
#else
  (void)peerAddress;
  return false;
#endif
}

void TcpTransport::close() {
#ifdef _WIN32
  if (socket_ >= 0) ::closesocket(static_cast<SOCKET>(socket_));
  if (listenSocket_ >= 0) ::closesocket(static_cast<SOCKET>(listenSocket_));
#endif
  socket_ = -1;
  listenSocket_ = -1;
  open_ = false;
  listening_ = false;
}

bool TcpTransport::send(const NetAddress& to, const std::vector<std::uint8_t>& bytes) {
  if (!open_) return false;
#ifdef _WIN32
  const std::uint32_t length = static_cast<std::uint32_t>(bytes.size());
  std::uint8_t header[4] = {static_cast<std::uint8_t>(length & 0xffu), static_cast<std::uint8_t>((length >> 8) & 0xffu),
                            static_cast<std::uint8_t>((length >> 16) & 0xffu),
                            static_cast<std::uint8_t>((length >> 24) & 0xffu)};
  if (::send(static_cast<SOCKET>(socket_), reinterpret_cast<const char*>(header), 4, 0) != 4) {
    lastError_ = "send() failed";
    return false;
  }
  if (bytes.empty()) return true;
  const int sent = ::send(static_cast<SOCKET>(socket_), reinterpret_cast<const char*>(bytes.data()),
                          static_cast<int>(bytes.size()), 0);
  (void)to;
  return sent == static_cast<int>(bytes.size());
#else
  (void)to;
  (void)bytes;
  return false;
#endif
}

bool TcpTransport::receive(NetAddress& from, std::vector<std::uint8_t>& bytes) {
  if (!open_) return false;
#ifdef _WIN32
  std::uint8_t header[4] = {};
  const int got = ::recv(static_cast<SOCKET>(socket_), reinterpret_cast<char*>(header), 4, 0);
  if (got != 4) return false;
  const std::uint32_t length = static_cast<std::uint32_t>(header[0]) | (static_cast<std::uint32_t>(header[1]) << 8) |
                               (static_cast<std::uint32_t>(header[2]) << 16) |
                               (static_cast<std::uint32_t>(header[3]) << 24);
  bytes.assign(length, 0u);
  if (length > 0u) {
    const int received = ::recv(static_cast<SOCKET>(socket_), reinterpret_cast<char*>(bytes.data()),
                                static_cast<int>(length), 0);
    if (received <= 0) return false;
    bytes.resize(static_cast<std::size_t>(received));
  }
  from = address_;
  return true;
#else
  (void)from;
  (void)bytes;
  return false;
#endif
}

SnapshotBuffer::SnapshotBuffer(double historySeconds) : historySeconds_(historySeconds) {}

void SnapshotBuffer::push(const NetworkObjectState& state, double now) {
  auto& samples = historyData_[state.objectId];
  samples.push_back(Sample{now, state});
  prune(now);
}

void SnapshotBuffer::push(const std::vector<NetworkObjectState>& states, double now) {
  for (const NetworkObjectState& state : states) push(state, now);
}

bool SnapshotBuffer::sample(std::uint32_t objectId, double atTime, NetworkObjectState& out) const {
  const auto found = historyData_.find(objectId);
  if (found == historyData_.end() || found->second.empty()) return false;
  const auto& samples = found->second;
  if (atTime <= samples.front().time) {
    out = samples.front().state;
    return true;
  }
  if (atTime >= samples.back().time) {
    out = samples.back().state;
    return true;
  }
  for (std::size_t index = 1; index < samples.size(); ++index) {
    if (samples[index].time < atTime) continue;
    const Sample& previous = samples[index - 1u];
    const Sample& next = samples[index];
    const double span = next.time - previous.time;
    const Scalar alpha = span > 0.0 ? static_cast<Scalar>((atTime - previous.time) / span) : Scalar{0};
    out = previous.state;
    out.position = previous.state.position.lerped(next.state.position, alpha);
    out.velocity = previous.state.velocity.lerped(next.state.velocity, alpha);
    out.rotation = lerpAngle(previous.state.rotation, next.state.rotation, alpha);
    return true;
  }
  out = samples.back().state;
  return true;
}

bool SnapshotBuffer::latest(std::uint32_t objectId, NetworkObjectState& out) const {
  const auto found = historyData_.find(objectId);
  if (found == historyData_.end() || found->second.empty()) return false;
  out = found->second.back().state;
  return true;
}

void SnapshotBuffer::prune(double now) {
  for (auto& entry : historyData_) {
    auto& samples = entry.second;
    while (samples.size() > 2u && now - samples.front().time > historySeconds_) samples.pop_front();
  }
}

void SnapshotBuffer::clear() { historyData_.clear(); }

std::size_t SnapshotBuffer::samples(std::uint32_t objectId) const {
  const auto found = historyData_.find(objectId);
  return found == historyData_.end() ? 0u : found->second.size();
}

bool NetworkInterpolator::interpolate(std::uint32_t objectId, NetworkObjectState& out) {
  if (buffer_ == nullptr) return false;
  const double now = clock_ ? clock_() : 0.0;
  const double target = now - settings_.interpolationDelay - latency_;
  if (buffer_->sample(objectId, target, out)) {
    if (settings_.extrapolate) {
      NetworkObjectState latest;
      if (buffer_->latest(objectId, latest)) {
        const double ahead = target - now;
        if (ahead > 0.0 && ahead < settings_.extrapolationLimit) {
          out.position = latest.position + latest.velocity * static_cast<Scalar>(ahead);
          ++extrapolated_;
        }
      }
    }
    return true;
  }
  return false;
}

Vec2 NetworkInterpolator::interpolatePosition(const NetworkObjectState& from, const NetworkObjectState& to,
                                              Scalar alpha) const {
  return from.position.lerped(to.position, clamp01(alpha));
}

Scalar NetworkInterpolator::interpolateAngle(Scalar from, Scalar to, Scalar alpha) const {
  return lerpAngle(from, to, clamp01(alpha));
}

void ClientPrediction::reset(const Vec2& position, const Vec2& velocity) {
  position_ = position;
  velocity_ = velocity;
  tick_ = 0;
  history_.clear();
}

void ClientPrediction::pushInput(const PredictedInput& input, double deltaTime) {
  if (!settings_.enabled || !simulate_) return;
  PredictedInput applied = input;
  applied.tick = ++tick_;
  HistoryEntry entry;
  entry.input = applied;
  entry.deltaTime = deltaTime;
  position_ = simulate_(position_, velocity_, applied, deltaTime);
  entry.position = position_;
  entry.velocity = velocity_;
  history_.push_back(entry);
  if (history_.size() > static_cast<std::size_t>(settings_.maxRollback)) history_.erase(history_.begin());
}

std::size_t ClientPrediction::reconcile(const Vec2& serverPosition, std::uint32_t acknowledgedTick) {
  if (!settings_.enabled) return 0u;
  const Scalar correction = (serverPosition - position_).length();
  lastCorrection_ = correction;
  if (correction <= static_cast<Scalar>(settings_.reconcileThreshold)) {
    history_.erase(std::remove_if(history_.begin(), history_.end(), [acknowledgedTick](const HistoryEntry& entry) {
                     return entry.input.tick <= acknowledgedTick;
                   }),
                   history_.end());
    return 0u;
  }
  position_ = serverPosition;
  std::size_t replayed = 0;
  for (const HistoryEntry& entry : history_) {
    if (entry.input.tick <= acknowledgedTick) continue;
    position_ = simulate_(position_, velocity_, entry.input, entry.deltaTime);
    ++replayed;
  }
  history_.erase(std::remove_if(history_.begin(), history_.end(), [acknowledgedTick](const HistoryEntry& entry) {
                   return entry.input.tick <= acknowledgedTick;
                 }),
                 history_.end());
  ++rollbacks_;
  return replayed;
}

void LagCompensator::record(std::uint32_t objectId, const NetworkObjectState& state, double now) {
  auto& entries = historyData_[objectId];
  entries.push_back(Entry{now, state});
  prune(now);
}

bool LagCompensator::rewind(std::uint32_t objectId, double atTime, NetworkObjectState& out) const {
  const auto found = historyData_.find(objectId);
  if (found == historyData_.end() || found->second.empty()) return false;
  const auto& entries = found->second;
  const Entry* best = &entries.front();
  double bestDelta = std::fabs(entries.front().time - atTime);
  for (const Entry& entry : entries) {
    const double delta = std::fabs(entry.time - atTime);
    if (delta < bestDelta) {
      bestDelta = delta;
      best = &entry;
    }
  }
  out = best->state;
  ++rewinds_;
  return true;
}

double LagCompensator::rewindTime(double now, double rtt) const { return now - rtt * 0.5; }

bool LagCompensator::hitTest(std::uint32_t objectId, const Vec2& point, double atTime, Scalar radius) const {
  NetworkObjectState state;
  if (!rewind(objectId, atTime, state)) return false;
  return (state.position - point).length() <= radius;
}

void LagCompensator::prune(double now) {
  for (auto& entry : historyData_) {
    auto& entries = entry.second;
    while (entries.size() > 2u && now - entries.front().time > historySeconds_) entries.pop_front();
  }
}

void LagCompensator::clear() { historyData_.clear(); }

std::size_t LagCompensator::samples(std::uint32_t objectId) const {
  const auto found = historyData_.find(objectId);
  return found == historyData_.end() ? 0u : found->second.size();
}

void RpcRegistry::registerRpc(const std::string& name, Handler handler) {
  if (name.empty() || !handler) return;
  handlers_[name] = std::move(handler);
}

bool RpcRegistry::unregisterRpc(const std::string& name) { return handlers_.erase(name) > 0u; }

bool RpcRegistry::has(const std::string& name) const { return handlers_.find(name) != handlers_.end(); }

std::vector<std::string> RpcRegistry::names() const {
  std::vector<std::string> out;
  out.reserve(handlers_.size());
  for (const auto& entry : handlers_) out.push_back(entry.first);
  std::sort(out.begin(), out.end());
  return out;
}

bool RpcRegistry::invoke(const std::string& name, const PacketBuffer& arguments, PeerId sender) {
  const auto found = handlers_.find(name);
  if (found == handlers_.end()) {
    ++failures_;
    return false;
  }
  ++invocations_;
  found->second(arguments, sender);
  return true;
}

void NetworkEventBus::subscribe(const std::string& name, Handler handler) {
  if (name.empty() || !handler) return;
  handlers_[name].push_back(std::move(handler));
}

bool NetworkEventBus::unsubscribe(const std::string& name) { return handlers_.erase(name) > 0u; }

void NetworkEventBus::dispatch(const NetworkEvent& event) {
  const auto found = handlers_.find(event.name);
  if (found == handlers_.end()) {
    ++unhandled_;
    return;
  }
  ++dispatched_;
  for (const Handler& handler : found->second) handler(event);
}

void NetworkEventBus::dispatchAll(const std::vector<NetworkEvent>& events) {
  for (const NetworkEvent& event : events) dispatch(event);
}

std::size_t NetworkEventBus::subscribers(const std::string& name) const {
  const auto found = handlers_.find(name);
  return found == handlers_.end() ? 0u : found->second.size();
}

void NetworkEventBus::clear() { handlers_.clear(); }

bool LobbySystem::join(PeerId peer, const std::string& name, bool host) {
  if (peer == nullPeer || state_.started || state_.locked) return false;
  if (state_.players.find(peer) != state_.players.end()) return false;
  if (state_.players.size() >= maxPlayers_) return false;
  LobbyPlayer player;
  player.peer = peer;
  player.name = name.empty() ? "Player" + std::to_string(peer) : name;
  player.host = host || state_.players.empty();
  player.ready = player.host;
  state_.players[peer] = player;
  return true;
}

bool LobbySystem::leave(PeerId peer) {
  const auto found = state_.players.find(peer);
  if (found == state_.players.end()) return false;
  const bool wasHost = found->second.host;
  state_.players.erase(found);
  if (wasHost && !state_.players.empty()) state_.players.begin()->second.host = true;
  return true;
}

bool LobbySystem::setReady(PeerId peer, bool ready) {
  const auto found = state_.players.find(peer);
  if (found == state_.players.end()) return false;
  found->second.ready = ready;
  return true;
}

bool LobbySystem::setTeam(PeerId peer, std::uint32_t team) {
  const auto found = state_.players.find(peer);
  if (found == state_.players.end()) return false;
  found->second.team = team;
  return true;
}

bool LobbySystem::setScene(const std::string& scene) {
  state_.scene = scene;
  return true;
}

bool LobbySystem::start() {
  if (state_.started || state_.players.empty()) return false;
  if (!allReady()) return false;
  state_.started = true;
  return true;
}

void LobbySystem::reset() {
  state_.players.clear();
  state_.started = false;
  state_.locked = false;
}

bool LobbySystem::has(PeerId peer) const { return state_.players.find(peer) != state_.players.end(); }

const LobbyPlayer* LobbySystem::player(PeerId peer) const {
  const auto found = state_.players.find(peer);
  return found == state_.players.end() ? nullptr : &found->second;
}

bool LobbySystem::allReady() const {
  if (state_.players.empty()) return false;
  for (const auto& entry : state_.players) {
    if (!entry.second.ready) return false;
  }
  return true;
}

PeerId LobbySystem::host() const {
  for (const auto& entry : state_.players) {
    if (entry.second.host) return entry.first;
  }
  return nullPeer;
}

std::vector<LobbyPlayer> LobbySystem::players() const {
  std::vector<LobbyPlayer> out;
  out.reserve(state_.players.size());
  for (const auto& entry : state_.players) out.push_back(entry.second);
  return out;
}

SaveValue LobbySystem::serialize() const {
  SaveValue out = SaveValue::makeObject();
  out["name"] = SaveValue::makeString(state_.name);
  out["scene"] = SaveValue::makeString(state_.scene);
  out["maxPlayers"] = SaveValue::makeNumber(static_cast<double>(maxPlayers_));
  out["started"] = SaveValue::makeBool(state_.started);
  out["locked"] = SaveValue::makeBool(state_.locked);
  SaveValue list = SaveValue::makeArray();
  for (const auto& entry : state_.players) {
    SaveValue item = SaveValue::makeObject();
    item["peer"] = SaveValue::makeNumber(static_cast<double>(entry.second.peer));
    item["name"] = SaveValue::makeString(entry.second.name);
    item["host"] = SaveValue::makeBool(entry.second.host);
    item["ready"] = SaveValue::makeBool(entry.second.ready);
    item["team"] = SaveValue::makeNumber(static_cast<double>(entry.second.team));
    list.push(std::move(item));
  }
  out["players"] = std::move(list);
  return out;
}

bool LobbySystem::deserialize(const SaveValue& value) {
  if (!value.isObject()) return false;
  reset();
  state_.name = value["name"].asString();
  state_.scene = value["scene"].asString();
  maxPlayers_ = static_cast<std::size_t>(value["maxPlayers"].asNumber(8.0));
  state_.started = value["started"].asBool(false);
  state_.locked = value["locked"].asBool(false);
  for (const SaveValue& item : value["players"].array) {
    LobbyPlayer player;
    player.peer = static_cast<PeerId>(item["peer"].asNumber());
    player.name = item["name"].asString();
    player.host = item["host"].asBool(false);
    player.ready = item["ready"].asBool(false);
    player.team = static_cast<std::uint32_t>(item["team"].asNumber());
    if (player.peer != nullPeer) state_.players[player.peer] = player;
  }
  return true;
}

NetworkSession::~NetworkSession() { stop(); }

bool NetworkSession::start(const NetworkSettings& settings) {
  stop();
  settings_ = settings;
  if (ownedTransport_ == nullptr) {
    switch (settings.transport) {
      case TransportKind::Tcp:
        ownedTransport_ = std::make_unique<TcpTransport>();
        break;
      case TransportKind::Udp:
        ownedTransport_ = std::make_unique<UdpTransport>();
        break;
      case TransportKind::Loopback:
      default:
        ownedTransport_ = std::make_unique<LoopbackTransport>();
        break;
    }
  }
  if (!ownedTransport_->open(settings.address)) return false;
  transport_ = ownedTransport_.get();
  running_ = true;
  elapsed_ = 0.0;
  pingTimer_ = 0.0;
  tickAccumulator_ = 0.0;
  stats_ = NetworkStats{};
  return true;
}

void NetworkSession::stop() {
  if (ownedTransport_) ownedTransport_->close();
  peers_.clear();
  reliable_.clear();
  running_ = false;
}

double NetworkSession::now() const {
  if (clock_) return clock_();
  return elapsed_;
}

PeerId NetworkSession::allocatePeer() {
  while (peers_.find(nextPeer_) != peers_.end()) ++nextPeer_;
  return nextPeer_++;
}

PeerId NetworkSession::connect(const NetAddress& address) {
  if (!running_ || transport_ == nullptr) return nullPeer;
  if (peers_.size() >= settings_.maxPeers) return nullPeer;
  const PeerId peer = allocatePeer();
  PeerInfo info;
  info.id = peer;
  info.address = address;
  info.state = ConnectionState::Connecting;
  info.connectedAt = now();
  info.lastSeen = now();
  peers_[peer] = info;
  reliable_[peer] = ReliableQueue();
  PacketBuffer buffer;
  buffer.writeByte(static_cast<std::uint8_t>(ConnectionState::Connecting));
  Packet control;
  control.header.kind = PacketKind::Control;
  control.header.channel = ChannelKind::Reliable;
  control.header.sequence = 1;
  control.payload = buffer.data();
  (void)transport_->send(address, PacketSerializer::encode(control));
  peers_[peer].state = ConnectionState::Connected;
  return peer;
}

bool NetworkSession::disconnect(PeerId peer) {
  const auto found = peers_.find(peer);
  if (found == peers_.end()) return false;
  found->second.state = ConnectionState::Disconnecting;
  peers_.erase(found);
  reliable_.erase(peer);
  return true;
}

bool NetworkSession::connected(PeerId peer) const {
  const auto found = peers_.find(peer);
  return found != peers_.end() && found->second.state == ConnectionState::Connected;
}

const PeerInfo* NetworkSession::peer(PeerId peer) const {
  const auto found = peers_.find(peer);
  return found == peers_.end() ? nullptr : &found->second;
}

std::vector<PeerInfo> NetworkSession::peers() const {
  std::vector<PeerInfo> out;
  out.reserve(peers_.size());
  for (const auto& entry : peers_) out.push_back(entry.second);
  return out;
}

bool NetworkSession::send(PeerId peer, const std::vector<std::uint8_t>& payload, ChannelKind channel) {
  if (!running_ || transport_ == nullptr) return false;
  if (peers_.find(peer) == peers_.end()) return false;
  const NetAddress target = peers_.at(peer).address;
  Packet packet;
  packet.header.kind = PacketKind::Data;
  packet.header.channel = channel;
  packet.payload = payload;
  const auto reliableFound = reliable_.find(peer);
  if (channel == ChannelKind::Reliable && reliableFound != reliable_.end()) {
    packet.header.sequence = reliableFound->second.push(payload, now());
  } else {
    static std::uint32_t unreliableSequence = 1;
    packet.header.sequence = unreliableSequence++;
  }
  const std::vector<std::uint8_t> bytes = PacketSerializer::encode(packet);
  if (!transport_->send(target, bytes)) return false;
  ++stats_.packetsSent;
  stats_.bytesSent += bytes.size();
  const auto stored = peers_.find(peer);
  if (stored != peers_.end()) {
    ++stored->second.stats.packetsSent;
    stored->second.stats.bytesSent += bytes.size();
  }
  return true;
}

bool NetworkSession::broadcast(const std::vector<std::uint8_t>& payload, ChannelKind channel) {
  bool any = false;
  for (const auto& entry : peers_) {
    if (send(entry.first, payload, channel)) any = true;
  }
  return any;
}

void NetworkSession::update(double deltaTime) {
  if (!running_) return;
  elapsed_ += deltaTime;
  if (transport_ != nullptr) transport_->poll(deltaTime);
  tickAccumulator_ += deltaTime;
  const double interval = tickInterval();
  while (interval > 0.0 && tickAccumulator_ >= interval) {
    tickAccumulator_ -= interval;
    ++serverTick_;
  }
  pingTimer_ += deltaTime;
  if (settings_.pingInterval > 0.0 && pingTimer_ >= settings_.pingInterval) {
    pingTimer_ = 0.0;
    for (auto& entry : peers_) {
      Packet ping;
      ping.header.kind = PacketKind::Ping;
      ping.payload.assign(8u, 0u);
      (void)transport_->send(entry.second.address, PacketSerializer::encode(ping));
    }
  }
  for (auto& entry : reliable_) {
    const std::vector<std::uint32_t> resend = entry.second.collectResend(now());
    const auto peerFound = peers_.find(entry.first);
    if (peerFound == peers_.end()) continue;
    for (const std::uint32_t sequence : resend) {
      Packet packet;
      packet.header.kind = PacketKind::Data;
      packet.header.sequence = sequence;
      (void)transport_->send(peerFound->second.address, PacketSerializer::encode(packet));
      ++stats_.packetsSent;
    }
  }
  const double current = now();
  std::vector<PeerId> timedOut;
  for (const auto& entry : peers_) {
    if (current - entry.second.lastSeen > settings_.connectionTimeout) timedOut.push_back(entry.first);
  }
  for (const PeerId peer : timedOut) {
    peers_.erase(peer);
    reliable_.erase(peer);
  }
}

std::vector<PeerId> NetworkSession::pollPackets(std::vector<Packet>& out, double maxTime) {
  std::vector<PeerId> senders;
  if (!running_ || transport_ == nullptr) return senders;
  const double deadline = maxTime < 0.0 ? now() + 0.01 : now() + maxTime;
  while (now() <= deadline) {
    NetAddress from;
    std::vector<std::uint8_t> bytes;
    if (!transport_->receive(from, bytes)) break;
    Packet packet;
    if (!PacketSerializer::decode(bytes, packet)) {
      ++stats_.packetsDropped;
      continue;
    }
    ++stats_.packetsReceived;
    stats_.bytesReceived += bytes.size();
    PeerId sender = nullPeer;
    for (auto& entry : peers_) {
      if (entry.second.address == from) {
        sender = entry.first;
        break;
      }
    }
    if (sender != nullPeer) {
      const auto found = peers_.find(sender);
      if (found != peers_.end()) found->second.lastSeen = now();
    }
    if (sender == nullPeer && settings_.server) {
      PeerInfo info;
      info.id = allocatePeer();
      info.address = from;
      info.state = ConnectionState::Connected;
      info.connectedAt = now();
      info.lastSeen = now();
      sender = info.id;
      peers_[sender] = info;
      reliable_[sender] = ReliableQueue();
    }
    if (sender == nullPeer) continue;
    if (packet.header.kind == PacketKind::Ack) {
      const auto found = reliable_.find(sender);
      if (found != reliable_.end() && !packet.payload.empty()) {
        PacketBuffer buffer;
        buffer.setData(packet.payload);
        (void)found->second.acknowledge(buffer.readU32());
      }
      continue;
    }
    if (packet.header.kind == PacketKind::Ping) {
      Packet pong;
      pong.header.kind = PacketKind::Ack;
      (void)transport_->send(from, PacketSerializer::encode(pong));
      continue;
    }
    senders.push_back(sender);
    out.push_back(std::move(packet));
  }
  return senders;
}

void NetworkSession::handleControl(PeerId from, const Packet& packet) {
  const auto found = peers_.find(from);
  if (found == peers_.end()) return;
  if (packet.payload.empty()) return;
  const ConnectionState state = static_cast<ConnectionState>(packet.payload.front());
  found->second.state = state;
}

SaveValue NetworkSession::serialize() const {
  SaveValue out = SaveValue::makeObject();
  out["server"] = SaveValue::makeBool(settings_.server);
  out["transport"] = SaveValue::makeString(transportKindName(settings_.transport));
  out["tickRate"] = SaveValue::makeNumber(settings_.tickRate);
  out["tick"] = SaveValue::makeNumber(static_cast<double>(serverTick_));
  out["peers"] = SaveValue::makeNumber(static_cast<double>(peers_.size()));
  out["packetsSent"] = SaveValue::makeNumber(static_cast<double>(stats_.packetsSent));
  out["packetsReceived"] = SaveValue::makeNumber(static_cast<double>(stats_.packetsReceived));
  out["bytesSent"] = SaveValue::makeNumber(static_cast<double>(stats_.bytesSent));
  out["bytesReceived"] = SaveValue::makeNumber(static_cast<double>(stats_.bytesReceived));
  return out;
}

std::uint32_t NetworkObjectSync::spawn(const std::string& type, const NetworkObjectState& state) {
  NetworkObject object;
  object.id = nextId_++;
  object.type = type;
  object.state = state;
  object.state.objectId = object.id;
  object.lastSync = elapsed_;
  objects_[object.id] = object;
  return object.id;
}

bool NetworkObjectSync::despawn(std::uint32_t objectId) { return objects_.erase(objectId) > 0u; }

bool NetworkObjectSync::update(std::uint32_t objectId, const NetworkObjectState& state) {
  const auto found = objects_.find(objectId);
  if (found == objects_.end()) return false;
  const Scalar moved = (found->second.state.position - state.position).length();
  found->second.state = state;
  found->second.state.objectId = objectId;
  if (moved >= settings_.positionThreshold) found->second.dirty = true;
  return true;
}

const NetworkObject* NetworkObjectSync::object(std::uint32_t objectId) const {
  const auto found = objects_.find(objectId);
  return found == objects_.end() ? nullptr : &found->second;
}

std::vector<NetworkObject> NetworkObjectSync::objects() const {
  std::vector<NetworkObject> out;
  out.reserve(objects_.size());
  for (const auto& entry : objects_) out.push_back(entry.second);
  std::sort(out.begin(), out.end(), [](const NetworkObject& left, const NetworkObject& right) {
    return left.id < right.id;
  });
  return out;
}

std::vector<NetworkObjectState> NetworkObjectSync::collectDirty() {
  std::vector<NetworkObjectState> out;
  const double now = clock_ ? clock_() : elapsed_;
  for (auto& entry : objects_) {
    if (!entry.second.dirty) continue;
    if (now - entry.second.lastSync < settings_.syncInterval) continue;
    entry.second.dirty = false;
    entry.second.lastSync = now;
    out.push_back(entry.second.state);
  }
  return out;
}

void NetworkObjectSync::applySnapshot(const std::vector<NetworkObjectState>& states, double now) {
  (void)now;
  for (const NetworkObjectState& state : states) {
    auto found = objects_.find(state.objectId);
    if (found == objects_.end()) {
      NetworkObject object;
      object.id = state.objectId;
      object.state = state;
      object.dirty = false;
      objects_[state.objectId] = object;
      if (state.objectId >= nextId_) nextId_ = state.objectId + 1u;
    } else {
      found->second.state = state;
    }
  }
}

void NetworkObjectSync::clear() { objects_.clear(); }

SaveValue NetworkObjectSync::serialize() const {
  SaveValue out = SaveValue::makeObject();
  SaveValue list = SaveValue::makeArray();
  for (const auto& entry : objects_) {
    SaveValue item = SaveValue::makeObject();
    item["id"] = SaveValue::makeNumber(static_cast<double>(entry.second.id));
    item["type"] = SaveValue::makeString(entry.second.type);
    item["x"] = SaveValue::makeNumber(entry.second.state.position.x);
    item["y"] = SaveValue::makeNumber(entry.second.state.position.y);
    item["vx"] = SaveValue::makeNumber(entry.second.state.velocity.x);
    item["vy"] = SaveValue::makeNumber(entry.second.state.velocity.y);
    item["rotation"] = SaveValue::makeNumber(entry.second.state.rotation);
    list.push(std::move(item));
  }
  out["objects"] = std::move(list);
  return out;
}

bool NetworkObjectSync::deserialize(const SaveValue& value) {
  if (!value.isObject()) return false;
  clear();
  for (const SaveValue& item : value["objects"].array) {
    NetworkObject object;
    object.id = static_cast<std::uint32_t>(item["id"].asNumber());
    object.type = item["type"].asString();
    object.state.objectId = object.id;
    object.state.position = Vec2{static_cast<Scalar>(item["x"].asNumber()), static_cast<Scalar>(item["y"].asNumber())};
    object.state.velocity =
        Vec2{static_cast<Scalar>(item["vx"].asNumber()), static_cast<Scalar>(item["vy"].asNumber())};
    object.state.rotation = static_cast<Scalar>(item["rotation"].asNumber());
    object.dirty = false;
    if (object.id >= nextId_) nextId_ = object.id + 1u;
    objects_[object.id] = object;
  }
  return true;
}

void NetworkContext::setClock(std::function<double()> clock) {
  session.setClock(clock);
  interpolator.setClock(clock);
  sync.setClock(clock);
}

void NetworkContext::update(double deltaTime) {
  session.update(deltaTime);
  std::vector<Packet> packets;
  const std::vector<PeerId> senders = session.pollPackets(packets);
  for (std::size_t index = 0; index < packets.size(); ++index) {
    const Packet& packet = packets[index];
    const PeerId sender = index < senders.size() ? senders[index] : nullPeer;
    if (packet.header.kind == PacketKind::Rpc) {
      PacketBuffer buffer;
      buffer.setData(packet.payload);
      const std::string name = buffer.readString();
      (void)rpc.invoke(name, buffer, sender);
    } else if (packet.header.kind == PacketKind::Event) {
      PacketBuffer buffer;
      buffer.setData(packet.payload);
      NetworkEvent event;
      event.name = buffer.readString();
      event.sender = sender;
      const std::uint16_t length = buffer.readU16();
      if (buffer.valid() && length > 0u) {
        event.payload.resize(length);
        buffer.readBytes(event.payload.data(), length);
      }
      events.dispatch(event);
    }
  }
}

SaveValue NetworkContext::serialize() const {
  SaveValue out = SaveValue::makeObject();
  out["session"] = session.serialize();
  out["lobby"] = lobby.serialize();
  out["sync"] = sync.serialize();
  out["rpc"] = SaveValue::makeNumber(static_cast<double>(rpc.count()));
  out["events"] = SaveValue::makeNumber(static_cast<double>(events.dispatched()));
  return out;
}

const char* transportKindName(TransportKind kind) noexcept {
  switch (kind) {
    case TransportKind::Tcp:
      return "tcp";
    case TransportKind::Udp:
      return "udp";
    case TransportKind::Loopback:
    default:
      return "loopback";
  }
}

const char* connectionStateName(ConnectionState state) noexcept {
  switch (state) {
    case ConnectionState::Connecting:
      return "connecting";
    case ConnectionState::Connected:
      return "connected";
    case ConnectionState::Disconnecting:
      return "disconnecting";
    case ConnectionState::Disconnected:
    default:
      return "disconnected";
  }
}

const char* channelKindName(ChannelKind kind) noexcept {
  switch (kind) {
    case ChannelKind::Unreliable:
      return "unreliable";
    case ChannelKind::UnreliableSequenced:
      return "unreliable-sequenced";
    case ChannelKind::Reliable:
    default:
      return "reliable";
  }
}

}
