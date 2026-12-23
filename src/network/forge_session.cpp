#include "halo2/forge_session.hpp"
#include "halo2/content.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <limits>
#include <numbers>

namespace halo2 {
namespace {
using Packet = std::vector<std::byte>;
using namespace std::chrono_literals;
constexpr unsigned request = 21, publication = 22;
constexpr unsigned chunk_objects = 31;
constexpr unsigned object_bytes = 37;
static_assert(17 + chunk_objects * object_bytes <= 1170); // eos_wire::MAX_PACKET
static_assert((forge_object_limit + chunk_objects - 1) / chunk_objects < 32);
static_assert(forge_breakable_limit == 64);
static_assert(25 + forge_moving_limit * 24 + (forge_vehicle_limit + forge_prop_limit) * 4 <= 1170);
static_assert(21 + 16 * 20 <= 1170);
enum class Op : unsigned { layout, confirm, test, tested, motion, monitor };
void put(Packet &p, std::uint32_t value, unsigned width = 4) {
  for (unsigned i = 0; i < width; ++i)
    p.push_back(std::byte(value >> (8 * i)));
}
void point(Packet &p, Vec3 v) {
  for (float f : {v.x, v.y, v.z})
    put(p, std::bit_cast<std::uint32_t>(f));
}
struct Reader {
  std::span<const std::byte> rest;
  unsigned get(unsigned width = 4) {
    if (rest.size() < width)
      throw FormatError("Truncated Forge message");
    unsigned value = 0;
    for (unsigned i = 0; i < width; ++i)
      value |= std::to_integer<unsigned>(rest[i]) << (8 * i);
    rest = rest.subspan(width);
    return value;
  }
  float number() { return std::bit_cast<float>(get()); }
  Vec3 point() { return {number(), number(), number()}; }
};
} // namespace
bool same_forge_layout(const ForgeVariant &a, const ForgeVariant &b) {
  const auto same = [](Vec3 l, Vec3 r) { return l.x == r.x && l.y == r.y && l.z == r.z; };
  return std::ranges::equal(a.objects, b.objects, [&](const auto &l, const auto &r) {
    return l.piece == r.piece && l.color == r.color && l.placement == r.placement &&
           l.id == r.id && l.physics == r.physics && l.breakable == r.breakable &&
           l.source_definition == r.source_definition &&
           same(l.position, r.position) && same(l.rotation, r.rotation);
  });
}
namespace {
bool mobile(const ForgeObject &o) { return forge_structure(o.piece) && o.physics == ForgeMode::normal; }
bool valid_monitor(const ForgeSession::Monitor &pose) {
  constexpr auto pi = std::numbers::pi_v<float>;
  return std::abs(pose.position.x) <= forge_coordinate_limit &&
         std::abs(pose.position.y) <= forge_coordinate_limit &&
         std::abs(pose.position.z) <= forge_coordinate_limit &&
         std::abs(pose.yaw) <= pi && std::abs(pose.pitch) <= pi / 2.f;
}
bool newer(unsigned sequence, unsigned last) {
  return sequence && (!last || std::int32_t(sequence - last) > 0);
}
unsigned chunks(unsigned count) { return std::max(1u, (count + chunk_objects - 1) / chunk_objects); }
} // namespace

struct ForgeSession::State {
  struct Assembly {
    unsigned revision{}, author{}, received{};
    ForgeVariant layout;
  };
  struct Peer {
    bool member{};
    unsigned confirmed{}, last_test{};
    Clock::time_point next{};
    Assembly partial;
    std::optional<Test> test;
    unsigned last_monitor{};
    bool mode_known{};
    std::optional<Monitor> monitor;
  };
  std::shared_ptr<MultiplayerDatagrams> wire;
  unsigned self, host;
  bool editable;
  std::array<Peer, 16> peers{};
  std::vector<ForgePiece> placements;
  std::vector<unsigned> definitions;
  unsigned revision{}, author{}, test_id{};
  ForgeVariant layout;
  std::optional<ForgeVariant> sent;
  std::optional<Assembly> incoming;
  std::optional<Test> pending_test;
  std::optional<Motion> motion;
  std::optional<std::uint32_t> motion_tick;
  Clock::time_point next_test{};
  unsigned monitor_sequence{}, test_mode{};
  bool monitor_dirty{}, mode_changed{};
  Clock::time_point next_monitor{}, refresh_monitors{};
  bool is_host() const { return self == host; }
  Packet header(Op operation) const {
    Packet p;
    put(p, 0x324e3248);
    put(p, native_multiplayer_protocol, 2);
    put(p, is_host() ? publication : request, 1);
    put(p, forge_wire_version(editable), 1);
    put(p, unsigned(operation), 1);
    put(p, revision);
    return p;
  }
  void set_mode(unsigned slot, std::optional<Monitor> pose) {
    auto &peer = peers[slot];
    const auto &old = peer.monitor;
    const bool changed = !peer.mode_known || old.has_value() != pose.has_value();
    if (!changed) {
      if (!pose) return;
      if (pose->position.x == old->position.x && pose->position.y == old->position.y &&
          pose->position.z == old->position.z && pose->yaw == old->yaw && pose->pitch == old->pitch)
        return;
    }
    peer.mode_known = true;
    peer.monitor = pose;
    if (pose) {
      peer.test.reset();
      if (slot == self) pending_test.reset();
    }
    if (is_host() || slot == self) {
      if (++monitor_sequence == 0) ++monitor_sequence;
      monitor_dirty = true;
      mode_changed |= changed;
    }
  }

