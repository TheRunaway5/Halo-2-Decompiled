#pragma once
#include <cstdint>
#include <memory>

namespace halo2 {
class Cache;
struct ParticleMaterial;

// The TU1.5 catalog, world effects and first-person effects all prepare
// immutable passes. Editable material values still use Cache's value loader.
std::shared_ptr<const ParticleMaterial> particle_material_owner(
    const Cache&,std::uint32_t datum,unsigned layer,unsigned pass,unsigned implementation);
} // namespace halo2
