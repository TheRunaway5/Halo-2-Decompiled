#pragma once
#include <cstdint>
#include <cstdlib>
#include <string_view>

namespace halo2::path_tracing {
// The original shader, not the shared bitmap, owns a finish. In particular
// the visor and painted helmet share a base image, as do several Dervish parts.
enum class CharacterFinish {
    None, Paint, Visor, Plate, Cloth, Flesh, DarkMetal, Glass, Iridescent, Luminous,
    RedShell, DullMetal, AmberMetal
};
inline constexpr std::string_view brute_plasma_shaders="objects\\weapons\\rifle\\brute_plasma_rifle\\shaders\\";
inline constexpr std::uint32_t character_pbr_flag=1u<<26;
inline constexpr std::uint32_t arbiter_plate_flag=1u<<27,arbiter_skin_flag=1u<<28;

inline bool character_pbr_enabled() {
    // Keep a stable policy for the lifetime of all resident roots and aliases.
    static const bool enabled=[] {
        const auto* setting=std::getenv("HALO2_PATH_TRACING_CHARACTER_PBR");
        return !setting || std::string_view(setting)!="0";
    }();
    return enabled;
}
inline CharacterFinish character_finish(std::string_view name) {
    using Finish=CharacterFinish;
    if(!name.starts_with("objects\\characters\\") && !name.starts_with("objects\\weapons\\rifle\\"))
        return Finish::None;
    if(!character_pbr_enabled())return Finish::None;
    if(name=="objects\\weapons\\rifle\\battle_rifle\\shaders\\battle_rifle_metal")return Finish::DarkMetal;
    if(name=="objects\\weapons\\rifle\\battle_rifle\\shaders\\battle_rifle_lens")return Finish::Glass;
    if(name=="objects\\weapons\\rifle\\plasma_rifle\\shaders\\plasma_rifle_main")return Finish::Iridescent;
    if(name=="objects\\weapons\\rifle\\plasma_rifle\\shaders\\plasma_rifle_luminous")return Finish::Luminous;
    if(name.starts_with(brute_plasma_shaders)) {
        const auto leaf=name.substr(brute_plasma_shaders.size());
        if(leaf=="plasma_rifle_main" || leaf=="plasma_rifle_lod")return Finish::RedShell;
        if(leaf=="plasma_rifle_luminous")return Finish::Luminous;
        if(leaf=="plasma_rifle_dull")return Finish::DullMetal;
        if(leaf=="plasma_rifle_amber")return Finish::AmberMetal;
        return Finish::None; // The transparent gauge and plasma current keep their own passes.
    }
    if(name=="objects\\characters\\masterchief\\shaders\\masterchief" ||
       name=="objects\\characters\\masterchief\\fp\\shaders\\fp_arms")return Finish::Paint;
    if(name=="objects\\characters\\masterchief\\shaders\\masterchief_visor")return Finish::Visor;
    if(name=="objects\\characters\\dervish\\shaders\\dervish_armor" ||
       name=="objects\\characters\\dervish\\shaders\\dervish_helmet" ||
       name=="objects\\characters\\dervish\\fp\\shaders\\fp_dervish_armor")return Finish::Plate;
    if(name=="objects\\characters\\dervish\\shaders\\dervish_cloth" ||
       name=="objects\\characters\\dervish\\fp\\shaders\\fp_dervish_cloth")return Finish::Cloth;
    if(name=="objects\\characters\\dervish\\shaders\\dervish_flesh")return Finish::Flesh;
    return Finish::None;
}
inline bool arbiter_finish(CharacterFinish finish) {
    return finish==CharacterFinish::Plate || finish==CharacterFinish::Cloth || finish==CharacterFinish::Flesh;
}
inline bool cinematic_clamped_texture(std::string_view name) {
    return arbiter_finish(character_finish(name)) ||
        name=="objects\\characters\\prophet\\shaders\\metal" ||
        name=="objects\\characters\\dervish\\shaders\\dervish_nude_body" ||
        name=="objects\\characters\\dervish\\shaders\\dervish_nude_brand";
}
inline bool cinematic_cutout(std::string_view name) {
    return (name=="objects\\characters\\dervish\\shaders\\dervish_teeth" && character_pbr_enabled()) ||
        name=="objects\\characters\\prophet\\shaders\\head_tendrils_and_teeth" ||
        name=="objects\\characters\\jackal\\shaders\\jackal_teethandspikes" ||
        name=="objects\\cinematics\\human\\medals\\shaders\\colonial_cross" ||
        name=="objects\\vehicles\\banshee\\shaders\\banshee_torn";
}
}
