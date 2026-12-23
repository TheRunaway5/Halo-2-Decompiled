#pragma once
#include "halo2/content.hpp"
#include "halo2/forge_variant.hpp"
#include "halo2/native_unit_interaction.hpp"

namespace halo2 {
// The stock scenario owns these objects. One netgame spawn can have
// several templates. Only the row used by adopt_source_netgame_rows is
// a placement, and a child attachment cannot be moved independently.
inline ForgePiece forge_placement_type(const LevelContent &content, std::size_t placement) {
  if (placement >= content.objects.size() || placement >= forge_no_placement)
    return ForgePiece::count;
  const auto &row = content.objects[placement];
  if (row.model_attachment || row.definition == null_datum)
    return ForgePiece::count;
  if (!row.forge_source_map.empty())
    return row.type == 1 ? ForgePiece::new_vehicle : row.type == 11 ? ForgePiece::new_prop : ForgePiece::count;
  if (row.netgame_row >= 0) {
    if (!content.unit_interactions)
      return ForgePiece::count;
    const auto &defaults = content.unit_interactions->netgame_placements;
    const auto entry = defaults.find(unsigned(row.netgame_row));
    if (entry == defaults.end() || entry->second != placement)
      return ForgePiece::count;
  } else if (row.flags & 1u)
    return ForgePiece::count;
  return row.type == 1 ? ForgePiece::vehicle : row.type == 11 ? ForgePiece::prop : ForgePiece::count;
}
inline bool forge_template_matches(const LevelContent &content, const ForgeObject &object) {
  const auto type = forge_placement_type(content, object.placement);
  if (type == ForgePiece::count) return false;
  if (forge_copy(type))
    return type == object.piece && object.source_definition == content.objects[object.placement].definition;
  return !object.source_definition && type == forge_template_piece(object.piece);
}
} // namespace halo2
