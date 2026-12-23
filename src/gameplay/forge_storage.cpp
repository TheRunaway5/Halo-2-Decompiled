#include "halo2/forge_storage.hpp"
#include "halo2/forge_variant.hpp"
#include <SDL.h>
#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <nlohmann/json.hpp>
#include <numbers>
#include <set>

namespace halo2 {
namespace {
using Json = nlohmann::json;
namespace fs = std::filesystem;

std::string map_key(const fs::path &map) {
  auto name = map.filename().string();
  for (auto &c : name)
    if (c >= 'A' && c <= 'Z')
      c += 'a' - 'A';
  if (!name.ends_with(".map") || name.size() <= 4 || name.size() > 80 ||
      name.substr(0, name.size() - 4).find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_ -") !=
          std::string::npos)
    throw FormatError("Invalid Forge map name");
  return name;
}

unsigned index(const Json &value, unsigned limit) {
  if (!value.is_number_unsigned() || value.get<std::uint64_t>() >= limit)
    throw FormatError("Invalid Forge piece or color");
  return value.get<unsigned>();
}

Vec3 vector(const Json &value) {
  if (!value.is_array() || value.size() != 3)
    throw FormatError("Invalid Forge transform");
  return {value[0].get<float>(), value[1].get<float>(), value[2].get<float>()};
}

bool bounded(Vec3 v, float limit) {
  return std::abs(v.x) <= limit && std::abs(v.y) <= limit && std::abs(v.z) <= limit;
}

} // namespace

void validate_forge_variant(const ForgeVariant &variant) {
  if (variant.objects.size() > forge_object_limit)
    throw FormatError("Forge object limit exceeded");
  std::set<unsigned> placements, ids;
  unsigned vehicles = 0, props = 0, moving = 0, breakables = 0;
  for (const auto &object : variant.objects) {
    if (unsigned(object.piece) >= forge_pieces.size() || object.color >= forge_colors.size() ||
        !bounded(object.position, forge_coordinate_limit) ||
        !bounded(object.rotation, std::numbers::pi_v<float>))
      throw FormatError("Invalid Forge object");
    const bool mobile = forge_structure(object.piece) && object.physics == ForgeMode::normal;
    if (object.physics > ForgeMode::phased ||
        (!forge_structure(object.piece) && !forge_placement(object.piece) && !forge_copy(object.piece) &&
         object.physics != ForgeMode::fixed))
      throw FormatError("Invalid Forge physics mode");
    if (object.breakable && (!forge_structure(object.piece) || ++breakables > forge_breakable_limit))
      throw FormatError("Invalid or excessive breakable Forge pieces");
    if (object.source_definition && (!forge_copy(object.piece) || object.source_definition == 0xffffffffu))
      throw FormatError("Invalid cross-map Forge definition");
    if (object.id ? !ids.insert(object.id).second : mobile || object.breakable || forge_copy(object.piece))
      throw FormatError("Missing or repeated Forge object identity");
    if (forge_copy(object.piece) || forge_placement(object.piece)) {
      if (object.placement >= forge_no_placement ||
          (forge_placement(object.piece) && !placements.insert(object.placement).second))
        throw FormatError("Missing or repeated Forge map object");
    } else if (object.placement != forge_no_placement)
      throw FormatError("Invalid Forge placement reference");
    vehicles += object.piece == ForgePiece::new_vehicle;
    props += object.piece == ForgePiece::new_prop;
    moving += mobile;
  }
  if (vehicles > forge_vehicle_limit || props > forge_prop_limit || moving > forge_moving_limit)
    throw FormatError("Forge body limit exceeded");
  if (forge_cost(variant) > forge_budget)
    throw FormatError("Forge budget exceeded");
}
unsigned forge_cost(const ForgeVariant &variant) {
  unsigned cost = 0;
  for (const auto &object : variant.objects)
    cost += forge_pieces.at(unsigned(object.piece)).cost;
  return cost;
}

fs::path forge_variant_path(const fs::path &map, unsigned slot) {
  if (!slot || slot > forge_slot_count)
    throw FormatError("Invalid Forge slot");
  fs::path root;
  if (const auto *scratch = std::getenv("HALO2_TEST_SCRATCH"); scratch && *scratch)
    root = scratch;
  else {
    std::unique_ptr<char, decltype(&SDL_free)> path(SDL_GetPrefPath("Halo2Native", "Halo2"), SDL_free);
    if (!path)
      throw FormatError("Forge storage unavailable");
    root = path.get();
  }
  return root / "forge" / (map_key(map) + "." + std::to_string(slot) + ".h2forge");
}

ForgeVariant load_forge_variant(const fs::path &map, unsigned slot, bool allow_new,
                                std::optional<std::uint64_t> *source_catalog) {
  if (source_catalog) source_catalog->reset();
  const auto path = forge_variant_path(map, slot);
  if (allow_new && !fs::exists(path))
    return {};
  std::ifstream input(path, std::ios::binary | std::ios::ate);
  if (!input || input.tellg() < 0 || input.tellg() > 256 * 1024)
    throw FormatError("Cannot open Forge variant or file too large");
  std::string bytes(static_cast<std::size_t>(input.tellg()), '\0');
  if (!input.seekg(0).read(bytes.data(), bytes.size()))
    throw FormatError("Incomplete Forge variant");
  ForgeVariant variant;
  try {
    // Reject nested documents before allocating an object tree.
    const auto document = Json::parse(bytes, [](int depth, Json::parse_event_t, Json &) {
      if (depth > 5)
        throw FormatError("Invalid Forge variant nesting");
      return true;
    });
    const bool legacy = document.at("format") == "H2FORGE1";
    const bool current = document.at("format") == "H2FORGE3";
    if ((!legacy && !current && document.at("format") != "H2FORGE2") || document.at("map") != map_key(map))
      throw FormatError("Forge variant belongs to another map or version");
    const auto &objects = document.at("objects");
    if (!objects.is_array() || objects.size() > forge_object_limit)
      throw FormatError("Invalid Forge object list");
    for (const auto &o : objects) {
      variant.objects.push_back({ForgePiece(index(o.at("piece"), forge_pieces.size())),
                                 vector(o.at("position")), vector(o.at("rotation")),
                                 index(o.at("color"), forge_colors.size()),
                                 o.contains("placement") ? index(o.at("placement"), forge_no_placement)
                                                         : forge_no_placement});
      auto &object = variant.objects.back();
      if (!legacy) {
        object.physics = ForgeMode(index(o.at("physics"), 3));
        if (!o.at("id").is_number_unsigned() || o.at("id").get<std::uint64_t>() > 0xffffffffu)
          throw FormatError("Invalid Forge object identity");
        object.id = o.at("id").get<unsigned>();
        if (current) {
          object.breakable = o.at("breakable").get<bool>();
          object.source_definition = index(o.at("source_definition"), 0xffffffffu);
        }
      }
    }
    if (std::ranges::any_of(variant.objects, &ForgeObject::source_definition)) {
      // A shared model can have several variants. Checking its tag alone
      // would not catch a removed donor shifting rows onto another variant.
      const auto &catalog = document.at("source_catalog");
      if (!catalog.is_number_unsigned()) throw FormatError("Invalid Forge source catalog");
      if (source_catalog) *source_catalog = catalog.get<std::uint64_t>();
    }
  } catch (const Json::exception &) {
    throw FormatError("Invalid Forge variant data");
  }
  validate_forge_variant(variant);
  return variant;
}

void save_forge_variant(const fs::path &map, unsigned slot, const ForgeVariant &variant,
                        std::uint64_t source_catalog) {
  validate_forge_variant(variant);
  auto objects = Json::array();
  for (const auto &[piece, p, r, color, placement, physics, id, breakable, source] : variant.objects) {
    objects.push_back({{"piece", unsigned(piece)},
                       {"position", {p.x, p.y, p.z}},
                       {"rotation", {r.x, r.y, r.z}},
                       {"color", color}, {"physics", unsigned(physics)}, {"id", id},
                       {"breakable", breakable}, {"source_definition", source}});
    if (forge_placement(piece) || forge_copy(piece))
      objects.back()["placement"] = placement;
  }
  Json document{{"format", "H2FORGE3"}, {"map", map_key(map)}, {"objects", std::move(objects)}};
  if (std::ranges::any_of(variant.objects, &ForgeObject::source_definition))
    document["source_catalog"] = source_catalog;
  const auto path = forge_variant_path(map, slot);
  fs::create_directories(path.parent_path());
  // Stage on the same filesystem so a failed write never truncates the playable slot.
  const auto stage = path.parent_path() /
                     (path.filename().string() + ".saving-" + std::to_string(SDL_GetPerformanceCounter()));
  if (!fs::create_directory(stage))
    throw FormatError("Could not create Forge save directory");
  const auto temporary = stage / "variant";
  std::error_code ignored;
  try {
    std::ofstream out(temporary, std::ios::binary);
    out << document << '\n';
    out.close();
    if (!out)
      throw FormatError("Could not write Forge variant");
    fs::rename(temporary, path);
  } catch (...) {
    fs::remove(temporary, ignored);
    fs::remove(stage, ignored);
    throw;
  }
  fs::remove(stage, ignored);
}
} // namespace halo2
