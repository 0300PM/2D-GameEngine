#pragma once

#include "b2d/core/save_system.hpp"
#include "b2d/math/transform.hpp"

#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace b2d {

enum class TransportKind : std::uint8_t { Tcp = 0, Udp = 1, Loopback = 2 };
enum class ConnectionState : std::uint8_t { Disconnected = 0, Connecting = 1, Connected = 2, Disconnecting = 3 };
enum class ChannelKind : std::uint8_t { Reliable = 0, Unreliable = 1, UnreliableSequenced = 2 };
enum class PacketKind : std::uint8_t { Control = 0, Data = 1, Ack = 2, Ping = 3, Rpc = 4, Event = 5, Snapshot = 6 };

using PeerId = std::uint32_t;
constexpr PeerId nullPeer = 0u;

struct NetAddress {
  std::string host{"127.0.0.1"};
  std::uint16_t port = 0;

  [[nodiscard]] std::string toString() const;
  [[nodiscard]] bool valid() const noexcept { return port != 0; }
  [[nodiscard]] bool operator==(const NetAddress& other) const noexcept {
    return port == other.port && host == other.host;
  }
};

struct PacketHeader {
  std::uint32_t sequence = 0;
  std::uint32_t ack = 0;
  std::uint32_t ackBits = 0;
  PacketKind kind = PacketKind::Data;
  ChannelKind channel = ChannelKind::Reliable;
  std::uint16_t channelId = 0;
  std::uint16_t size = 0;
  std::uint16_t checksum = 0;
  double sentAt = 0.0;
};

struct Packet {
  PacketHeader header{};
  std::vector<std::uint8_t> payload;

  [[nodiscard]] std::size_t size() const noexcept { return payload.size(); }
};

class PacketBuffer {
 public:
  void clear() noexcept;
  void writeByte(std::uint8_t value);
  void writeBytes(const void* data, std::size_t size);
  void writeU16(std::uint16_t value);
  void writeU32(std::uint32_t value);
  void writeU64(std::uint64_t value);
  void writeFloat(float value);
  void writeDouble(double value);
  void writeBool(bool value);
  void writeString(const std::string& value);
  void writeVec2(const Vec2& value);

  [[nodiscard]] std::uint8_t readByte();
  void readBytes(void* data, std::size_t size);
  [[nodiscard]] std::uint16_t readU16();
  [[nodiscard]] std::uint32_t readU32();
  [[nodiscard]] std::uint64_t readU64();
  [[nodiscard]] float readFloat();
  [[nodiscard]] double readDouble();
  [[nodiscard]] bool readBool();
  [[nodiscard]] std::string readString();
  [[nodiscard]] Vec2 readVec2();

  [[nodiscard]] const std::vector<std::uint8_t>& data() const noexcept { return bytes_; }
  [[nodiscard]] std::vector<std::uint8_t>& data() noexcept { return bytes_; }
  [[nodiscard]] std::size_t size() const noexcept { return bytes_.size(); }
  [[nodiscard]] std::size_t position() const noexcept { return position_; }
  [[nodiscard]] bool valid() const noexcept { return valid_; }
  [[nodiscard]] bool exhausted() const noexcept { return position_ >= bytes_.size(); }
  void reset() noexcept { position_ = 0; }
  void seek(std::size_t position) noexcept { position_ = position; }
  void setData(const std::vector<std::uint8_t>& bytes);

 private:
  std::vector<std::uint8_t> bytes_;
  std::size_t position_ = 0;
  bool valid_ = true;
};

class PacketSerializer {
 public:
  [[nodiscard]] static std::uint16_t checksum(const std::vector<std::uint8_t>& bytes);
  [[nodiscard]] static std::vector<std::uint8_t> encode(const Packet& packet);
  [[nodiscard]] static bool decode(const std::vector<std::uint8_t>& bytes, Packet& out);
  [[nodiscard]] static std::uint32_t sequenceGreater(std::uint32_t a, std::uint32_t b) noexcept;
  [[nodiscard]] static bool isNewer(std::uint32_t incoming, std::uint32_t current) noexcept;
};

class ReliableQueue {
 public:
  explicit ReliableQueue(double timeout = 0.5);

