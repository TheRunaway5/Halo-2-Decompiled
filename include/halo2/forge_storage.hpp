#pragma once
#include <cstdint>
#include <filesystem>
#include <optional>

namespace halo2 {
struct ForgeVariant;
inline constexpr unsigned forge_slot_count = 8;
std::filesystem::path forge_variant_path(const std::filesystem::path &map, unsigned slot);
ForgeVariant load_forge_variant(const std::filesystem::path &map, unsigned slot, bool allow_new,
                                std::optional<std::uint64_t> *source_catalog = nullptr);
void save_forge_variant(const std::filesystem::path &map, unsigned slot, const ForgeVariant &,
                        std::uint64_t source_catalog = 0);
} // namespace halo2
