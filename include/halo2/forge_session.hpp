#pragma once
#include "halo2/cache.hpp"
#include "halo2/forge_variant.hpp"
#include "halo2/multiplayer_datagrams.hpp"
#include <chrono>
#include <memory>
#include <optional>

namespace halo2 {
// Mounted only for an authenticated Forge playlist. Gameplay datagrams
// retain their native protocol. Only the simulation loop publishes edits.
class ForgeSession final : public MultiplayerDatagrams {
public:
  using Clock = std::chrono::steady_clock;
  ForgeSession(std::shared_ptr<MultiplayerDatagrams>, unsigned self, unsigned host,
               std::span<const OnlineAdmission>, bool editable, const ForgeVariant &initial,
               std::span<const ForgePiece> placements = {}, std::span<const unsigned> definitions = {});
  ~ForgeSession();
  void send(std::span<const std::byte>, unsigned peer) override;
  bool receive(std::vector<std::byte> &, unsigned &peer) override;
  // Called during map loading, once the renderer has bound donor resources.
  void exclude_import(unsigned placement);

  enum class Change { none, accepted, remote, conflict };
  Change update(const ForgeVariant *local, Clock::time_point now = Clock::now());
  bool ready() const;
  bool pending() const;
  std::uint32_t revision() const;
  const ForgeVariant &layout() const;
  struct Monitor {
    Vec3 position{};
    float yaw{}, pitch{};
  };
  // The primary player of each admitted endpoint controls its editor.
  // A known slot with no Monitor is playing. Loading slots are unknown.
  void set_monitor(std::optional<Monitor>);
  bool monitor_known(unsigned slot) const;
  std::optional<Monitor> monitor(unsigned slot) const;
  // Ordered as in the committed layout. Native copies receive their full
  // transform through the usual vehicle and dynamic-object channels.
  struct Motion {
    std::uint32_t tick{};
    std::vector<ForgeObject> pieces;
    std::vector<std::uint32_t> handles;
    std::vector<unsigned> broken;
  };
  void publish_motion(std::uint32_t tick, std::span<const ForgeObject> pieces,
                      std::span<const std::uint32_t> handles, std::span<const unsigned> broken = {});
  std::optional<Motion> take_motion();
  void test_player(std::optional<Spawn>);
  struct Test {
    unsigned slot;
    std::optional<Spawn> start;
  };
  std::optional<Test> take_test();

private:
  struct State;
  std::unique_ptr<State> state_;
};

// Keep ordinary multiplayer fingerprints unchanged. Forge peers must agree
// on the wire format and whether this is an editable or play-only session.
inline constexpr unsigned forge_wire_version(bool edit) { return edit ? 5 : 4; }
inline constexpr std::uint64_t forge_fingerprint(bool edit) {
  return 0x4832464f52470000ull | (std::uint64_t(forge_wire_version(edit)) << 8) | (edit ? 1 : 2);
}
} // namespace halo2
