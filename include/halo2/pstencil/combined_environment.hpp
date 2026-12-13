#pragma once
#include "halo2/cache.hpp"
namespace halo2::pstencil {
// Recognize complete combined lightmap programs with the same cube response.
bool supports_combined_environment_program(const Material&);
// Same native texture/cube program, with the clamped base sampler used by
// Dervish's lower LODs. A separate query keeps pStencil admission unchanged.
bool supports_clamped_texture_environment(const Material&);
// Exact current Chief visor consumers, including the texture-combined LODs.
// Unknown controls, implementations and vertex interfaces remain unmodified.
bool supports_combined_visor_environment(const Material&);
const Material* combined_visor_environment(const Material&);
void suppress_combined_visor_environment(PixelProgram&);
// Reuse a validated current independent environment interface with this
// visor's actual bump/cube, UV transforms and source owner. This own companion
// is scheduled only in pStencil; it uses the recovered response and current
// texture-accumulation alpha. It does not establish complete 2003 MRT alpha.
std::optional<Texture> load_reference_visor_cube(const Cache&);
Material separate_visor_environment(const Material& visor,const Material& independent,
    const Texture* reference_cube=nullptr);
void trace_visor_environment(std::uint64_t frame,unsigned lod,unsigned vertices);
}
