#include "halo2/forge_session.hpp"
#include <algorithm>
#include <bit>
#include <deque>
#include <iostream>
#include <stdexcept>

namespace {
using namespace halo2;
using namespace std::chrono_literals;
using Packet = std::vector<std::byte>;
void check(bool ok, const char *why) {
  if (!ok)
    throw std::runtime_error(why);
}
// Forge packets use little-endian fields. Corrupt one field at a time in
// otherwise legitimate traffic, including the field boundaries.
void replace_word(Packet &packet, unsigned offset, std::uint32_t value) {
  for (unsigned i = 0; i < 4; ++i)
    packet.at(offset + i) = std::byte(value >> (i * 8));
}
struct Wire : MultiplayerDatagrams {
  unsigned self;
  std::array<Wire *, 16> routes{};
  std::deque<std::pair<unsigned, Packet>> queue;
  explicit Wire(unsigned id) : self(id) {}
  void send(std::span<const std::byte> p, unsigned peer) override {
    const auto destination = routes.at(peer);
    check(p.size() <= 1170 && destination && peer == destination->self, "Oversize or misrouted datagram");
    destination->queue.emplace_back(self, Packet(p.begin(), p.end()));
  }
  bool receive(Packet &p, unsigned &peer) override {
    if (queue.empty())
      return false;
    p = std::move(queue.front().second);
    peer = queue.front().first;
    queue.pop_front();
    return true;
  }
};
struct Pair {
  std::shared_ptr<Wire> a = std::make_shared<Wire>(1), b = std::make_shared<Wire>(0);
  std::vector<OnlineAdmission> roster{{0, "editor"}, {1, "host"}};
  ForgeSession host, client;
  ForgeSession::Clock::time_point now{};
  Pair(ForgeVariant start = {}, bool edit = true, std::span<const ForgePiece> rows = {},
       std::span<const unsigned> definitions = {})
      : host(a, 1, 1, roster, edit, start, rows, definitions),
        client(b, 0, 1, roster, edit, {}, rows, definitions) {
    a->routes[b->self] = b.get();
    b->routes[a->self] = a.get();
  }
  static void drain(ForgeSession &s) {
    unsigned peer{};
    Packet p;
    check(!s.receive(p, peer), "Forge datagram leaked into gameplay");
  }
  void connect() {
    host.update(nullptr, now);
    drain(client);
    check(client.update(nullptr, now) == ForgeSession::Change::remote, "No initial snapshot");
    drain(host);
    check(host.ready() && client.ready(), "No ready receipt");
  }
};
void reliability() {
  ForgeVariant full;
  full.objects.assign(forge_object_limit, {ForgePiece::spawn, {1, 2, 3}});
  full.objects.back().color = 7;
  Pair pair(full);
  auto &host = pair.host;
  auto &client = pair.client;
  auto &q = pair.b->queue;
  host.update(nullptr, pair.now);
  check(q.size() == 21 && q.front().second.size() == 17 + 31 * 37 && q.front().second[7] == std::byte{5},
        "Unexpected v5 fragmentation");
  std::reverse(q.begin(), q.end());
  q.pop_back();
  q.push_back(q.front());
  Pair::drain(client);
  client.update(nullptr, pair.now);
  check(!client.ready() && !host.ready(), "Partial state published");
  pair.now += 300ms;
  host.update(nullptr, pair.now);
  Pair::drain(client);
  client.update(nullptr, pair.now);
  check(client.ready() && client.layout().objects.size() == 651 && client.layout().objects.back().color == 7,
        "Lost or reordered layout");
  pair.a->queue.clear();
  pair.now += 300ms;
  host.update(nullptr, pair.now);
  Pair::drain(client);
  client.update(nullptr, pair.now);
  Pair::drain(host);
  check(host.ready(), "Dropped ack was not retried");
  std::array<std::byte, 8> regular{};
  regular[6] = std::byte{3};
  host.send(regular, 0);
  unsigned source = 0;
  Packet data;
  check(client.receive(data, source) && source == 1 && std::ranges::equal(regular, data),
        "Lost gameplay datagram");
}
void edits() {
  Pair pair;
  pair.connect();
  auto &h = pair.host;
  auto &c = pair.client;
  ForgeVariant changed{{{ForgePiece::bridge, {1, 2, 3}, {.1f, .2f, .3f}, 4}}};
  c.update(&changed, pair.now);
  check(c.pending() && h.layout().objects.empty(), "Edit applied before validation");
  auto &q = pair.a->queue;
  const auto original = q.front();
  q.front().second.back() = std::byte{0x7f};
  q.front().second.pop_back();
  q.emplace_back(9, original.second);
  auto corrupt = original;
  corrupt.second[17] = std::byte{255};
  q.push_back(corrupt);
  corrupt = original;
  corrupt.second[6] = std::byte{22};
  q.push_back(corrupt);
  Pair::drain(h);
  h.update(nullptr, pair.now);
  check(h.revision() == 1, "Malformed, wrong-role or unknown-author change accepted");
  pair.now += 300ms;
  c.update(&changed, pair.now);
  Pair::drain(h);
  check(h.update(nullptr, pair.now) == ForgeSession::Change::remote && h.revision() == 2,
        "Edit retry failed");
  Pair::drain(c);
  check(c.update(&changed, pair.now) == ForgeSession::Change::accepted && !c.pending(),
        "Edit not acknowledged");
  Pair::drain(h);
  check(h.ready() && h.layout().objects.front().rotation.y == .2f, "Pose did not round-trip");
  q.push_back(original);
  Pair::drain(h);
  h.update(nullptr, pair.now);
  check(h.revision() == 2, "Stale proposal applied twice");
  ForgeVariant concurrent = changed;
  concurrent.objects[0].color = 1;
  changed.objects[0].color = 2;
  c.update(&changed, pair.now);
  Pair::drain(h);
  h.update(&concurrent, pair.now);
  Pair::drain(c);
  check(c.update(&changed, pair.now) == ForgeSession::Change::conflict && c.layout().objects[0].color == 1,
        "Conflicting edit overwrote accepted branch");
  c.test_player(Spawn{{2, 1, 3}, .5f});
  c.update(nullptr, pair.now);
  q.push_back(q.back());
  Pair::drain(h);
  auto t = h.take_test();
  check(t && t->slot == 0 && t->start && t->start->position.y == 1 && !h.take_test(),
        "Test requests not scoped to sender");
  Pair::drain(c);
  pair.now += 500ms;
  c.update(nullptr, pair.now);
  Pair::drain(h);
  check(!h.take_test(), "Test Here replayed");
}
void placements() {
  const std::array rows{ForgePiece::prop, ForgePiece::count, ForgePiece::vehicle, ForgePiece::prop};
  ForgeVariant v{{{ForgePiece::prop, {1, 2, 3}, {}, 0, 0}, {ForgePiece::vehicle, {}, {}, 3, 2}}};
  Pair pair(v, true, rows);
  pair.connect();
  check(pair.client.layout().objects.at(1).placement == 2, "Vehicle row was lost");
  v.objects[0].placement = 3;
  pair.client.update(&v, pair.now);
  auto &q = pair.a->queue;
  check(q.size() == 1, "Changing a map object did not send an edit");
  const auto proposal = q.front();
  for (unsigned invalid : {1u, 2u, 4u, 0xffffu}) {
    q.front().second[17 + 26] = std::byte(invalid);
    q.front().second[17 + 27] = std::byte(invalid >> 8);
    Pair::drain(pair.host);
    pair.host.update(nullptr, pair.now);
    check(pair.host.revision() == 1, "Accepted a missing, wrong-type or repeated map row");
    q.push_back(proposal);
  }
  Pair::drain(pair.host);
  pair.host.update(nullptr, pair.now);
  check(pair.host.revision() == 2 && pair.host.layout().objects[0].placement == 3,
        "Host lost the valid replacement row");
}
void shared_definitions() {
  const std::array rows{ForgePiece::vehicle, ForgePiece::new_vehicle, ForgePiece::new_prop};
  const std::array definitions{0x80000011u, 0x81230018u, 0x92100015u};
  ForgeVariant v{{{ForgePiece::new_vehicle, {}, {}, 0, 1, ForgeMode::normal, 50, false, definitions[1]},
                  {ForgePiece::new_prop, {}, {}, 0, 2, ForgeMode::fixed, 55, false, definitions[2]},
                  {ForgePiece::new_vehicle, {}, {}, 0, 0, ForgeMode::normal, 59}}};
  for (const auto table : {std::span<const unsigned>{}, std::span<const unsigned>(definitions).first(2)}) {
    bool rejected = false;
    try { Pair invalid(v, true, rows, table); } catch (const FormatError &) { rejected = true; }
    check(rejected, "A missing or incomplete source definition table was accepted");
  }
  Pair pair(v, true, rows, definitions);
  pair.host.update(nullptr, pair.now);
  auto &snapshot = pair.b->queue.front().second;
  const auto original = snapshot;
  Pair missing({}, true, rows, definitions);
  missing.client.exclude_import(2);
  missing.b->queue.emplace_back(1, original);
  Pair::drain(missing.client);
  missing.client.update(nullptr, missing.now);
  check(!missing.client.ready(), "Unavailable prop survived replica model admission");
  constexpr unsigned definition = 17 + 33;
  replace_word(snapshot, definition, definitions[2]);
  Pair::drain(pair.client);
  pair.client.update(nullptr, pair.now);
  check(!pair.client.ready(), "Client resolved another map's definition by row alone");
  pair.b->queue.emplace_back(1, original);
  Pair::drain(pair.client);
  pair.client.update(nullptr, pair.now);
  Pair::drain(pair.host);
  check(pair.host.ready() && same_forge_layout(v, pair.client.layout()),
        "Local and shared templates did not round-trip together");

  v.objects[0].position.x = 2;
  pair.client.update(&v, pair.now);
  auto &q = pair.a->queue;
  check(q.size() == 1, "No shared template edit");
  const auto valid = q.front();
  q.clear();
  for (auto bad : {0u, definitions[0], definitions[2], 0xffffffffu}) {
    q.push_back(valid);
    replace_word(q.back().second, definition, bad);
  }
  q.push_back(valid);
  replace_word(q.back().second, definition + 2 * 37, definitions[0]); // Native row with source tag.
  q.push_back(valid);
  q.back().second[17] = std::byte(ForgePiece::new_prop);
  q.push_back(valid);
  q.back().second[17 + 28] |= std::byte{0x80}; // A native copy cannot be marked breakable.
  q.push_back(valid);
  q.back().second[7] = std::byte{3};
  Pair::drain(pair.host);
  check(pair.host.update(nullptr, pair.now) == ForgeSession::Change::none && pair.host.revision() == 1,
        "Invalid definition, class, copy flags, or protocol version changed the layout");
  q.push_back(valid);
  Pair::drain(pair.host);
  check(pair.host.update(nullptr, pair.now) == ForgeSession::Change::remote &&
            same_forge_layout(pair.host.layout(), v), "Validation poisoned a legitimate proposal retry");
}
void copies_and_motion() {
  const std::array rows{ForgePiece::vehicle, ForgePiece::prop};
  ForgeVariant v{{{ForgePiece::new_vehicle, {}, {}, 0, 0, ForgeMode::normal, 101},
                  {ForgePiece::new_vehicle, {0, 1, 0}, {}, 0, 0, ForgeMode::fixed, 102},
                  {ForgePiece::new_prop, {2, 1, 3}, {}, 0, 1, ForgeMode::phased, 103},
                  {ForgePiece::crate, {1, 3, 4}, {}, 0, forge_no_placement, ForgeMode::normal, 104}}};
  Pair p(v, true, rows);
  p.connect();
  check(same_forge_layout(p.client.layout(), v), "Copies or physics modes changed in transit");
  std::array handles{0x80000001u, 0x80000002u, 0x80000003u};
  auto body = v.objects.back();
  const auto publish = [&](unsigned tick, float z) {
    body.position.z = z;
    p.host.publish_motion(tick, std::span(&body, 1), handles);
  };
  publish(4, 3);
  publish(5, 2);
  auto &q = p.b->queue;
  check(q.size() == 2, "Expected two host poses");
  std::reverse(q.begin(), q.end());
  Pair::drain(p.client);
  const auto sample = p.client.take_motion();
  check(sample && sample->tick == 5 && sample->pieces.size() == 1 && sample->pieces[0].id == 104 &&
        sample->pieces[0].position.z == 2 && std::ranges::equal(sample->handles, handles) &&
        same_forge_layout(p.client.layout(), v) && !p.client.take_motion(), "Out of order motion changed layout");
  publish(6, 1);
  q.front().second.pop_back();
  publish(7, 0);
  q.back().second.back() = std::byte{0x7f};
  q.back().second[q.back().second.size() - 2] = std::byte{0xc0};
  Pair::drain(p.client);
  check(!p.client.take_motion(), "Accepted invalid motion");
  publish(8, 0);
  auto stale = q.front();
  Pair::drain(p.client);
  v.objects[3].physics = ForgeMode::phased;
  p.host.update(&v, p.now);
  Pair::drain(p.client);
  p.client.update(nullptr, p.now);
  q.push_back(stale);
  Pair::drain(p.client);
  check(!p.client.take_motion() && same_forge_layout(p.client.layout(), v), "Retained superseded motion");
  stale.second[6] = std::byte{21};
  p.a->queue.push_back(stale);
  Pair::drain(p.host);
  check(!p.host.take_motion(), "Guest submitted authoritative motion");
  // A remote proposal cannot masquerade as a second live copy by
  // reusing an existing object ID.
  v.objects[2].id = 101;
  bool rejected = false;
  try { p.client.update(&v, p.now); } catch (const FormatError &) { rejected = true; }
  check(rejected, "Duplicate Forge identities admitted");
}
void full_motion() {
  const std::array rows{ForgePiece::vehicle, ForgePiece::prop};
  ForgeVariant v;
  std::vector<ForgeObject> pieces;
  std::vector<std::uint32_t> handles;
  std::vector<unsigned> broken;
  unsigned id = 0;
  for (unsigned i = 0; i < std::max(forge_moving_limit, forge_vehicle_limit + forge_prop_limit); ++i) {
    if (i < forge_moving_limit) {
      v.objects.push_back({ForgePiece::block, {0, 0, float(i)}, {}, 0, forge_no_placement,
                           ForgeMode::normal, ++id, true});
      broken.push_back(id);
      pieces.push_back(v.objects.back());
      pieces.back().position.x += 2;
    }
    if (i < forge_vehicle_limit + forge_prop_limit) {
      const bool vehicle = i < forge_vehicle_limit;
      v.objects.push_back({vehicle ? ForgePiece::new_vehicle : ForgePiece::new_prop, {}, {}, 0,
                           vehicle ? 0u : 1u, ForgeMode::normal, ++id});
      handles.push_back(0x80000000u + i);
    }
    if (broken.size() < forge_breakable_limit && i < forge_moving_limit) {
      v.objects.push_back({ForgePiece::wall, {2, 0, float(i)}, {}, 0, forge_no_placement,
                           ForgeMode::phased, ++id, true});
      broken.push_back(id);
    }
  }
  Pair pair(v, true, rows);
  pair.connect();
  std::reverse(pieces.begin(), pieces.end());
  auto reversed = broken;
  std::reverse(reversed.begin(), reversed.end());
  pair.host.publish_motion(77, pieces, handles, reversed);
  check(pair.b->queue.size() == 1 && pair.b->queue.front().second.size() ==
            25 + pieces.size() * 24 + handles.size() * 4, "Motion did not fit in a single packet");
  Pair::drain(pair.client);
  const auto motion = pair.client.take_motion();
  check(motion && motion->handles == handles && motion->pieces.size() == forge_moving_limit &&
        motion->broken == broken && motion->broken.size() == forge_breakable_limit &&
        motion->pieces.front().id == pieces.back().id && motion->pieces.back().position.x == 2,
        "Full motion packet lost interleaved copies or sent solver order");
  handles.back() = handles.front();
  pair.host.publish_motion(78, pieces, handles);
  Pair::drain(pair.client);
  check(!pair.client.take_motion(), "Accepted duplicate native copy handles");
}
void breakage() {
  ForgeVariant v;
  std::vector<unsigned> ids;
  for (unsigned i = 0; i < forge_breakable_limit; ++i) {
    const auto id = 1001 - i * 3;
    v.objects.push_back({ForgePiece::wall, {float(i), 0, 0}, {}, 0, forge_no_placement,
                         ForgeMode::fixed, id, true});
    ids.push_back(id);
    if (i % 8 == 0)
      v.objects.push_back({ForgePiece::spawn});
  }
  Pair p(v);
  p.connect();
  const std::array damage{ids[0], ids[31], ids[32], ids[63]};
  auto &q = p.b->queue;
  p.host.publish_motion(1, {}, {}, std::array{ids[0], ids[0]});
  p.host.publish_motion(1, {}, {}, std::array{2u});
  check(q.empty(), "Invalid damage report was sent");
  p.host.publish_motion(1, {}, {}, damage);
  check(q.size() == 1 && q.front().second.size() == 25, "No standalone breakage snapshot");
  const auto stale = q.front();
  q.clear(); // Lose the change. A later sample still carries the complete mask.
  p.host.publish_motion(2, {}, {}, damage);
  Pair::drain(p.client);
  auto sample = p.client.take_motion();
  check(sample && sample->tick == 2 && sample->pieces.empty() && sample->handles.empty() &&
            std::ranges::equal(sample->broken, damage) && same_forge_layout(p.client.layout(), v),
        "Lost damage or confused stable IDs with bit positions");
  p.host.publish_motion(3, {}, {});
  q.clear(); // Also lose the first repair.
  p.host.publish_motion(4, {}, {});
  q.push_back(stale);
  Pair::drain(p.client);
  sample = p.client.take_motion();
  check(sample && sample->tick == 4 && sample->broken.empty(), "Late damage replaced a full repair");

  // A sample interleaved with a multi-packet edit belongs to the old
  // revision. Once accepted, the replacement must use its own bit order.
  p.host.publish_motion(5, {}, {}, ids);
  const auto old = q.front();
  q.clear();
  v.objects.pop_back();
  std::reverse(v.objects.begin(), v.objects.end());
  p.host.update(&v, p.now);
  check(q.size() == 3, "Expected a fragmented replacement");
  q.insert(q.begin() + 1, old);
  Pair::drain(p.client);
  check(p.client.update(nullptr, p.now) == ForgeSession::Change::remote &&
            !p.client.take_motion() && same_forge_layout(p.client.layout(), v),
        "Damage from a previous revision survived a layout replacement");
  p.host.publish_motion(5, {}, {}, std::array{ids[62]});
  const auto valid = q.front();
  q.front().second[24] |= std::byte{0x80}; // Only 63 breakables remain.
  q.push_back(old);
  Pair::drain(p.client);
  check(!p.client.take_motion(), "Out-of-layout mask bit or stale revision accepted");
  q.push_back(valid);
  Pair::drain(p.client);
  sample = p.client.take_motion();
  check(sample && sample->broken == std::vector{ids[62]}, "Damage used the old placement order");
}
void malformed_motion() {
  ForgeVariant v{{{ForgePiece::block, {}, {}, 0, forge_no_placement, ForgeMode::normal, 51, true}}};
  Pair p(v, false);
  p.connect();
  const std::array broken{51u};
  p.client.publish_motion(7, v.objects, {}, broken);
  check(p.a->queue.empty(), "A guest published motion");
  p.host.publish_motion(7, v.objects, {}, broken);
  auto &q = p.b->queue;
  const auto valid = q.front();
  q.clear();
  auto fake = valid;
  fake.first = 0;
  fake.second[6] = std::byte{21};
  p.a->queue.push_back(fake);
  Pair::drain(p.host);
  check(!p.host.take_motion(), "A guest submitted authoritative damage");
  q.emplace_back(6, valid.second);
  q.push_back(valid);
  q.back().second[6] = std::byte{21};
  q.push_back(valid);
  q.back().second.resize(24);
  q.push_back(valid);
  q.back().second.push_back(std::byte{});
  q.push_back(valid);
  replace_word(q.back().second, 25, std::bit_cast<std::uint32_t>(forge_coordinate_limit + 1.f));
  q.push_back(valid);
  replace_word(q.back().second, 37, std::bit_cast<std::uint32_t>(4.f));
  Pair::drain(p.client);
  check(!p.client.take_motion(), "Malformed or wrong-role sample partially applied damage");
  q.push_back(valid);
  Pair::drain(p.client);
  const auto sample = p.client.take_motion();
  check(sample && sample->pieces.size() == 1 && sample->broken == std::vector{51u},
        "Rejected motion advanced the tick or blocked valid play-only breakage");
}
void monitor_delivery() {
  Pair p;
  auto &guest = p.client;
  auto &host = p.host;
  auto &q = p.a->queue;
  ForgeSession::Monitor camera{{1, 2, 3}, -.25f, .5f};
  check(!guest.monitor_known(1) && !host.monitor_known(0) && !host.monitor(20),
        "An uninitialized endpoint was already in player mode");
  host.set_monitor(camera);
  guest.set_monitor(camera);
  guest.update(nullptr, p.now);
  host.update(nullptr, p.now);
  check(q.empty() && p.b->queue.size() == 1, "Camera traffic interfered with loading");
  Pair::drain(guest);
  guest.update(nullptr, p.now);
  check(q.size() == 2, "Missing initial camera or layout confirmation");
  std::reverse(q.begin(), q.end());
  Pair::drain(host);
  check(host.ready() && !host.monitor_known(0), "Unconfirmed editor supplied a mode");
  host.update(nullptr, p.now);
  Pair::drain(guest);
  check(guest.monitor(1) && guest.monitor(1)->yaw == -.25f, "Host camera did not reach the editor");
  p.now += 100ms;
  guest.update(nullptr, p.now);
  Pair::drain(host);
  check(host.monitor_known(0) && host.monitor(0) && host.monitor(0)->pitch == .5f,
        "A dropped first mode was not repaired");
  for (unsigned i = 1; i <= 50; ++i) {
    camera.position.y = float(i);
    guest.set_monitor(camera);
    guest.update(nullptr, p.now += 1ms);
    check(q.size() == (i == 50), "Render updates leaked into the camera send rate");
  }
  const auto stale = q.front();
  q.clear();
  camera.position.y = 60;
  guest.set_monitor(camera);
  guest.update(nullptr, p.now += 50ms);
  q.push_back(stale);
  q.push_back(stale);
  Pair::drain(host);
  check(host.monitor(0) && host.monitor(0)->position.y == 60, "Out-of-order camera moved backwards");
  guest.update(nullptr, p.now += 499ms);
  check(q.empty(), "A stationary camera was sent every frame");
  guest.update(nullptr, p.now += 1ms);
  check(q.size() == 1, "Missing idle pose refresh");
  q.clear();

  // Lose the mode packet and accept the immediate F1 transition from the
  // spawn request alone. Neither stale camera packets nor retries revive it.
  guest.test_player(Spawn{{2, 3, 4}, .3f});
  guest.update(nullptr, p.now);
  check(q.size() == 2 && !guest.monitor(0) && guest.monitor_known(0), "F1 waited for the pose timer");
  const auto test = q.front(), player = q.back();
  q.pop_back();
  q.push_back(stale);
  Pair::drain(host);
  check(host.monitor_known(0) && !host.monitor(0) && host.take_test(), "Lost mode left a Monitor in play");
  Pair::drain(guest);
  guest.set_monitor(camera);
  guest.update(nullptr, p.now);
  q.push_back(player);
  q.push_back(test);
  Pair::drain(host);
  check(host.monitor(0) && !host.take_test(), "A delayed F1 retry cancelled the new Monitor");
  Pair::drain(guest);
  guest.test_player({});
  guest.update(nullptr, p.now);
  guest.set_monitor(camera);
  guest.update(nullptr, p.now);
  std::reverse(q.begin(), q.end());
  Pair::drain(host);
  check(host.monitor(0) && !host.take_test(), "A late first F1 request overrode a newer edit mode");
  check(guest.revision() == 1 && host.revision() == 1 && !guest.pending() && host.ready(),
        "Mode messages changed layout reliability");
}
void monitor_relay() {
  auto host_wire = std::make_shared<Wire>(1);
  auto left_wire = std::make_shared<Wire>(0);
  auto right_wire = std::make_shared<Wire>(15);
  host_wire->routes[0] = left_wire.get();
  host_wire->routes[15] = right_wire.get();
  right_wire->routes[1] = left_wire->routes[1] = host_wire.get();
  const std::vector<OnlineAdmission> roster{{0, "left"}, {1, "host"}, {2, "guest", 0, {}, 0, true}, {15, "right"}};
  ForgeSession host(host_wire, 1, 1, roster, true, {}), left(left_wire, 0, 1, roster, true, {}),
               right(right_wire, 15, 1, roster, true, {});
  ForgeSession::Clock::time_point now{};
  host.update(nullptr, now);
  Pair::drain(left);
  left.update(nullptr, now);
  Pair::drain(host);
  left.set_monitor(ForgeSession::Monitor{{1, 0, 0}, 0, 0});
  left.update(nullptr, now);
  const auto request = host_wire->queue.front();
  Pair::drain(host);
  host.set_monitor(ForgeSession::Monitor{{2, 0, 0}, 0, 0});
  host.update(nullptr, now);
  check(!host.ready() && right_wire->queue.size() == 1, "A loading peer got a partial roster of Monitors");
  Pair::drain(left);
  Pair::drain(right);
  right.update(nullptr, now);
  Pair::drain(host);
  host.update(nullptr, now);
  Pair::drain(right);
  check(host.ready() && right.monitor(1) && right.monitor(0) && right.monitor(0)->position.x == 1 &&
            !right.monitor_known(2), "Late editor missed a Monitor or inherited another guest's mode");
  right.set_monitor(ForgeSession::Monitor{{15, 0, 0}, .25f, .25f});
  right.update(nullptr, now);
  Pair::drain(host);
  host.update(nullptr, now);
  const auto old = left_wire->queue.back();
  left.set_monitor(ForgeSession::Monitor{{5, 0, 0}, 0, 0});
  Pair::drain(left);
  check(left.monitor(0)->position.x == 5 && left.monitor(15) && left.monitor(15)->position.x == 15,
        "Host echo overrode the local camera or omitted another editor");
  right.test_player({});
  right.update(nullptr, now);
  Pair::drain(host);
  host.update(nullptr, now);
  left_wire->queue.push_back(old);
  left_wire->queue.push_back(request);
  Pair::drain(left);
  check(left.monitor_known(15) && !left.monitor(15) && left.monitor(1) && !left.monitor_known(2),
        "A stale relay or direct guest replaced the host's latest mode");
  host.test_player({});
  host.update(nullptr, now);
  Pair::drain(left);
  check(left.monitor_known(1) && !left.monitor(1), "Host F1 failed to restore player mode at the guest");
}
void monitor_edit_transition() {
  Pair p;
  p.connect();
  ForgeSession::Monitor camera{{2, 3, 4}, .25f, .3f};
  p.host.set_monitor(camera);
  p.client.set_monitor(camera);
  p.host.update(nullptr, p.now);
  p.client.update(nullptr, p.now);
  Pair::drain(p.client);
  Pair::drain(p.host);
  check(p.host.monitor(0) && p.client.monitor(1), "Initial poses missing before layout change");

  // Confirming a held piece and entering player mode in the same update
  // must publish the mode even while the spawn waits for layout admission.
  const ForgeVariant edit{{{ForgePiece::floor, {1, 2, 3}}}};
  p.client.test_player(Spawn{camera.position, camera.yaw});
  p.client.update(&edit, p.now);
  check(p.client.pending(), "Camera update displaced a pending edit");
  Pair::drain(p.host);
  check(p.host.monitor_known(0) && !p.host.monitor(0) && !p.host.take_test(),
        "Player mode was delayed or a spawn preceded its layout");
  check(p.host.update(nullptr, p.now) == ForgeSession::Change::remote, "Host failed to commit held object");
  Pair::drain(p.client);
  check(p.client.update(&edit, p.now) == ForgeSession::Change::accepted &&
            p.client.monitor(1) && !p.client.monitor(0), "Layout acknowledgement reset a camera");
  Pair::drain(p.host);
  const auto test = p.host.take_test();
  check(p.host.ready() && test && test->slot == 0 && test->start && test->start->position.z == 4 &&
            !p.host.take_test(), "F1 did not issue exactly one spawn after the layout");
  p.host.update(nullptr, p.now);
  Pair::drain(p.client);
  p.client.set_monitor(camera);
  p.client.update(&edit, p.now);
  check(p.a->queue.size() == 1, "Returning to edit mode retried the prior layout");
  const auto valid = p.a->queue.front();
  replace_word(p.a->queue.front().second, 9, 1);
  Pair::drain(p.host);
  check(!p.host.monitor(0), "A prior layout supplied the camera");
  p.a->queue.push_back(valid);
  Pair::drain(p.host);
  check(p.host.monitor(0) && same_forge_layout(p.host.layout(), edit),
        "The current camera did not resume on the accepted layout");
}
void malformed_monitors() {
  Pair p;
  p.connect();
  p.client.set_monitor(ForgeSession::Monitor{{1, 2, 3}, .4f, -.5f});
  p.client.update(nullptr, p.now);
  auto &q = p.a->queue;
  const auto valid = q.front();
  q.clear();
  for (unsigned bit : {2u, 3u, 4u}) {
    q.push_back(valid);
    q.back().second.at(17) = q.back().second.at(19) = std::byte(bit);
  }
  q.push_back(valid);
  q.back().second.at(17) = std::byte{};
  q.push_back(valid);
  q.back().second.at(6) = std::byte{22};
  q.push_back(valid);
  q.back().second.pop_back();
  q.push_back(valid);
  q.back().second.push_back(std::byte{});
  q.push_back(valid);
  replace_word(q.back().second, 13, 0);
  q.push_back(valid);
  replace_word(q.back().second, 21, std::bit_cast<unsigned>(forge_coordinate_limit + 1.f));
  q.push_back(valid);
  replace_word(q.back().second, 33, 0x7fc00000);
  q.push_back(valid);
  replace_word(q.back().second, 37, std::bit_cast<unsigned>(1.7f));
  Pair::drain(p.host);
  check(!p.host.monitor_known(0) && !p.host.monitor_known(1), "Malformed camera or false slot identity accepted");
  q.push_back(valid);
  Pair::drain(p.host);
  check(p.host.monitor(0) && p.host.monitor(0)->position.y == 2, "A malformed request consumed its sequence");
  p.host.set_monitor(ForgeSession::Monitor{{3, 4, 5}, .5f, .6f});
  p.host.update(nullptr, p.now);
  const auto reply = p.b->queue.front();
  replace_word(p.b->queue.front().second, 21 + 20, 0x7f800000);
  Pair::drain(p.client);
  check(!p.client.monitor_known(1), "Partial or non-finite host snapshot became visible");
  p.b->queue.push_back(reply);
  Pair::drain(p.client);
  check(p.client.monitor(1) && p.client.monitor(1)->position.z == 5, "Malformed reply poisoned a valid retry");
}
void play() {
  ForgeVariant v{{{ForgePiece::floor}}};
  Pair pair(v, false);
  pair.connect();
  pair.host.set_monitor(ForgeSession::Monitor{});
  pair.client.set_monitor(ForgeSession::Monitor{});
  pair.client.test_player({});
  ForgeVariant empty;
  pair.client.update(&empty, pair.now);
  pair.host.update(&empty, pair.now);
  check(!pair.client.monitor_known(0) && !pair.host.monitor_known(1) &&
            pair.a->queue.empty() && pair.b->queue.empty() && forge_wire_version(false) == 4,
        "Play-only session exchanged Monitor data");
  check(pair.client.layout().objects.size() == 1 && pair.host.revision() == 1, "Play-only edit");
  Pair writer;
  writer.connect();
  writer.client.update(&v, writer.now);
  pair.a->queue = writer.a->queue;
  Pair::drain(pair.host);
  pair.host.update(nullptr, pair.now);
  check(pair.host.revision() == 1, "Play-only accepted remote proposal");
}
} // namespace
int main() try {
  reliability();
  edits();
  placements();
  shared_definitions();
  copies_and_motion();
  full_motion();
  breakage();
  malformed_motion();
  monitor_delivery();
  monitor_relay();
  monitor_edit_transition();
  malformed_monitors();
  play();
  std::cout
      << "PASS Forge online packet loss, ordering, validation, conflicts, player mode and play-only layout\n";
} catch (const std::exception &e) {
  std::cerr << e.what() << '\n';
  return 1;
}