  // Guests submit their own slot. The host coalesces all accepted slots
  // into one unordered snapshot per recipient, independent of edit retries.
  void publish_monitors(Clock::time_point now) {
    if (!editable || !monitor_sequence ||
        (!mode_changed && (!monitor_dirty || now < next_monitor) && now < refresh_monitors))
      return;
    unsigned known = 0, active = 0;
    for (unsigned slot = 0; slot < peers.size(); ++slot) {
      const auto &peer = peers[slot];
      if (!peer.mode_known || (!is_host() && slot != self)) continue;
      known |= 1u << slot;
      if (peer.monitor) active |= 1u << slot;
    }
    auto p = header(Op::monitor);
    put(p, monitor_sequence);
    put(p, known, 2);
    put(p, active, 2);
    for (unsigned slot = 0; slot < peers.size(); ++slot) {
      if (!(active & (1u << slot))) continue;
      const auto &pose = *peers[slot].monitor;
      point(p, pose.position);
      put(p, std::bit_cast<unsigned>(pose.yaw));
      put(p, std::bit_cast<unsigned>(pose.pitch));
    }
    if (is_host()) {
      for (unsigned slot = 0; slot < peers.size(); ++slot)
        if (slot != self && peers[slot].confirmed == revision)
          wire->send(p, slot);
    } else {
      wire->send(p, host);
    }
    next_monitor = now + 50ms;
    refresh_monitors = now + (mode_changed ? 100ms : 500ms);
    monitor_dirty = mode_changed = false;
  }

  void receive_monitors(Reader r, unsigned sender) {
    auto &source = peers[sender];
    const auto sequence = r.get(), known = r.get(2), active = r.get(2);
    if (!newer(sequence, source.last_monitor) || !known || (active & ~known) ||
        (is_host() && (source.confirmed != revision || known != (1u << sender))) ||
        r.rest.size() != std::popcount(active) * 20u)
      return;
    // Validate the whole snapshot before touching any slot or sequence.
    std::array<std::optional<Monitor>, 16> poses{};
    for (unsigned slot = 0; slot < peers.size(); ++slot) {
      if (!(known & (1u << slot))) continue;
      if (!peers[slot].member) return;
      if (active & (1u << slot)) {
        poses[slot] = Monitor{r.point(), r.number(), r.number()};
        if (!valid_monitor(*poses[slot])) return;
      }
    }
    source.last_monitor = sequence;
    for (unsigned slot = 0; slot < peers.size(); ++slot)
      if (slot != self && (known & (1u << slot))) set_mode(slot, poses[slot]);
  }
  void validate(const ForgeVariant &v) const {
    validate_forge_variant(v);
    for (const auto &o : v.objects) {
      if (!forge_placement(o.piece) && !forge_copy(o.piece)) continue;
      if (o.placement >= placements.size() ||
          placements[o.placement] != (o.source_definition ? o.piece : forge_template_piece(o.piece)) ||
          (o.source_definition && (definitions.empty() || definitions[o.placement] != o.source_definition)))
        throw FormatError("Forge object does not belong to the matched map");
    }
  }

