#pragma once
#include "halo2/cache.hpp"
#include <cstdio>
#include <cstdlib>
#include <map>
#include <mutex>
#include <tuple>

namespace halo2 {
// A live draw or the renderer owns each immutable pass. The map must neither
// pin expired definitions nor share an identity across Cache objects (copies
// of the same Cache can share the underlying bitmap storage).
struct ParticleMaterialOwners {
  using Key=std::tuple<std::uintptr_t,std::uint32_t,unsigned,unsigned,unsigned>;
  std::mutex& mutex;
  std::map<Key,std::weak_ptr<const ParticleMaterial>> entries{};
  std::uint64_t generation{},hits{},created{};
  const bool reference=std::getenv("HALO2_REFERENCE_PARTICLE_MATERIAL_OWNERS")!=nullptr;
};
ParticleMaterialOwners *published_particle_materials(const Cache&) noexcept;

struct Cache::BitmapCache {
  using Key=std::tuple<std::uint32_t,std::uint32_t,std::vector<std::byte>>;
  std::mutex mutex;
  std::map<Key,Texture> entries;
  std::map<std::uint32_t,std::shared_ptr<const Material>> material_metadata;
  std::size_t bytes{};
  bool mcc_published=false;

  // The immutable render metadata has the same publication boundary as
  // bitmap residency. External section resources keep their own read checks.
  using Section=std::pair<std::uint32_t,unsigned>;
  struct NodeMap {std::vector<std::uint8_t> nodes;std::uint32_t resource_size{};};
  std::map<Section,NodeMap> prt_nodes;
  std::optional<std::uint32_t> attenuation_bitmap;
  const bool lookup_stats=std::getenv("HALO2_LOCAL_PUBLICATION_STATS")!=nullptr;
  const bool reference=std::getenv("HALO2_REFERENCE_WORLD_MATERIAL_LOOKUPS")!=nullptr;
  std::uint64_t node_hits{},section_bytes{},attenuation_hits{};
  ParticleMaterialOwners particle_materials{mutex};
  bool published(bool vista,bool mcc) const {
    return !reference && !vista && (!mcc || mcc_published);
  }
  void invalidate_metadata() {
    material_metadata.clear();
    prt_nodes.clear();
    attenuation_bitmap.reset();
    particle_materials.entries.clear();
    ++particle_materials.generation;
  }
  ~BitmapCache() {
    if(lookup_stats && (node_hits || attenuation_hits))
      std::fprintf(stderr,"World material reuse: prt_nodes=%llu section_bytes=%llu attenuation=%llu\n",
          (unsigned long long)node_hits,(unsigned long long)section_bytes,(unsigned long long)attenuation_hits);
    if(lookup_stats && (particle_materials.hits || particle_materials.created))
      std::fprintf(stderr,"Particle material owners: reused=%llu created=%llu\n",
          (unsigned long long)particle_materials.hits,(unsigned long long)particle_materials.created);
  }
};
} // namespace halo2