  std::uint32_t push(std::vector<std::uint8_t> payload, double now);
  bool acknowledge(std::uint32_t sequence);
  [[nodiscard]] std::vector<std::uint32_t> collectResend(double now);
  void clear();
  void setMaxRetries(int retries) noexcept { maxRetries_ = retries < 1 ? 1 : retries; }
  void setTimeout(double seconds) noexcept { timeout_ = seconds; }

  [[nodiscard]] std::size_t pending() const noexcept { return entries_.size(); }
  [[nodiscard]] std::size_t sent() const noexcept { return sent_; }
  [[nodiscard]] std::size_t acked() const noexcept { return acked_; }
  [[nodiscard]] std::size_t resends() const noexcept { return resends_; }
  [[nodiscard]] std::size_t dropped() const noexcept { return dropped_; }
  [[nodiscard]] std::uint32_t nextSequence() const noexcept { return nextSequence_; }

 private:
  struct Entry {
    std::vector<std::uint8_t> payload;
    double lastSent = 0.0;
    int attempts = 0;
  };

  std::map<std::uint32_t, Entry> entries_;
  std::uint32_t nextSequence_ = 1;
  double timeout_ = 0.5;
  int maxRetries_ = 10;
  std::size_t sent_ = 0;
  std::size_t acked_ = 0;
  std::size_t resends_ = 0;
  std::size_t dropped_ = 0;
};

struct NetworkStats {
  std::size_t packetsSent = 0;
  std::size_t packetsReceived = 0;
  std::size_t packetsDropped = 0;
  std::size_t bytesSent = 0;
  std::size_t bytesReceived = 0;
  double rtt = 0.0;
  double packetLoss = 0.0;
  double jitter = 0.0;
};

class Transport {
 public:
  virtual ~Transport() = default;
  [[nodiscard]] virtual TransportKind kind() const noexcept = 0;
  [[nodiscard]] virtual bool open(const NetAddress& address) = 0;
  virtual void close() = 0;
  [[nodiscard]] virtual bool open() const noexcept = 0;
  [[nodiscard]] virtual const NetAddress& address() const noexcept = 0;
  virtual bool send(const NetAddress& to, const std::vector<std::uint8_t>& bytes) = 0;
  [[nodiscard]] virtual bool receive(NetAddress& from, std::vector<std::uint8_t>& bytes) = 0;
  virtual void poll(double deltaTime) { (void)deltaTime; }
  [[nodiscard]] virtual std::size_t queued() const noexcept = 0;
};

class LoopbackTransport : public Transport {
 public:
  [[nodiscard]] TransportKind kind() const noexcept override { return TransportKind::Loopback; }
  [[nodiscard]] bool open(const NetAddress& address) override;
  void close() override;
  [[nodiscard]] bool open() const noexcept override { return open_; }
  [[nodiscard]] const NetAddress& address() const noexcept override { return address_; }
  bool send(const NetAddress& to, const std::vector<std::uint8_t>& bytes) override;
  [[nodiscard]] bool receive(NetAddress& from, std::vector<std::uint8_t>& bytes) override;
  void poll(double deltaTime) override;
  [[nodiscard]] std::size_t queued() const noexcept override { return queue_.size(); }

  void setSimulatedLatency(double seconds) noexcept { latency_ = seconds; }
  void setSimulatedLoss(double chance) noexcept { loss_ = chance; }
  void setSimulatedJitter(double seconds) noexcept { jitter_ = seconds; }
  void setSeed(std::uint64_t seed) noexcept { seed_ = seed; }
  void inject(const NetAddress& from, const std::vector<std::uint8_t>& bytes);
  [[nodiscard]] std::size_t delivered() const noexcept { return delivered_; }
  [[nodiscard]] std::size_t lost() const noexcept { return lost_; }

 private:
  struct Queued {
    NetAddress from{};
    std::vector<std::uint8_t> bytes;
    double deliverAt = 0.0;
  };

  [[nodiscard]] double randomUnit();

  NetAddress address_{};
  bool open_ = false;
  std::deque<Queued> queue_;
  double latency_ = 0.0;
  double loss_ = 0.0;
  double jitter_ = 0.0;
  std::uint64_t seed_ = 0x9E3779B97F4A7C15ull;
  double clock_ = 0.0;
  std::size_t delivered_ = 0;
  std::size_t lost_ = 0;
};

class UdpTransport : public Transport {
 public:
  UdpTransport() = default;
  ~UdpTransport() override;