  void publish(unsigned dest, const ForgeVariant &value, unsigned writer) {
    const unsigned count = value.objects.size();
    for (unsigned i = 0; i < chunks(count); ++i) {
      auto p = header(Op::layout);
      put(p, writer, 1);
      put(p, count, 2);
      put(p, i, 1);
      for (unsigned j = i * chunk_objects; j < std::min(count, (i + 1) * chunk_objects); ++j) {
        const auto &o = value.objects[j];
        put(p, unsigned(o.piece), 1);
        put(p, o.color, 1);
        point(p, o.position);
        point(p, o.rotation);
        put(p, o.placement, 2);
        put(p, unsigned(o.physics) | (o.breakable ? 0x80u : 0u), 1);
        put(p, o.id);
        put(p, o.source_definition);
      }
      wire->send(p, dest);
    }
  }

  void consume(std::span<const std::byte> bytes, unsigned peer) {
    if (peer >= peers.size() || !peers[peer].member || peer == self || (!is_host() && peer != host))
      return;
    Reader r{bytes};
    if (r.get() != 0x324e3248 || r.get(2) != native_multiplayer_protocol ||
        r.get(1) != (is_host() ? request : publication) || r.get(1) != forge_wire_version(editable))
      return;
    const auto op = Op(r.get(1));
    const auto rev = r.get();
    if (!rev)
      return;
    auto &source = peers[peer];
    if (op == Op::monitor && editable && rev == revision) {
      receive_monitors(r, peer);
      return;
    }
    if (op == Op::motion && !is_host() && rev == revision) {
      // This is a complete host sample, independent of other samples. A
      // lost or late datagram cannot move a replacement object or edit a save.
      Motion next;
      next.tick = r.get();
      if (motion_tick && std::int32_t(next.tick - *motion_tick) <= 0)
        return;
      // Full 64-bit mask in breakable placement order. The receiver
      // resolves stable IDs against this exact, already accepted revision.
      std::uint64_t damage = r.get();
      damage |= std::uint64_t(r.get()) << 32;
      bool has_breakables = false;
      for (const auto &o : layout.objects) {
        if (o.breakable) {
          has_breakables = true;
          if (damage & 1u) next.broken.push_back(o.id);
          damage >>= 1;
        }
        if (mobile(o)) {
          auto body = o;
          body.position = r.point();
          body.rotation = r.point();
          for (float x : {body.position.x, body.position.y, body.position.z})
            if (!(std::abs(x) <= forge_coordinate_limit)) return;
          for (float x : {body.rotation.x, body.rotation.y, body.rotation.z})
            if (!(std::abs(x) <= std::numbers::pi_v<float>)) return;
          next.pieces.push_back(body);
        } else if (forge_copy(o.piece)) {
          const auto handle = r.get();
          if (handle != null_datum && (!(handle >> 16) || (handle & 65535u) >= 2048 ||
              std::ranges::find(next.handles, handle) != next.handles.end())) return;
          next.handles.push_back(handle);
        }
      }
      if (damage || !r.rest.empty() || (!has_breakables && next.pieces.empty() && next.handles.empty())) return;
      motion_tick = next.tick;
      motion = std::move(next);
      return;
    }
    if (op == Op::confirm && is_host()) {
      if (rev == revision && r.rest.empty() && source.confirmed != rev) {
        source.confirmed = rev;
        refresh_monitors = {};
      }
      return;
    }
    if (op == Op::tested && !is_host()) {
      if (r.get() == test_id && r.rest.empty())
        pending_test.reset();
      return;
    }
    if (op == Op::test && is_host() && editable && rev == revision) {
      const auto id = r.get(), mode = r.get();
      if (!id || !mode || id < source.last_test)
        return;
      std::optional<Spawn> start;
      if (!r.rest.empty()) {
        const auto pos = r.point();
        const float yaw = r.number();
        if (!r.rest.empty() || !(std::abs(yaw) <= std::numbers::pi_v<float>) ||
            !(std::abs(pos.x) <= forge_coordinate_limit && std::abs(pos.y) <= forge_coordinate_limit &&
              std::abs(pos.z) <= forge_coordinate_limit))
          return;
        start = Spawn{pos, yaw};
      }
      if (id > source.last_test) {
        source.last_test = id;
        // F1 also carries the player-mode transition. A delayed retry must
        // never hide a newer Monitor or spawn a player back in editor mode.
        if (newer(mode, source.last_monitor)) {
          source.last_monitor = mode;
          set_mode(peer, std::nullopt);
        }
        if (mode == source.last_monitor && !source.monitor)
          source.test = Test{peer, start};
      }
      auto reply = header(Op::tested);
      put(reply, id);
      wire->send(reply, peer);
      return;
    }
    if (op != Op::layout)
      return;
    if (is_host()) {
      if (!editable || rev != revision || incoming)
        return;
    } else if (rev <= revision) {
      if (rev == revision)
        source.next = {}; // A previous confirmation was lost.
      return;
    }
    const auto writer = r.get(1), count = r.get(2), part = r.get(1);
    if (count > forge_object_limit || part >= chunks(count) || writer >= peers.size() ||
        !peers[writer].member || (is_host() && writer != peer))
      return;
    const auto begin = part * chunk_objects, end = std::min(count, begin + chunk_objects);
    if (r.rest.size() != object_bytes * (end - begin))
      return;
    auto &a = source.partial;
    if (a.revision > rev || (incoming && incoming->revision >= rev))
      return;
    if (a.revision != rev) {
      a = {rev, writer, 0, {}};
      a.layout.objects.resize(count);
    }
    if (a.author != writer || a.layout.objects.size() != count || (a.received & (1u << part)))
      return;
    for (unsigned i = begin; i < end; ++i) {
      auto &o = a.layout.objects[i];
      o.piece = ForgePiece(r.get(1));
      o.color = r.get(1);
      o.position = r.point();
      o.rotation = r.point();
      o.placement = r.get(2);
      const auto flags = r.get(1);
      o.physics = ForgeMode(flags & 0x7f);
      o.breakable = flags & 0x80;
      o.id = r.get();
      o.source_definition = r.get();
    }
    a.received |= 1u << part;
    if (a.received == (1u << chunks(count)) - 1) {
      auto completed = std::move(a);
      a = {};
      validate(completed.layout);
      incoming = std::move(completed);
    }
  }
};

ForgeSession::ForgeSession(std::shared_ptr<MultiplayerDatagrams> wire, unsigned self, unsigned host,
                           std::span<const OnlineAdmission> roster, bool editable,
                           const ForgeVariant &initial, std::span<const ForgePiece> placements,
                           std::span<const unsigned> definitions)
    : state_(std::make_unique<State>()) {
  auto &s = *state_;
  s.wire = std::move(wire);
  s.self = self;
  s.host = host;
  s.author = host;
  s.editable = editable;
  s.placements.assign(placements.begin(), placements.end());
  if (!definitions.empty() && definitions.size() != placements.size())
    throw FormatError("Mismatched Forge template table");
  s.definitions.assign(definitions.begin(), definitions.end());
  for (const auto &player : roster)
    s.peers.at(online_admission_peer(player)).member = true;
  if (!s.wire || !s.peers.at(self).member || !s.peers.at(host).member)
    throw FormatError("Invalid Forge roster");
  if (s.is_host()) {
    s.validate(initial);
    s.layout = initial;
    s.revision = 1;
  }
}
ForgeSession::~ForgeSession() = default;
void ForgeSession::exclude_import(unsigned placement) {
  auto &s = *state_;
  if (placement >= s.placements.size() || !forge_copy(s.placements[placement]))
    throw FormatError("Invalid Forge import exclusion");
  const auto uses = [placement](const ForgeObject &o) { return o.placement == placement; };
  if (std::ranges::any_of(s.layout.objects, uses))
    throw FormatError("Forge layout requires an unavailable model");
  if (s.incoming && std::ranges::any_of(s.incoming->layout.objects, uses)) s.incoming.reset();
  s.placements[placement] = ForgePiece::count;
}
void ForgeSession::send(std::span<const std::byte> data, unsigned peer) { state_->wire->send(data, peer); }
bool ForgeSession::receive(Packet &p, unsigned &peer) {
  // Leave time for simulation if a peer floods invalid fragments.
  for (unsigned i = 0; i < 64 && state_->wire->receive(p, peer); ++i) {
    if (p.size() < 7 || (p[6] != std::byte(request) && p[6] != std::byte(publication)))
      return true;
    try {
      state_->consume(p, peer);
    } catch (const FormatError &) { /* Reject just this message. */
    }
  }
  return false;
}
ForgeSession::Change ForgeSession::update(const ForgeVariant *local, Clock::time_point now) {
  auto &s = *state_;
  Change change = Change::none;
  const bool draft = s.editable && local && !same_forge_layout(*local, s.layout);
  if (s.is_host()) {
    // The host commits at most one layout per update. Requests are valid
    // against exactly one base revision, so a retry cannot undo a later edit.
    if (draft || s.incoming) {
      if (s.revision == std::numeric_limits<std::uint32_t>::max())
        throw FormatError("Forge revision exhausted");
      if (draft) {
        s.validate(*local);
        s.layout = *local;
        s.author = s.self;
        change = Change::accepted;
      } else {
        s.layout = std::move(s.incoming->layout);
        s.author = s.incoming->author;
        change = Change::remote;
      }
      ++s.revision;
      s.motion_tick.reset();
      s.incoming.reset();
      for (auto &peer : s.peers) {
        peer.next = {};
        peer.partial = {};
      }
    }
    for (unsigned i = 0; i < s.peers.size(); ++i) {
      auto &peer = s.peers[i];
      if (i != s.self && peer.member && peer.confirmed != s.revision && now >= peer.next) {
        s.publish(i, s.layout, s.author);
        peer.next = now + 200ms;
      }
    }
  } else {
    auto &host = s.peers[s.host];
    if (s.incoming) {
      const bool accepted = s.sent && s.incoming->author == s.self && same_forge_layout(*s.sent, s.incoming->layout);
      change = accepted ? Change::accepted : (s.sent || draft ? Change::conflict : Change::remote);
      s.revision = s.incoming->revision;
      s.motion.reset();
      s.motion_tick.reset();
      s.layout = std::move(s.incoming->layout);
      s.incoming.reset();
      s.sent.reset();
      s.refresh_monitors = {};
      host.next = {};
    }
    if (!s.revision)
      return change;
    if (!s.sent && s.editable && local && (change == Change::accepted || change == Change::none) &&
        !same_forge_layout(*local, s.layout)) {
      s.validate(*local);
      s.sent = *local;
      host.next = {};
    }
    if (now >= host.next) {
      if (s.sent)
        s.publish(s.host, *s.sent, s.self);
      else
        s.wire->send(s.header(Op::confirm), s.host);
      host.next = now + (s.sent ? 200ms : 2s);
    }
    if (s.pending_test && !s.sent && now >= s.next_test) {
      auto p = s.header(Op::test);
      put(p, s.test_id);
      put(p, s.test_mode);
      if (const auto &start = s.pending_test->start) {
        point(p, start->position);
        put(p, std::bit_cast<std::uint32_t>(start->facing));
      }
      s.wire->send(p, s.host);
      s.next_test = now + 250ms;
    }
  }
  s.publish_monitors(now);
  return change;
}
bool ForgeSession::ready() const {
  const auto &s = *state_;
  if (!s.is_host())
    return s.revision != 0;
  for (unsigned i = 0; i < s.peers.size(); ++i)
    if (i != s.self && s.peers[i].member && s.peers[i].confirmed != s.revision)
      return false;
  return true;
}
bool ForgeSession::pending() const { return bool(state_->sent); }
std::uint32_t ForgeSession::revision() const { return state_->revision; }
const ForgeVariant &ForgeSession::layout() const { return state_->layout; }
void ForgeSession::set_monitor(std::optional<Monitor> pose) {
  auto &s = *state_;
  if (!s.editable) return;
  if (pose) {
    if (!std::isfinite(pose->yaw)) return;
    pose->yaw = std::remainder(pose->yaw, 2.f * std::numbers::pi_v<float>);
    if (!valid_monitor(*pose)) return;
  }
  s.set_mode(s.self, pose);
}
bool ForgeSession::monitor_known(unsigned slot) const {
  return slot < state_->peers.size() && state_->peers[slot].mode_known;
}
std::optional<ForgeSession::Monitor> ForgeSession::monitor(unsigned slot) const {
  return monitor_known(slot) ? state_->peers[slot].monitor : std::nullopt;
}
void ForgeSession::publish_motion(std::uint32_t tick, std::span<const ForgeObject> pieces,
                                  std::span<const std::uint32_t> handles, std::span<const unsigned> broken) {
  auto &s = *state_;
  if (!s.is_host() || s.motion_tick == tick)
    return;
  std::uint64_t damage = 0;
  unsigned count = 0;
  for (const auto &o : s.layout.objects) {
    if (!o.breakable) continue;
    if (std::ranges::find(broken, o.id) != broken.end()) damage |= std::uint64_t{1} << count;
    ++count;
  }
  if (std::size_t(std::popcount(damage)) != broken.size() ||
      (!count && pieces.empty() && handles.empty())) return;
  auto packet = s.header(Op::motion);
  put(packet, tick);
  put(packet, std::uint32_t(damage));
  put(packet, std::uint32_t(damage >> 32));
  unsigned used = 0, roots = 0;
  for (const auto &o : s.layout.objects) {
    if (mobile(o)) {
      const auto body = std::ranges::find(pieces, o.id, &ForgeObject::id);
      if (body == pieces.end() || body->piece != o.piece) return;
      point(packet, body->position);
      point(packet, body->rotation);
      ++used;
    } else if (forge_copy(o.piece)) {
      if (roots >= handles.size()) return;
      put(packet, handles[roots++]);
    }
  }
  if (used != pieces.size() || roots != handles.size()) return;
  s.motion_tick = tick;
  for (unsigned i = 0; i < s.peers.size(); ++i)
    if (i != s.self && s.peers[i].member)
      s.wire->send(packet, i);
}
std::optional<ForgeSession::Motion> ForgeSession::take_motion() {
  auto result = std::move(state_->motion);
  state_->motion.reset();
  return result;
}
void ForgeSession::test_player(std::optional<Spawn> start) {
  auto &s = *state_;
  if (!s.editable)
    return;
  set_monitor(std::nullopt);
  Test test{s.self, start};
  if (s.is_host())
    s.peers[s.self].test = test;
  else {
    s.pending_test = test;
    s.test_mode = s.monitor_sequence;
    ++s.test_id;
    s.next_test = {};
  }
}
std::optional<ForgeSession::Test> ForgeSession::take_test() {
  for (auto &peer : state_->peers)
    if (peer.test) {
      auto result = peer.test;
      peer.test.reset();
      return result;
    }
  return {};
}
} // namespace halo2
