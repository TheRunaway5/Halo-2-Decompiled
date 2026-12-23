#pragma once
#include "halo2/math.hpp"
#include <array>

namespace halo2 {
// The numeric identifiers are part of the saved variant. Append new pieces.
enum class ForgePiece : unsigned {
  block, crate, floor, deck, wall, barrier, railing, column, arch, window,
  ramp, slope, bridge, bunker, spawn, sender, receiver, lift, vehicle, prop, new_vehicle, new_prop, count
};
enum class ForgeMode : unsigned { normal, fixed, phased };
inline constexpr bool forge_structure(ForgePiece piece) { return piece < ForgePiece::spawn; }
inline constexpr bool forge_copy(ForgePiece piece) {
  return piece == ForgePiece::new_vehicle || piece == ForgePiece::new_prop;
}
inline constexpr ForgePiece forge_template_piece(ForgePiece piece) {
  return piece == ForgePiece::new_vehicle ? ForgePiece::vehicle :
         piece == ForgePiece::new_prop ? ForgePiece::prop : piece;
}
inline constexpr unsigned forge_vehicle_limit = 8, forge_prop_limit = 32, forge_moving_limit = 32;
inline constexpr unsigned forge_copy_limit(ForgePiece piece) {
  return piece == ForgePiece::new_vehicle ? forge_vehicle_limit :
         piece == ForgePiece::new_prop ? forge_prop_limit : 0;
}
inline constexpr bool forge_placement(ForgePiece piece) {
  return piece == ForgePiece::vehicle || piece == ForgePiece::prop;
}
inline constexpr bool forge_editor_only(ForgePiece piece) {
  return piece == ForgePiece::spawn || forge_placement(piece) || forge_copy(piece);
}
inline constexpr ForgeMode forge_mode_default(ForgePiece piece) {
  return forge_placement(piece) || forge_copy(piece) ? ForgeMode::normal : ForgeMode::fixed;
}

struct ForgePieceInfo {
  const char *name;
  Vec3 half_size;
  unsigned cost;
  bool marker{};
};

// World units. Building pieces pivot around their bounding box center.
// Gameplay markers pivot at the floor, with their forward axis along +X.
inline constexpr std::array<ForgePieceInfo, unsigned(ForgePiece::count)> forge_pieces{{
    {"Block",              {.5f, .5f, .5f},       20},
    {"Cargo crate",        {.375f, .375f, .375f}, 30},
    {"Floor",              {1, 1, .0625f},        20},
    {"Large platform",     {2, 2, .125f},         35},
    {"Wall",               {.125f, 1, .75f},      20},
    {"Barricade",          {.1875f, 1, .25f},     30},
    {"Railing",            {.0625f, 1, .25f},     25},
    {"Pillar",             {.25f, .25f, 1},       30},
    {"Doorway",            {.25f, 1, .75f},       40},
    {"Window",             {.125f, 1, .75f},      40},
    {"Ramp",               {1, 1, .5f},           30},
    {"Long ramp",          {2, 1, .5f},           40},
    {"Bridge",             {2, 1, .375f},         80},
    {"Bunker",             {1, 1, .75f},         100},
    {"Respawn point",      {.375f, .375f, .375f}, 10, true},
    {"Teleporter sender",  {.5f, .5f, .375f},     50, true},
    {"Teleporter exit",    {.5f, .5f, .375f},     50, true},
    {"Gravity lift",       {.5f, .5f, .375f},     75, true},
    {"Vehicle spawn",      {.5f, .5f, .375f},    100, true},
    {"Prop spawn",         {.375f, .375f, .375f}, 30, true},
    {"New vehicle",        {.5f, .5f, .375f},    100, true},
    {"New prop",           {.375f, .375f, .375f}, 30, true},
}};
inline constexpr std::array<const char *, 8> forge_colors{
    "Steel", "Red", "Blue", "Gold", "Green", "Purple", "Orange", "Cyan"};

inline AuthoredBasis forge_basis(Vec3 rotation) {
  const auto forward = direction(rotation.z, rotation.y);
  const Vec3 left{-std::sin(rotation.z), std::cos(rotation.z), 0};
  const auto up = cross(forward, left);
  const auto c = std::cos(rotation.x), s = std::sin(rotation.x);
  return {forward, left * c + up * s, up * c - left * s};
}
} // namespace halo2
