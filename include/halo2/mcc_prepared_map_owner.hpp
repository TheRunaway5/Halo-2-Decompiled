#pragma once
#include "halo2/mcc_native_map_owner.hpp"
#include <map>
#include <memory>
#include <vector>

namespace halo2 {

class PreparedCacheSigningDataTu15;

// Local admission result, retained across MCC decoding by the caller.
// The optional sound pointer binds only after canonical Cache initialization.
// This adds no serialized native identity. Metadata values own their exact bytes,
// including binary scalar-table snapshots when named by the owner index.
struct MccPreparedMapOwner {
    struct OriginalSoundCatalog {
        std::filesystem::path directory;
        std::string sha256, original_map;
    };
    std::filesystem::path cache_root;
    std::optional<MccNativeMapBinding> binding;
    std::map<std::string, std::string> metadata;
    std::optional<OriginalSoundCatalog> original_sound_catalog;
    std::shared_ptr<const PreparedCacheSigningDataTu15> cache_signing_data_tu15;
    bool indexed{};
};

// Forge reads references from converted stock multiplayer scenarios only.
// No executable data, shaders or resources are borrowed from these files.
class MccForgeSources {
public:
    explicit MccForgeSources(const std::filesystem::path &shared);
    std::vector<std::filesystem::path> maps;
    bool matches(const std::filesystem::path &, std::span<const std::byte>) const;
private:
    std::map<std::filesystem::path, std::string> hashes_;
};

// The caller supplies its ALREADY read final encoded map, before MCC decoding.
// Inference is restricted to an immediate halo2/h2_maps_win64_dx11 map with
// that exact directory as its explicit shared owner. Arbitrary/nested paths
// need an explicit prepared root. Without an inferred preparation, returns
// nullopt; an explicit root or declared owner with bad metadata throws.
//
// A no-index legacy preparation only projects exact immediate stock owners.
// Nested/mod maps never inherit a stock bank by basename. The returned library
// JSON snapshots, rather than reopened filenames, must reach the existing
// shader/bootstrap/closure validators. This authenticates metadata ownership,
// not program/payload closure, conversion completeness or gameplay readiness.
std::optional<MccPreparedMapOwner> admit_mcc_prepared_map_owner(
    const std::filesystem::path& map,
    const std::filesystem::path& explicit_shared_directory,
    std::span<const std::byte> admitted_encoded_source,
    std::optional<std::filesystem::path> explicit_prepared_root = std::nullopt);

}
