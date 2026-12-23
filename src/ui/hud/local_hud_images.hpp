#pragma once

#include "halo2/cache.hpp"
#include <bit>
#include <cstring>
#include <type_traits>
#include <utility>
#include <vector>

namespace halo2::detail::local_hud_images {

// Each ordinary bitmap image has a distinct material, even when it uses
// the same widget inputs and authored shader. Compare the inputs consumed
// by animate_forward_constants and remap_pixel_externs. Compare FP data by
// representation to preserve signed zero and avoid changing exception flags.
template<class T>
bool same_records(const std::vector<T>& a,const std::vector<T>& b) noexcept {
    static_assert(std::is_trivially_copyable_v<T> && std::has_unique_object_representations_v<T>);
    return a.size()==b.size() && (a.empty() || std::memcmp(a.data(),b.data(),a.size()*sizeof(T))==0);
}

inline bool same_animation(const ShaderAnimation& a,const ShaderAnimation& b) noexcept {
    if(a.tables!=b.tables || a.overlays.size()!=b.overlays.size() ||
       !same_records(a.passes,b.passes) || !same_records(a.parameters,b.parameters) ||
       !same_records(a.implementations,b.implementations) || !same_records(a.references,b.references) ||
       !same_records(a.mappings,b.mappings))return false;
    for(std::size_t i=0;i<a.overlays.size();++i) {
        const auto& x=a.overlays[i];
        const auto& y=b.overlays[i];
        if(x.input!=y.input || x.range!=y.range ||
           std::bit_cast<std::uint32_t>(x.period)!=std::bit_cast<std::uint32_t>(y.period) ||
           x.curve!=y.curve)return false;
    }
    return true;
}

inline bool eligible(const Material& m) noexcept {
    return m.hud_pass && m.forward_pass && m.forward_pass_index==0 && !m.passes.empty() &&
           !m.ui_emblem_pass && !m.object_render_colors && m.animation.tables && !m.animation.overlays.empty();
}

// The first image must already have completed this same widget on this
// display. Shield layers and territories have distinct per-image inputs.
// Emblems also change bitmap selections, object colors and pass constants.
inline bool reuse(unsigned special,const Material& first,Material& image) noexcept {
    if(special==5 || special==7 || &first==&image || !eligible(first) || !eligible(image) ||
       first.shader_switches!=image.shader_switches || first.source_shader_datum!=image.source_shader_datum)
        return false;
    const auto& a=first.passes.front();
    const auto& b=std::as_const(image).passes.front();
    if(&a!=&b && (a.template_pass!=b.template_pass || a.implementation!=b.implementation ||
       !same_records(a.fragments,b.fragments) || !same_records(a.pixel_externs,b.pixel_externs) ||
       a.program.words!=b.program.words || a.program.fragment_offsets!=b.program.fragment_offsets ||
       std::memcmp(&a.constants,&b.constants,sizeof(ShaderConstants))))return false;
    if(!same_animation(first.animation,image.animation))return false;

    // Only the fields overwritten by the ordinary animated shader path.
    // The image, upload identity and each display's material slots stay local.
    image.forward_program=first.forward_program;
    image.program_constants=first.program_constants;
    image.forward_transforms=first.forward_transforms;
    image.forward_diffuse=first.forward_diffuse;
    image.forward_specular=first.forward_specular;
    return true;
}

} // namespace halo2::detail::local_hud_images
