#pragma once
#include "halo2/cache.hpp"
#include <string_view>

namespace halo2::path_tracing {
// The model environment tint has three channels. Use its spare w lane for
// the PT response variant. Values 0..1 are reserved for the BSP bake weight.
enum class ModelFinish : unsigned {Default=1,Carapace,HumanSkin,Cornea,Dress,Medal,HumanFace};
inline ModelFinish model_finish(std::string_view name) {
    if(!name.starts_with("objects\\characters\\"))return ModelFinish::Default;
    const auto split=name.find_last_of('\\');
    const auto owner=name.substr(0,split),part=name.substr(split+1);
    if(owner=="objects\\characters\\elite\\shaders" &&
       (part=="arms" || part=="legs" || part=="torso" || part=="helmet" || part=="helmet_ultra"))
        return ModelFinish::Carapace;
    if(owner=="objects\\characters\\lord_hood\\shaders") {
        if(part=="head_lord_hood")return ModelFinish::HumanFace;
        if(part=="hands_lord_hood")return ModelFinish::HumanSkin;
        if(part=="eyes_lord_hood")return ModelFinish::Cornea;
        if(part=="fabric_lord_hood")return ModelFinish::Dress;
        if(part=="medals_lord_hood")return ModelFinish::Medal;
    }
    if(owner=="objects\\characters\\miranda\\shaders") {
        if(part=="head_miranda")return ModelFinish::HumanFace;
        if(part=="hands_miranda")return ModelFinish::HumanSkin;
        if(part=="eyes_miranda")return ModelFinish::Cornea;
        if(part=="body_miranda" || part=="fabric_miranda")return ModelFinish::Dress;
        if(part=="medals_miranda" || part=="pins_miranda")return ModelFinish::Medal;
    }
    if(owner=="objects\\characters\\marine\\shaders") {
        if(part.starts_with("head_"))return ModelFinish::HumanFace;
        if(part=="eyes_blue" || part=="eyes_brown")return ModelFinish::Cornea;
        if(part=="marine_dress")return ModelFinish::Dress;
        if(part=="marine_medals")return ModelFinish::Medal;
    }
    if(name=="objects\\characters\\marine\\dress_cap\\shaders\\fabric_lord_hood")return ModelFinish::Dress;
    return ModelFinish::Default;
}
// Scoped to the authored shader owners used in the opening cinematics. Some
// materials are reused in later levels and retain the same finish there.
inline SourceSurfaceMaterial heretic_surface_material(std::string_view owner,std::string_view leaf) {
    using Finish=SourceSurfaceMaterial;
    if(owner=="objects\\characters\\prophet\\shaders") {
        if(leaf=="headdress")return Finish::Polished;
        if(leaf=="minor_body" || leaf=="minor_head")return Finish::Metal; // Both bind metal_dirty.
        if(leaf=="head_tendrils_and_teeth")return Finish::Skin;
        const auto split=leaf.find('_');
        if(split==std::string_view::npos)return Finish::Unknown;
        const auto character=leaf.substr(0,split),part=leaf.substr(split+1);
        const bool prophet=character=="mercy" || character=="regret" || character=="truth";
        if((prophet || character=="minor") && part=="eyes")return Finish::Lens;
        if(prophet && (part=="head" || part=="skin" || part=="hands"))return Finish::Skin;
        if(prophet && part=="body")return Finish::Fabric;
        if(prophet && part=="helmet")return Finish::Polished;
    }
    if(owner=="objects\\characters\\elite\\shaders") {
        if(leaf=="head")return Finish::Skin;
        if(leaf=="council_helmet" || leaf=="helmet_ultra" || leaf=="elite_honor_armor" || leaf=="pike")
            return Finish::CoatedMetal;
    }
    if(owner=="objects\\characters\\brute\\shaders") {
        if(leaf=="brute_honor_armor")return Finish::CoatedMetal;
        if(leaf=="brute")return Finish::Fabric; // Matte pelt under the separate shoulder plates.
        if(leaf=="brute_head")return Finish::Skin;
        if(leaf=="brute_shoulder_armor" || leaf=="tartarus_shoulder_armor")return Finish::Metal;
    }
    if(owner=="objects\\characters\\dervish\\shaders" &&
       (leaf=="dervish_nude_body" || leaf=="dervish_nude_brand"))return Finish::Skin;
    if(owner=="objects\\characters\\grunt\\shaders" && (leaf=="grunt_arms" || leaf=="grunt_legs"))
        return Finish::Skin;
    if(owner=="objects\\characters\\hunter\\shaders") {
        if(leaf=="hunter_head" || leaf=="hunter_arms_and_legs" || leaf=="hunter_arm_huge" ||
           leaf=="hunter_torso")return Finish::CoatedMetal;
        if(leaf=="fuel_gun")return Finish::Metal;
    }
    if(owner=="objects\\characters\\jackal\\shaders" && leaf=="jackal_shield_emitter")return Finish::Metal;
    if(owner=="objects\\characters\\marine\\shaders") {
        if(leaf=="hat" || leaf=="marine_wounded")return Finish::Fabric;
        if(leaf=="helmet_pilot")return Finish::CoatedMetal;
        if(leaf=="marine_medals")return Finish::Polished;
        if(leaf=="comm_pack")return Finish::Polymer;
    }
    if((owner=="objects\\characters\\lord_hood\\shaders" ||
        owner=="objects\\characters\\marine\\dress_cap\\shaders") && leaf=="fabric_lord_hood")return Finish::Fabric;
    if(owner=="objects\\characters\\lord_hood\\shaders") {
        if(leaf=="head_lord_hood" || leaf=="hands_lord_hood")return Finish::Skin;
        if(leaf=="medals_lord_hood")return Finish::Polished;
        if(leaf=="ribbons_lord_hood")return Finish::Fabric;
        if(leaf=="eyes_lord_hood")return Finish::Lens;
    }
    if(owner=="objects\\characters\\miranda\\shaders") {
        if(leaf=="head_miranda" || leaf=="hands_miranda")return Finish::Skin;
        if(leaf=="body_miranda" || leaf=="fabric_miranda" || leaf=="badges_miranda")return Finish::Fabric;
        if(leaf=="pins_miranda" || leaf=="medals_miranda")return Finish::Polished;
        if(leaf=="eyes_miranda")return Finish::Lens;
    }
    if(owner=="objects\\characters\\masterchief\\shaders") {
        if(leaf=="masterchief")return Finish::CoatedMetal;
        if(leaf=="masterchief_visor")return Finish::Lens;
    }
    if(owner=="objects\\vehicles\\gravity_throne\\shaders") {
        if(leaf=="throne_shiny")return Finish::CoatedMetal;
        if(leaf=="throne_dull")return Finish::Metal;
    }
    if(owner=="objects\\vehicles\\banshee\\shaders") {
        if(leaf=="banshee" || leaf=="banshee_oil_cab")return Finish::CoatedMetal;
        if(leaf=="banshee_torn" || leaf=="banshee_destroyed")return Finish::Metal;
    }
    if(owner=="objects\\cinematics\\human\\medals\\shaders") {
        if(leaf=="medal_velvet")return Finish::Fabric;
        if(leaf=="medal_case")return Finish::Polymer;
        if(leaf=="colonial_cross")return Finish::Polished;
    }
    if(owner=="objects\\cinematics\\human\\optics\\shaders" && leaf=="optics")return Finish::Lens;
    if((owner=="objects\\cinematics\\covenant\\branding_iron\\shaders" &&
        (leaf=="branding_iron" || leaf=="branding_staff")) ||
       (owner=="objects\\cinematics\\covenant\\elite_helmet_charred\\shaders" && leaf=="elite_helmet_charred") ||
       (owner=="objects\\weapons\\melee\\gravity_hammer\\shaders" && leaf=="hammer"))
        return Finish::Metal;
    if(owner=="objects\\cinematics\\news_drone\\shaders" && leaf=="news_drone")return Finish::CoatedMetal;
    if((owner=="objects\\cinematics\\human\\equipment_cart\\shaders" && leaf=="equipment_cart") ||
       (owner=="objects\\cinematics\\human\\power_core\\shaders" && leaf=="power_core") ||
       (owner=="objects\\cinematics\\human\\pillarofautumn\\shaders" &&
        (leaf=="poa_class" || leaf=="poa_class_engine")))
        return Finish::Metal;
    if(owner=="scenarios\\objects\\covenant\\military\\capital_ship\\shaders" &&
       (leaf=="capital_ship_a" || leaf=="capital_ship_b"))return Finish::CoatedMetal;
    if(owner=="scenarios\\objects\\covenant\\military\\battle_cruiser\\shaders" &&
       (leaf=="battle_cruiser_a" || leaf=="battle_cruiser_b" || leaf=="battle_cruiser_c"))
        return Finish::CoatedMetal;
    if(owner=="objects\\cinematics\\human\\inamberclad\\shaders" &&
       (leaf=="inamberclad_fore" || leaf=="inamberclad_aft" || leaf=="inamberclad_details"))
        return Finish::Metal;
    if(owner=="objects\\vehicles\\longsword\\shaders") {
        if(leaf=="longsword_hull")return Finish::Metal;
        if(leaf=="longsword_glass")return Finish::Lens;
    }
    if(owner=="scenarios\\objects\\forerunner\\industrial\\halo\\shaders" &&
       (leaf=="halo_inner_ring" || leaf=="halo_outer_ring"))return Finish::Metal;
    if(owner=="scenarios\\objects\\forerunner\\industrial\\halo_exploding\\shaders" &&
       (leaf=="halo_inner_ring_destroyed" || leaf=="halo_outer_ring_destroyed" || leaf=="halo_guts_destroyed"))
        return Finish::Metal;
    if(owner=="scenarios\\objects\\solo\\spacestation\\ss_switch\\shaders" && leaf=="ss_switch")
        return Finish::Polymer;
    if(owner=="scenarios\\shaders\\solo\\highcharity" && (leaf=="conduit_metal" || leaf=="grav_pad"))
        return Finish::Metal;
    if(owner=="scenarios\\shaders\\covenant\\military\\metals") {
        if(leaf=="cov_blue" || leaf=="cov_dark_blue" || leaf=="cov_dark_purple" ||
           leaf=="cov_purple" || leaf=="cov_blue_ext" ||
           leaf=="panel_f_blue" || leaf=="panel_f_purple" || leaf=="panel_g_blue" ||
           leaf=="panel_g_purple" || leaf=="panel_f_blue_ribbed" ||
           leaf=="strip_a_blue" || leaf=="strip_a_purple" || leaf=="strip_a_blue_lit" ||
           leaf=="strip_a_purple_lit" || leaf=="rounded_carapace" || leaf=="scallop")
            return Finish::CoatedMetal;
        if(leaf=="panel_f_grey" || leaf=="strip_a_grey" || leaf=="strip_b" || leaf=="grand_door")
            return Finish::Metal;
    }
    if(owner=="scenarios\\shaders\\solo\\spacestation") {
        if(leaf=="carpet_hall" || leaf=="carpet_tile")return Finish::Fabric;
        if(leaf=="door_tram" || leaf=="gunrack_interior")return Finish::Metal;
        if(leaf=="panel_floor_rubber")return Finish::Rubber;
        if(leaf=="panel_mech_strips_hazard_stripe" || leaf=="panel_mech_tile_orange")return Finish::CoatedMetal;
        if(leaf=="panel_strips_unpainted" || leaf=="exterior_gun_sheath" || leaf=="exterior_gun_bar" ||
           leaf=="panel_mech_floor" || leaf=="tile_metal_dark")return Finish::Metal;
    }
    return Finish::Unknown;
}

inline bool heretic_nearby_reflector(const Material& material) {
    using Finish=SourceSurfaceMaterial;
    const auto name=std::string_view(material.name);
    const auto finish=material.source_surface_material;
    if(finish==Finish::CoatedMetal)
        return name.starts_with("objects\\characters\\elite\\shaders\\") ||
            name=="objects\\characters\\brute\\shaders\\brute_honor_armor" ||
            name=="objects\\vehicles\\gravity_throne\\shaders\\throne_shiny";
    if(finish==Finish::Polished)return name.starts_with("objects\\characters\\prophet\\shaders\\");
    return finish==Finish::Lens && name=="objects\\characters\\masterchief\\shaders\\masterchief_visor";
}
}