  [[nodiscard]] TransportKind kind() const noexcept override { return TransportKind::Udp; }
  [[nodiscard]] bool open(const NetAddress& address) override;
  void close() override;
  [[nodiscard]] bool open() const noexcept override { return open_; }
  [[nodiscard]] const NetAddress& address() const noexcept override { return address_; }
  bool send(const NetAddress& to, const std::vector<std::uint8_t>& bytes) override;
  [[nodiscard]] bool receive(NetAddress& from, std::vector<std::uint8_t>& bytes) override;
  [[nodiscard]] std::size_t queued() const noexcept override { return 0u; }
  void setNonBlocking(bool value) noexcept { nonBlocking_ = value; }
  [[nodiscard]] int socketHandle() const noexcept { return socket_; }
  [[nodiscard]] std::string lastError() const { return lastError_; }

 private:
  int socket_ = -1;
  bool open_ = false;
  bool nonBlocking_ = true;
  NetAddress address_{};
  std::string lastError_;
};

class TcpTransport : public Transport {
 public:
  TcpTransport() = default;
  ~TcpTransport() override;

  [[nodiscard]] TransportKind kind() const noexcept override { return TransportKind::Tcp; }
  [[nodiscard]] bool open(const NetAddress& address) override;
  bool listen(const NetAddress& address);
  [[nodiscard]] bool accept(std::string& peerAddress);
  void close() override;
  [[nodiscard]] bool open() const noexcept override { return open_; }
  [[nodiscard]] const NetAddress& address() const noexcept override { return address_; }
  bool send(const NetAddress& to, const std::vector<std::uint8_t>& bytes) override;
  [[nodiscard]] bool receive(NetAddress& from, std::vector<std::uint8_t>& bytes) override;
  [[nodiscard]] std::size_t queued() const noexcept override { return 0u; }
  [[nodiscard]] std::string lastError() const { return lastError_; }

 private:
  int socket_ = -1;
  int listenSocket_ = -1;
  bool open_ = false;
  bool listening_ = false;
  NetAddress address_{};
  std::string lastError_;
};

struct NetworkObjectState {
  std::uint32_t objectId = 0;
  Vec2 position{};
  Vec2 velocity{};
  Scalar rotation = Scalar{0};
  Scalar angularVelocity = Scalar{0};
  std::uint32_t owner = 0;
  std::uint32_t tick = 0;
  bool active = true;
};

class SnapshotBuffer {
 public:
  explicit SnapshotBuffer(double historySeconds = 1.0);

  void push(const NetworkObjectState& state, double now);
  void push(const std::vector<NetworkObjectState>& states, double now);
  [[nodiscard]] bool sample(std::uint32_t objectId, double atTime, NetworkObjectState& out) const;
  [[nodiscard]] bool latest(std::uint32_t objectId, NetworkObjectState& out) const;
  void prune(double now);
  void clear();
  void setHistory(double seconds) noexcept { historySeconds_ = seconds; }

  [[nodiscard]] std::size_t objects() const noexcept { return historyData_.size(); }
  [[nodiscard]] std::size_t samples(std::uint32_t objectId) const;
  [[nodiscard]] double history() const noexcept { return historySeconds_; }

 private:
  struct Sample {
    double time = 0.0;
    NetworkObjectState state{};
  };

  double historySeconds_ = 1.0;
  std::unordered_map<std::uint32_t, std::deque<Sample>> historyData_;
};

struct InterpolationSettings {
  double interpolationDelay = 0.1;
  double extrapolationLimit = 0.2;
  bool extrapolate = true;
  bool snapDistance = true;
  Scalar snapThreshold = Scalar{200};
};

class NetworkInterpolator {
 public:
  void setSettings(const InterpolationSettings& settings) { settings_ = settings; }
  [[nodiscard]] const InterpolationSettings& settings() const noexcept { return settings_; }
  void setBuffer(SnapshotBuffer* buffer) noexcept { buffer_ = buffer; }
  void setClock(std::function<double()> clock) { clock_ = std::move(clock); }
  void setLatency(double seconds) noexcept { latency_ = seconds; }
  [[nodiscard]] double latency() const noexcept { return latency_; }

