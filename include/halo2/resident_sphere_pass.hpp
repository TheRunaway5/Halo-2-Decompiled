#pragma once
#include "halo2/world_material.hpp"

namespace halo2 {
// Keep this next to the immutable shader/LOD/light slot that admitted the
// images. The pixel program is the one *before* remapping the live light.
struct ResidentSpherePass {
    std::size_t selected{};
    unsigned ordinal{};
    std::array<std::int32_t,8> switches{};
    PixelProgram program{};
    std::uint32_t shader{};
    unsigned lod{};
    std::uint32_t brightness{};

    // The result is for a raw draw using this slot's resident descriptors.
    // Its program, color, vertex constants and extended bank are per draw.
    bool matches(const Material &authored,const EffectLightDefinition &,const EffectLightUniforms &) const;
    Material complete(const Cache &,const Material &authored,
        const EffectLightDefinition &,const EffectLightUniforms &) const;
};

std::vector<Material> preload_sphere_passes(const Cache &,const Material &,
    const EffectLightDefinition &,const EffectLightUniforms &,std::vector<ResidentSpherePass> &);
}
