#pragma once
#include "medal_source_fixture.hpp"
#include "cairo_window_source_fixture.hpp"

// Actual object and BSP programs, independent of the synthetic lighting tests.
inline int opening_pbr_source_fixture(const std::filesystem::path& intro,const std::filesystem::path& output) {
    const auto maps=intro.parent_path();
    const std::array paths{intro,maps/"01a_tutorial.map",maps/"01b_spacestation.map"};
    for(const auto& path:paths)if(!std::filesystem::is_regular_file(path))return 77;
    enum class Pass {Model,World,Cutout,Optics,Medal};
    using Finish=pt::ModelFinish;
    struct Case {
        unsigned map;std::string_view shader;float matte,polished;
        Pass pass=Pass::Model;Finish finish=Finish::Default;
    };
    constexpr std::array cases{
        Case{0,"objects\\characters\\elite\\shaders\\torso",.51f,.235f,Pass::Model,Finish::Carapace},
        Case{0,"objects\\characters\\prophet\\shaders\\truth_body",.90f,.79f},
        Case{0,"objects\\characters\\prophet\\shaders\\truth_helmet",.26f,.14f},
        Case{0,"objects\\characters\\prophet\\shaders\\metal",.53f,.29f},
        Case{0,"objects\\characters\\prophet\\shaders\\head_tendrils_and_teeth",.74f,.74f,Pass::Cutout},
        Case{0,"objects\\characters\\brute\\shaders\\tartarus_shoulder_armor",.53f,.29f},
        Case{0,"objects\\characters\\marine\\shaders\\head_morgan",.74f,.47f,Pass::Model,Finish::HumanFace},
        Case{0,"objects\\characters\\elite\\shaders\\teeth",.39f,.39f,Pass::Cutout},
        Case{0,"objects\\characters\\elite\\shaders\\soc_eyes",0,0,Pass::Optics},
        Case{0,"objects\\vehicles\\banshee\\shaders\\banshee",.51f,.235f},
        Case{0,"objects\\vehicles\\banshee\\shaders\\banshee_torn",.53f,.53f,Pass::Cutout},
        Case{0,"scenarios\\objects\\covenant\\military\\capital_ship\\shaders\\capital_ship_a",.51f,.235f},
        Case{0,"scenarios\\shaders\\covenant\\military\\metals\\strip_a_blue",.51f,.235f,Pass::World},
        Case{0,"scenarios\\shaders\\covenant\\military\\metals\\cov_blue_ext",.51f,.235f,Pass::World},
        Case{0,"scenarios\\shaders\\covenant\\military\\metals\\cov_purple",.51f,.235f,Pass::World},
        Case{0,"scenarios\\shaders\\covenant\\military\\decor\\decor_strip",.53f,.29f,Pass::World},
        Case{1,"scenarios\\shaders\\solo\\spacestation\\panel_mech_tile",.53f,.29f,Pass::World},
        Case{1,"scenarios\\shaders\\solo\\spacestation\\carpet_hall",.90f,.90f,Pass::World},
        Case{2,"objects\\characters\\dervish\\shaders\\dervish_nude_body",.74f,.47f},
        Case{2,"objects\\characters\\dervish\\shaders\\dervish_nude_brand",.74f,.47f},
        Case{2,"objects\\characters\\dervish\\shaders\\dervish_nude_eyes",0,0,Pass::Optics},
        Case{2,"objects\\characters\\brute\\shaders\\tartarus_eyes",0,0,Pass::Optics},
        Case{2,"objects\\characters\\lord_hood\\shaders\\eyes_lord_hood",.18f,.105f,Pass::Model,Finish::Cornea},
        Case{2,"objects\\characters\\lord_hood\\shaders\\head_lord_hood",.74f,.47f,Pass::Model,Finish::HumanFace},
        Case{2,"objects\\characters\\lord_hood\\shaders\\fabric_lord_hood",.90f,.79f,Pass::Model,Finish::Dress},
        Case{2,"objects\\characters\\lord_hood\\shaders\\medals_lord_hood",.76f,.225f,Pass::Medal,Finish::Medal},
        Case{2,"objects\\characters\\marine\\shaders\\marine_dress",.90f,.79f,Pass::Model,Finish::Dress},
        Case{2,"objects\\characters\\miranda\\shaders\\head_miranda",.74f,.47f,Pass::Model,Finish::HumanFace},
        Case{2,"objects\\characters\\miranda\\shaders\\eyes_miranda",.18f,.105f,Pass::Model,Finish::Cornea},
        Case{2,"objects\\characters\\miranda\\shaders\\hands_miranda",.74f,.47f,Pass::Model,Finish::HumanSkin},
        Case{2,"objects\\characters\\miranda\\shaders\\body_miranda",.90f,.79f,Pass::Model,Finish::Dress},
        Case{2,"objects\\characters\\miranda\\shaders\\hair_miranda",.69f,.69f,Pass::Cutout},
        Case{2,"objects\\cinematics\\human\\medals\\shaders\\medal_velvet",.90f,.79f},
        Case{2,"objects\\cinematics\\human\\medals\\shaders\\colonial_cross",.26f,.26f,Pass::Cutout},
        Case{2,"objects\\cinematics\\news_drone\\shaders\\news_drone",.51f,.235f}};
    auto rows=nlohmann::json::array();
    for(unsigned index=0;index<paths.size();++index) {
        Cache cache(paths[index]);
        if(index==2) {
            medal_source_fixture(cache);
            cairo_window_source_fixture(cache);
        }
        for(const auto& c:cases)if(c.map==index) {
            const auto* tag=cache.query_tag({.group=tag_groups::shader,.name=c.shader,.require_address=true});
            if(!tag)throw FormatError("Missing opening shader: "+std::string(c.shader));
            auto m=cache.load_material(tag->datum);m.selected_shader_lod=0;
            if(!(c.pass==Pass::World?prepare_world_material(cache,m,false):prepare_dynamic_material(cache,m,{},true,0.f)))
                throw FormatError("Could not prepare opening shader: "+m.name);
            const auto gpu=pt::material_response(m);
            const auto flags=gpu.texture[3];
            const auto roughness=std::bit_cast<float>(gpu.detail[3]);
            if(c.pass==Pass::Optics) {
                if(m.forward_blend!=2 || m.diffuse.layers!=6 || pt::traces_material(m) ||
                   pt::glow_material(m) || (flags&pt::cinematic_pbr_flag))
                    throw FormatError("Opening eye became opaque or emissive: "+m.name);
                auto unrelated=m;unrelated.name="unrelated";
                if(!pt::glow_material(unrelated))throw FormatError("Eye exception changed unrelated illumination");
            } else {
                if(!pt::traces_material(m) || !(flags&pt::cinematic_pbr_flag) || (flags&pt::character_pbr_flag) ||
                   bool(flags&1u)!=(c.pass==Pass::Cutout || c.pass==Pass::Medal) ||
                   gpu.response[0]!=c.matte || roughness!=c.polished ||
                   (c.pass!=Pass::World && gpu.glancing_tint[3]!=float(c.finish)))
                    throw FormatError("Opening surface lost its finish or coverage: "+m.name);
                if(c.pass==Pass::Model && !pt::source_ambient_owner(m))
                    throw FormatError("Opening model lost its dynamic lighting owner: "+m.name);
                if(c.pass==Pass::World && index==0 && !(flags&pt::chamber_baked_reflection_flag))
                    throw FormatError("Chamber finish lost its baked cube response: "+m.name);
                if(m.name.starts_with("objects\\characters\\dervish\\") && !(flags&pt::arbiter_skin_flag))
                    throw FormatError("Branding sequence lost exposed skin response: "+m.name);
                if(c.pass==Pass::Cutout && m.forward_vertex==3) {
                    const auto surface=pt::qualified_surface(m);
                    if(!surface || surface->family!=pt::SurfaceFamily::TextureAlphaTest)
                        throw FormatError("Lost authored four-stage cutout: "+m.name);
                }
                auto masked=m;masked.forward_raster.alpha_test=true;
                const auto cutout=pt::material_response(masked);
                if(c.finish==Finish::HumanFace && cutout.glancing_tint[3]==float(Finish::HumanFace))
                    throw FormatError("Coverage qualified as facial gloss: "+m.name);
                if(c.pass==Pass::Medal) {
                    const auto surface=pt::qualified_surface(masked);
                    if(!surface || !pt::bump_gloss_cutout(surface->family) || cutout.detail[3]!=gpu.detail[3])
                        throw FormatError("Medal lost its independent gloss output: "+m.name);
                } else if(std::bit_cast<float>(cutout.detail[3])!=cutout.response[0])
                    throw FormatError("Opening finish sampled coverage as gloss: "+m.name);
            }
            rows.push_back({{"map",cache.name()},{"shader",m.name},{"flags",flags},
                {"roughness",gpu.response[0]},{"polished",roughness},{"finish_or_bake",gpu.glancing_tint[3]}});
        }
    }
    std::ofstream file(output);
    if(!(file<<rows.dump(2)<<'\n'))throw FormatError("Could not write opening finish report");
    std::cout<<"Verified "<<rows.size()<<" opening shader programs\n";
    return 0;
}