  [[nodiscard]] bool interpolate(std::uint32_t objectId, NetworkObjectState& out);
  [[nodiscard]] Vec2 interpolatePosition(const NetworkObjectState& from, const NetworkObjectState& to, Scalar alpha) const;
  [[nodiscard]] Scalar interpolateAngle(Scalar from, Scalar to, Scalar alpha) const;
  [[nodiscard]] std::size_t snapped() const noexcept { return snapped_; }
  [[nodiscard]] std::size_t extrapolated() const noexcept { return extrapolated_; }

 private:
  InterpolationSettings settings_{};
  SnapshotBuffer* buffer_ = nullptr;
  std::function<double()> clock_;
  double latency_ = 0.0;
  std::size_t snapped_ = 0;
  std::size_t extrapolated_ = 0;
};

struct PredictionSettings {
  double historySeconds = 0.5;
  double reconcileThreshold = 2.0;
  int maxRollback = 12;
  bool enabled = true;
};

struct PredictedInput {
  std::uint32_t tick = 0;
  Vec2 move{};
  bool jump = false;
  bool fire = false;
};

class ClientPrediction {
 public:
  void setSettings(const PredictionSettings& settings) { settings_ = settings; }
  [[nodiscard]] const PredictionSettings& settings() const noexcept { return settings_; }
  void setSimulate(std::function<Vec2(const Vec2& position, const Vec2& velocity, const PredictedInput& input, double dt)> simulate) {
    simulate_ = std::move(simulate);
  }

  void reset(const Vec2& position, const Vec2& velocity = Vec2{});
  void pushInput(const PredictedInput& input, double deltaTime);
  [[nodiscard]] std::size_t reconcile(const Vec2& serverPosition, std::uint32_t acknowledgedTick);
  void setEnabled(bool enabled) noexcept { settings_.enabled = enabled; }
  [[nodiscard]] bool enabled() const noexcept { return settings_.enabled; }

  [[nodiscard]] Vec2 position() const noexcept { return position_; }
  [[nodiscard]] Vec2 velocity() const noexcept { return velocity_; }
  [[nodiscard]] std::uint32_t tick() const noexcept { return tick_; }
  [[nodiscard]] std::size_t pendingInputs() const noexcept { return history_.size(); }
  [[nodiscard]] std::size_t rollbacks() const noexcept { return rollbacks_; }
  [[nodiscard]] Scalar lastCorrection() const noexcept { return lastCorrection_; }

 private:
  struct HistoryEntry {
    PredictedInput input{};
    double deltaTime = 0.0;
    Vec2 position{};
    Vec2 velocity{};
  };

  PredictionSettings settings_{};
  std::function<Vec2(const Vec2&, const Vec2&, const PredictedInput&, double)> simulate_;
  Vec2 position_{};
  Vec2 velocity_{};
  std::uint32_t tick_ = 0;
  std::vector<HistoryEntry> history_;
  std::size_t rollbacks_ = 0;
  Scalar lastCorrection_ = Scalar{0};
};

class LagCompensator {
 public:
  void setHistory(double seconds) noexcept { historySeconds_ = seconds; }
  [[nodiscard]] double history() const noexcept { return historySeconds_; }
  void record(std::uint32_t objectId, const NetworkObjectState& state, double now);
  [[nodiscard]] bool rewind(std::uint32_t objectId, double atTime, NetworkObjectState& out) const;
  [[nodiscard]] double rewindTime(double now, double rtt) const;
  [[nodiscard]] bool hitTest(std::uint32_t objectId, const Vec2& point, double atTime, Scalar radius) const;
  void prune(double now);
  void clear();
  [[nodiscard]] std::size_t samples(std::uint32_t objectId) const;
  [[nodiscard]] std::size_t rewinds() const noexcept { return rewinds_; }

 private:
  struct Entry {
    double time = 0.0;
    NetworkObjectState state{};
  };

  double historySeconds_ = 1.0;
  std::unordered_map<std::uint32_t, std::deque<Entry>> historyData_;
  mutable std::size_t rewinds_ = 0;
};

class RpcRegistry {
 public:
  using Handler = std::function<void(const PacketBuffer& arguments, PeerId sender)>;

  void registerRpc(const std::string& name, Handler handler);
  bool unregisterRpc(const std::string& name);
  [[nodiscard]] bool has(const std::string& name) const;
  [[nodiscard]] std::size_t count() const noexcept { return handlers_.size(); }
  [[nodiscard]] std::vector<std::string> names() const;
  [[nodiscard]] bool invoke(const std::string& name, const PacketBuffer& arguments, PeerId sender);
  [[nodiscard]] std::size_t invocations() const noexcept { return invocations_; }
  [[nodiscard]] std::size_t failures() const noexcept { return failures_; }

