#pragma once
#include "halo2/forge_pieces.hpp"
#include <vector>

namespace halo2 {
inline constexpr unsigned forge_no_placement = 0xffffu;
struct ForgeObject {
  ForgePiece piece{};
  Vec3 position{};
  Vec3 rotation{}; // Roll, pitch and yaw in radians.
  unsigned color{};
  unsigned placement{forge_no_placement}; // Scenario row, never a live object handle.
  ForgeMode physics{forge_mode_default(piece)};
  unsigned id{}; // Stable across edits. Zero is reserved for legacy static pieces and markers.
  bool breakable{};
  std::uint32_t source_definition{}; // Shared tag datum for a cross-map copy.
};
struct ForgeVariant {
  std::vector<ForgeObject> objects;
};
inline constexpr unsigned forge_object_limit = 651;
inline constexpr unsigned forge_breakable_limit = 64;
inline constexpr unsigned forge_budget = 10000;
inline constexpr float forge_coordinate_limit = 1000.f;
unsigned forge_cost(const ForgeVariant &);
void validate_forge_variant(const ForgeVariant &);
bool same_forge_layout(const ForgeVariant &, const ForgeVariant &);
} // namespace halo2
