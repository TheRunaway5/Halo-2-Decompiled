#include "halo2/path_tracing/lightmap_emission.hpp"
#include "halo2/path_tracing/glow.hpp"
#include "halo2/tags/directory.hpp"
#include <algorithm>
#include <cmath>
#include <map>
#include <tuple>

namespace halo2::path_tracing {
namespace {
// s_shader_definition: runtime_properties is the tag block at +12.
// s_shader_properties (80 bytes): diffuse_map +0, lightmap_emissive_map +8
// (a tag reference: group, then datum), lightmap_emissive_color +16 (three
// floats), lightmap_emissive_power +28.
constexpr std::size_t properties_block=12,properties_size=80;
constexpr std::size_t emissive_map_datum=12,emissive_color=16,emissive_power=28;
bool finite(Vec3 value) {return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);}
}
Vec3 lightmap_radiance(const LightmapEmission& emission) {
    const float scale=lightmap_power_radiance*emission.power;
    return {scale*emission.color.x*emission.map_color.x,scale*emission.color.y*emission.map_color.y,
            scale*emission.color.z*emission.map_color.z};
}
std::vector<Light> bsp_downlights(const Mesh& mesh) {
    enum class Role {Other,Strip,Beam};
    std::vector<Role> roles;
    roles.reserve(mesh.materials.size());
    for(const auto& m:mesh.materials) {
        auto role=Role::Other;
        if(m.name=="scenarios\\shaders\\covenant\\military\\lights\\c_light_white_x" &&
           m.template_name=="shaders\\shader_templates\\opaque\\illum_bloom_opaque" &&
           m.forward_pass && m.forward_vertex==2 && !m.forward_blend)role=Role::Strip;
        if(m.name=="scenarios\\shaders\\solo\\highcharity\\long_volume" &&
           m.template_name=="shaders\\shader_templates\\transparent\\one_add_illum_detail" &&
           m.forward_pass && m.forward_blend==3)role=Role::Beam;
        roles.push_back(role);
    }
    if(std::ranges::find(roles,Role::Strip)==roles.end() ||
       std::ranges::find(roles,Role::Beam)==roles.end())return {};

    // Each curved strip has duplicate back faces. The crossed cards are
    // split at cluster boundaries. Neither triangle nor card count measures
    // lamp power. Accumulate bounds per authored part before matching.
    struct Bounds {
        Vec3 lo{INFINITY,INFINITY,INFINITY},hi{-INFINITY,-INFINITY,-INFINITY};
        void include(Vec3 p) {
            lo={std::min(lo.x,p.x),std::min(lo.y,p.y),std::min(lo.z,p.z)};
            hi={std::max(hi.x,p.x),std::max(hi.y,p.y),std::max(hi.z,p.z)};
        }
    };
    using Part=std::tuple<int,unsigned,unsigned,unsigned>;
    std::map<Part,Bounds> strips,beams;
    for(const auto& v:mesh.vertices) {
        if(v.bsp_cluster<0 || v.material>=roles.size() || roles[v.material]==Role::Other ||
           !finite(v.position))continue;
        auto& parts=roles[v.material]==Role::Strip?strips:beams;
        parts[{v.bsp_cluster,v.source_section,v.source_part,v.material}].include(v.position);
    }
    std::vector<Light> lights;
    for(const auto& [part,strip]:strips) {
        Vec3 center{(strip.lo.x+strip.hi.x)*.5f,(strip.lo.y+strip.hi.y)*.5f,
                    (strip.lo.z+strip.hi.z)*.5f};
        if(strip.hi.x<=strip.lo.x || strip.hi.y<=strip.lo.y)continue;
        float bottom=strip.lo.z;
        // Follow only contiguous sections through which the strip axis
        // passes. A card elsewhere in the same BSP cannot extend the beam.
        for(;;) {
            const float previous=bottom;
            for(const auto& [key,card]:beams) {
                if(center.x<card.lo.x || center.x>card.hi.x ||
                   center.y<card.lo.y || center.y>card.hi.y ||
                   card.hi.z<bottom-.01f || card.hi.z>strip.hi.z+.01f)continue;
                bottom=std::min(bottom,card.lo.z);
            }
            if(bottom==previous)break;
        }
        const float span=center.z-bottom;
        if(span<=strip.hi.z-strip.lo.z)continue;
        const auto color=average_image_rgba(mesh.materials[std::get<3>(part)].diffuse);
        if(!color)continue;
        // Art direction for a zero-radiosity fixture: the end of the
        // visible shaft is at half range (one quarter radial irradiance).
        Light lamp{center,2.f*span,{(*color)[0],(*color)[1],(*color)[2]}};
        lamp.planes[0]={0,0,1,center.z};
        lights.push_back(lamp);
    }
    return lights;
}
std::unordered_map<std::uint32_t,LightmapEmission> load_lightmap_emissions(const Cache& cache) {
    std::unordered_map<std::uint32_t,LightmapEmission> result;
    // Zero-size tags are deduplicated aliases of another shader's payload,
    // which this loop reads under its own datum.
    for(const auto& tag:cache.select_tags({.group=TagGroup{"shad"},.require_address=true,.minimum_size=properties_block+8}))try {
        const Bytes shader(cache.tag_payload(tag.handle()));
        if(shader.size()<properties_block+8 || !shader.u32(properties_block))continue;
        const Bytes properties(cache.read_tag_bytes(shader.u32(properties_block+4),properties_size));
        LightmapEmission emission;
        emission.color={properties.f32(emissive_color),properties.f32(emissive_color+4),properties.f32(emissive_color+8)};
        emission.power=properties.f32(emissive_power);
        if(!std::isfinite(emission.power) || !(emission.power>0.f) || !finite(emission.color) ||
           !(emission.color.x>0.f || emission.color.y>0.f || emission.color.z>0.f))continue;
        // The emissive map shapes the emission over the surface; its mean
        // keeps the surface's total power. An unreadable map counts as white.
        if(const auto map=properties.u32(emissive_map_datum);map!=0xffffffffu)try {
            if(const auto mean=average_image_rgba(cache.load_bitmap(map,0)))
                emission.map_color={(*mean)[0],(*mean)[1],(*mean)[2]};
        } catch(const FormatError&) {}
        result.emplace(tag.datum,emission);
    } catch(const FormatError&) {
        // A shader whose properties cannot be read is simply not a light
        // source here; this optional lookup must never fail a map load.
    }
    return result;
}
}