 private:
  std::unordered_map<std::string, Handler> handlers_;
  std::size_t invocations_ = 0;
  std::size_t failures_ = 0;
};

struct NetworkEvent {
  std::string name;
  std::vector<std::uint8_t> payload;
  PeerId sender = nullPeer;
  bool reliable = true;
  std::uint32_t channelId = 0;
};

class NetworkEventBus {
 public:
  using Handler = std::function<void(const NetworkEvent& event)>;

  void subscribe(const std::string& name, Handler handler);
  bool unsubscribe(const std::string& name);
  void dispatch(const NetworkEvent& event);
  void dispatchAll(const std::vector<NetworkEvent>& events);
  [[nodiscard]] std::size_t subscribers(const std::string& name) const;
  [[nodiscard]] std::size_t dispatched() const noexcept { return dispatched_; }
  [[nodiscard]] std::size_t unhandled() const noexcept { return unhandled_; }
  void clear();

 private:
  std::unordered_map<std::string, std::vector<Handler>> handlers_;
  std::size_t dispatched_ = 0;
  std::size_t unhandled_ = 0;
};

struct LobbyPlayer {
  PeerId peer = nullPeer;
  std::string name;
  bool host = false;
  bool ready = false;
  std::uint32_t team = 0;
  double joinedAt = 0.0;
};

struct LobbyState {
  std::string name;
  std::string scene;
  std::size_t maxPlayers = 8;
  bool started = false;
  bool locked = false;
  std::map<PeerId, LobbyPlayer> players;
};

class LobbySystem {
 public:
  void setMaxPlayers(std::size_t count) noexcept { maxPlayers_ = count < 1u ? 1u : count; }
  [[nodiscard]] std::size_t maxPlayers() const noexcept { return maxPlayers_; }
  void setName(const std::string& name) { state_.name = name; }
  [[nodiscard]] const LobbyState& state() const noexcept { return state_; }

  bool join(PeerId peer, const std::string& name, bool host = false);
  bool leave(PeerId peer);
  bool setReady(PeerId peer, bool ready);
  bool setTeam(PeerId peer, std::uint32_t team);
  bool setScene(const std::string& scene);
  bool start();
  void reset();

  [[nodiscard]] bool has(PeerId peer) const;
  [[nodiscard]] const LobbyPlayer* player(PeerId peer) const;
  [[nodiscard]] std::size_t count() const noexcept { return state_.players.size(); }
  [[nodiscard]] bool full() const noexcept { return state_.players.size() >= maxPlayers_; }
  [[nodiscard]] bool allReady() const;
  [[nodiscard]] PeerId host() const;
  [[nodiscard]] std::vector<LobbyPlayer> players() const;
  [[nodiscard]] bool started() const noexcept { return state_.started; }

  [[nodiscard]] SaveValue serialize() const;
  bool deserialize(const SaveValue& value);

 private:
  LobbyState state_{};
  std::size_t maxPlayers_ = 8;
};

struct NetworkSettings {
  TransportKind transport = TransportKind::Loopback;
  NetAddress address{"127.0.0.1", 27015};
  std::size_t maxPeers = 16;
  double tickRate = 30.0;
  double connectionTimeout = 5.0;
  double pingInterval = 1.0;
  bool server = false;
};

struct PeerInfo {
  PeerId id = nullPeer;
  NetAddress address{};
  ConnectionState state = ConnectionState::Disconnected;
  double connectedAt = 0.0;
  double lastSeen = 0.0;
  NetworkStats stats{};
};

class NetworkSession {
 public:
  NetworkSession() = default;
  ~NetworkSession();
  NetworkSession(const NetworkSession&) = delete;
  NetworkSession& operator=(const NetworkSession&) = delete;

  bool start(const NetworkSettings& settings);
  void stop();
  [[nodiscard]] bool running() const noexcept { return running_; }
  [[nodiscard]] const NetworkSettings& settings() const noexcept { return settings_; }
  void setTransport(Transport* transport) noexcept { transport_ = transport; }
  [[nodiscard]] Transport* transport() noexcept { return transport_; }
  void setClock(std::function<double()> clock) { clock_ = std::move(clock); }

  PeerId connect(const NetAddress& address);
  bool disconnect(PeerId peer);
  [[nodiscard]] bool connected(PeerId peer) const;
  [[nodiscard]] const PeerInfo* peer(PeerId peer) const;
  [[nodiscard]] std::vector<PeerInfo> peers() const;
  [[nodiscard]] std::size_t peerCount() const noexcept { return peers_.size(); }
  [[nodiscard]] bool isServer() const noexcept { return settings_.server; }

  bool send(PeerId peer, const std::vector<std::uint8_t>& payload, ChannelKind channel = ChannelKind::Reliable);
  bool broadcast(const std::vector<std::uint8_t>& payload, ChannelKind channel = ChannelKind::Reliable);
  void update(double deltaTime);
  [[nodiscard]] std::vector<PeerId> pollPackets(std::vector<Packet>& out, double maxTime = -1.0);
  [[nodiscard]] double tickInterval() const noexcept { return settings_.tickRate > 0.0 ? 1.0 / settings_.tickRate : 0.0; }
  [[nodiscard]] std::uint32_t serverTick() const noexcept { return serverTick_; }
  [[nodiscard]] const NetworkStats& stats() const noexcept { return stats_; }

  [[nodiscard]] SaveValue serialize() const;

 private:
  [[nodiscard]] double now() const;
  [[nodiscard]] PeerId allocatePeer();
  void handleControl(PeerId from, const Packet& packet);

  NetworkSettings settings_{};
  Transport* transport_ = nullptr;
  std::unique_ptr<Transport> ownedTransport_;
  bool running_ = false;
  PeerId nextPeer_ = 1;
  std::unordered_map<PeerId, PeerInfo> peers_;
  std::unordered_map<PeerId, ReliableQueue> reliable_;
  std::function<double()> clock_;
  double elapsed_ = 0.0;
  double pingTimer_ = 0.0;
  std::uint32_t serverTick_ = 0;
  double tickAccumulator_ = 0.0;
  NetworkStats stats_{};
};

struct NetworkObject {
  std::uint32_t id = 0;
  std::string type;
  NetworkObjectState state{};
  bool dirty = true;
  double lastSync = 0.0;
};

struct SyncSettings {
  double syncInterval = 1.0 / 20.0;
  Scalar positionThreshold = Scalar{0.5f};
  bool interpolate = true;
};

class NetworkObjectSync {
 public:
  void setSettings(const SyncSettings& settings) { settings_ = settings; }
  [[nodiscard]] const SyncSettings& settings() const noexcept { return settings_; }
  void setClock(std::function<double()> clock) { clock_ = std::move(clock); }

  std::uint32_t spawn(const std::string& type, const NetworkObjectState& state);
  bool despawn(std::uint32_t objectId);
  bool update(std::uint32_t objectId, const NetworkObjectState& state);
  [[nodiscard]] const NetworkObject* object(std::uint32_t objectId) const;
  [[nodiscard]] std::vector<NetworkObject> objects() const;
  [[nodiscard]] std::size_t count() const noexcept { return objects_.size(); }

  [[nodiscard]] std::vector<NetworkObjectState> collectDirty();
  void applySnapshot(const std::vector<NetworkObjectState>& states, double now);
  void clear();

  [[nodiscard]] SaveValue serialize() const;
  bool deserialize(const SaveValue& value);

 private:
  SyncSettings settings_{};
  std::function<double()> clock_;
  std::uint32_t nextId_ = 1;
  std::unordered_map<std::uint32_t, NetworkObject> objects_;
  double elapsed_ = 0.0;
};

struct NetworkContext {
  NetworkSession session;
  RpcRegistry rpc;
  NetworkEventBus events;
  LobbySystem lobby;
  NetworkObjectSync sync;
  SnapshotBuffer snapshots;
  NetworkInterpolator interpolator;
  ClientPrediction prediction;
  LagCompensator lagCompensation;

  void setClock(std::function<double()> clock);
  void update(double deltaTime);
  [[nodiscard]] SaveValue serialize() const;
};

[[nodiscard]] const char* transportKindName(TransportKind kind) noexcept;
[[nodiscard]] const char* connectionStateName(ConnectionState state) noexcept;
[[nodiscard]] const char* channelKindName(ChannelKind kind) noexcept;

}
