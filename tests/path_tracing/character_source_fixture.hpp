#pragma once
#include "halo2/path_tracing/material_surface.hpp"

namespace {
// Compare the authored clamped texture pass with the same RGBA expression
// used for secondary hits. Signed samples exercise the native input clamps.
float character_combiner_error(const Material& m,std::mt19937& random) {
    std::uniform_real_distribution<float> sample(-.25f,1.f);
    float error{};
    for(unsigned n=0;n<512;++n) {
        auto words=m.forward_program.words;
        words[43]=random();
        std::array<ShaderVector,4> textures;
        for(auto& t:textures)for(auto& c:t)c=sample(random);
        const auto native=halo2_test::scalar_combiners(words,textures);
        constexpr auto family=pt::SurfaceFamily::TextureDetail;
        const auto traced=pt::surface_color(family,pt::surface_constants(words,family),textures);
        for(unsigned c=0;c<4;++c)error=std::max(error,std::abs(native[c]-traced[c]));
    }
    return error;
}

void check_character_alias(const Material& m,const Material& reflection) {
    std::array<Vertex,3> triangle{};
    triangle[1].position={1,0,0};triangle[2].position={0,1,0};
    const auto roots=std::span(&m,1);
    auto scene=pt::build_scene(triangle,roots);
    WorldMaterialUniform primary{},env{};
    primary.program=m.forward_program.words;primary.forward_transforms=m.forward_transforms;
    // Exercise both the tangent and combined paths with new owner strengths.
    env.program=reflection.forward_program.words;
    env.diffuse=reflection.forward_diffuse;env.specular=reflection.forward_specular;
    env.diffuse[3]=4.f/255.f;env.specular[3]=5.f/255.f;
    env.program[17]=(env.program[17]&0xffffffu)|(4u<<24);
    env.program[25]=(env.program[25]&0xffffffu)|(5u<<24);
    const std::array inputs{pt::MaterialAliasInput{{1,0,0},&primary,&env,&reflection}};
    const auto aliases=pt::refresh_material_aliases(scene,roots,inputs);
    if(aliases.size()!=1)throw FormatError("Missing character alias: "+m.name);
    const auto& owner=scene.materials.at(aliases.front().material);
    const auto& root=scene.materials.front();
    if(!(owner.texture[3]&pt::character_pbr_flag) || owner.detail!=root.detail ||
       owner.response[0]!=root.response[0] || owner.response[1]!=4.f/255.f ||
       owner.response[2]!=5.f/255.f || owner.glancing_tint!=root.glancing_tint ||
       !std::equal(owner.base.begin(),owner.base.begin()+3,root.base.begin()))
        throw FormatError("Character alias lost its finish or live reflection constants: "+m.name);
}

// The 05a held and first-person models share a shell and luminous inlays.
// The latter adds two metals. Exercise the distant card and overlays too.
void check_brute_plasma(const Cache& cache,bool enabled,nlohmann::json& rows) {
    using Finish=pt::CharacterFinish;
    struct Case {const char* leaf;Finish finish;unsigned lods;};
    constexpr std::array cases{
        Case{"main",Finish::RedShell,3},Case{"luminous",Finish::Luminous,3},
        Case{"dull",Finish::DullMetal,3},Case{"amber",Finish::AmberMetal,3},
        Case{"lod",Finish::RedShell,2},Case{"current",Finish::None,1},Case{"gauge",Finish::None,1}};
    for(const auto& [leaf,finish,lods]:cases) {
        const auto name=std::string("objects\\weapons\\rifle\\brute_plasma_rifle\\shaders\\plasma_rifle_")+leaf;
        const auto* tag=cache.query_tag({.group=TagGroup::from_string("shad"),.name=name,.require_address=true});
        if(!tag)throw FormatError("Missing Brute plasma shader: "+name);
        const auto original=cache.load_material(tag->datum);
        if(original.lods.size()!=lods || pt::character_finish(name)!=(enabled?finish:Finish::None))
            throw FormatError("Unexpected Brute plasma finish or LOD count: "+name);
        const auto profile=pt::character_response(finish);
        auto passes=nlohmann::json::array();
        for(bool fixed:{false,true})for(unsigned lod=0;lod<lods;++lod) {
            auto m=original;m.selected_shader_lod=lod;
            const auto require=[&](bool ok,const char* message) {
                if(!ok)throw FormatError(std::string(message)+": "+name+" LOD "+std::to_string(lod)+(fixed?" fixed":" dynamic"));
            };
            require(fixed?prepare_default_object_material(cache,m,0.f):prepare_dynamic_material(cache,m,{},true,0.f),
                "Brute plasma pass did not prepare");
            const auto gpu=pt::material_response(m);
            const auto flags=gpu.texture[3];
            const bool pbr=flags&pt::character_pbr_flag;
            const bool local=flags&pt::nearby_scene_reflection_flag;
            if(finish==Finish::None) {
                const bool current=std::string_view(leaf)=="current";
                require(!pbr && !local && !pt::traces_material(m) && m.forward_blend==(current?3:1) &&
                    pt::glow_material(m)==current,"Plasma overlay lost its native blend or glow");
                continue;
            }
            const bool split=lod==0 && std::string_view(leaf)!="lod";
            const auto* reflection=pt::reflection_pass(m);
            require(pbr==(enabled && (split || !fixed)) && local==(enabled && !fixed && finish!=Finish::Luminous) &&
                !(flags&pt::visor_scene_reflection_flag),"Wrong Brute plasma reflection routing");
            require(bool(reflection)==!fixed && bool(pt::find_environment_maps(std::span(&m,1)).front())==!fixed &&
                bool(pt::source_ambient_owner(m))==(split && !fixed),"Lost authored cube or relief");
            passes.push_back({{"fixed",fixed},{"lod",lod},{"pbr",pbr},{"local",local},
                {"roughness",gpu.response[0]},{"facing",gpu.response[1]},{"glancing",gpu.response[2]}});
            if(!pbr)continue;
            const auto mask=split?pt::destination_alpha_flag:pt::environment_mask_flag;
            require((flags&(pt::destination_alpha_flag|pt::environment_mask_flag))==(fixed?0u:mask) &&
                gpu.response[0]==profile.matte.roughness && std::bit_cast<float>(gpu.detail[3])==profile.polished &&
                profile.polished>0 && profile.polished<profile.matte.roughness,"Lost plasma gloss mask or GGX endpoints");
            auto other=m;other.name="unrelated";
            const auto legacy=pt::material_response(other);
            require(!(legacy.texture[3]&pt::character_pbr_flag) && legacy.base==gpu.base &&
                legacy.glancing_tint==gpu.glancing_tint && legacy.emission==gpu.emission &&
                reflection_finish_matches(legacy,gpu,profile.matte),"Plasma source tint, emission or angular balance changed");
            if(split && reflection)check_character_alias(m,*reflection);
            m.forward_raster.alpha_test=true;
            require(!(pt::material_response(m).texture[3]&pt::character_pbr_flag),"Coverage became plasma gloss");
            m.forward_raster.alpha_test=false;m.forward_program.words[38]^=1u;
            require(!(pt::material_response(m).texture[3]&pt::character_pbr_flag),"Altered plasma program retained gloss");
        }
        rows.push_back({{"shader",name},{"map",cache.name()},{"forward",finish==Finish::None},{"passes",passes}});
    }
}

nlohmann::json prop_source_fixture(const Cache& gasgiant,const Cache& delta,bool enabled) {
    using Finish=pt::CharacterFinish;
    struct Case {const Cache& cache;const char* shader;Finish finish;};
    const std::array cases{
        Case{delta,"objects\\weapons\\rifle\\battle_rifle\\shaders\\battle_rifle_metal",Finish::DarkMetal},
        Case{delta,"objects\\weapons\\rifle\\battle_rifle\\shaders\\battle_rifle_lens",Finish::Glass},
        Case{gasgiant,"objects\\weapons\\rifle\\plasma_rifle\\shaders\\plasma_rifle_main",Finish::Iridescent},
        Case{gasgiant,"objects\\weapons\\rifle\\plasma_rifle\\shaders\\plasma_rifle_luminous",Finish::Luminous}};
    auto rows=nlohmann::json::array();
    for(const auto& [cache,name,finish]:cases) {
        const auto tag=std::ranges::find_if(cache.tags(),[&](const auto& t) {
            return t.group=="shad" && t.address && t.name==name;
        });
        if(tag==cache.tags().end())throw FormatError("Missing prop material: "+std::string(name));
        auto m=cache.load_material(tag->datum);m.selected_shader_lod=0;
        if(!prepare_dynamic_material(cache,m,{},true,0.f))throw FormatError("Unprepared prop: "+m.name);
        const auto gpu=pt::material_response(m);
        const auto* reflection=pt::reflection_pass(m);
        const auto profile=pt::character_response(finish);
        const bool local=finish==Finish::Glass || finish==Finish::Iridescent;
        if(pt::character_finish(name)!=(enabled?finish:Finish::None) ||
           bool(gpu.texture[3]&pt::character_pbr_flag)!=enabled ||
           bool(gpu.texture[3]&pt::nearby_scene_reflection_flag)!=(enabled && local) ||
           bool(reflection)!=(finish!=Finish::DarkMetal) || !pt::source_ambient_owner(m) ||
           (gpu.texture[3]&pt::visor_scene_reflection_flag))
            throw FormatError("Prop lost its source bump, cube or reflection policy: "+m.name);
        if(enabled) {
            if(gpu.response[0]!=profile.matte.roughness || std::bit_cast<float>(gpu.detail[3])!=profile.polished ||
               gpu.response[1]<=0.f || gpu.response[2]<=0.f)
                throw FormatError("Prop lost its GGX finish: "+m.name);
            auto cutout=m;cutout.forward_raster.alpha_test=true;
            if(pt::material_response(cutout).texture[3]&pt::character_pbr_flag)
                throw FormatError("Prop cutout coverage treated as gloss: "+m.name);
            if(reflection)check_character_alias(m,*reflection);
        }
        rows.push_back({{"shader",name},{"map",cache.name()},{"roughness",gpu.response[0]},
            {"facing",gpu.response[1]},{"glancing",gpu.response[2]}});
    }
    check_brute_plasma(delta,enabled,rows);
    return rows;
}

nlohmann::json arbiter_face_fixture(const Cache& cache,bool enabled) {
    const auto load=[&](const char* leaf) {
        const auto name=std::string("objects\\characters\\dervish\\shaders\\")+leaf;
        const auto tag=std::ranges::find_if(cache.tags(),[&](const auto& t) {
            return t.group=="shad" && t.address && t.name==name;
        });
        if(tag==cache.tags().end())throw FormatError("Missing Arbiter shader: "+name);
        return cache.load_material(tag->datum);
    };
    const auto prepare=[&](Material& m,bool fixed) {
        if(!(fixed?prepare_default_object_material(cache,m,0.f):prepare_dynamic_material(cache,m,{},true,0.f)))
            throw FormatError("Could not prepare "+m.name);
    };
    const auto eyes=load("dervish_eyes"),teeth=load("dervish_teeth");
    if(eyes.lods.size()!=1 || teeth.lods.size()!=2)throw FormatError("Unexpected Arbiter face LODs");
    constexpr auto family=pt::SurfaceFamily::TextureAlphaTest;
    std::mt19937 random(0x04a);
    std::uniform_real_distribution<float> sample(-.25f,1.f);
    float error{};
    unsigned cases{},covered{};
    for(bool fixed:{false,true}) {
        auto eye=eyes;eye.selected_shader_lod=0;prepare(eye,fixed);
        if(eye.forward_blend!=2 || eye.forward_raster.alpha_test || eye.diffuse.layers!=6 ||
           eye.auxiliary.width!=512 || eye.auxiliary.height!=512 || pt::traces_material(eye) ||
           pt::glow_material(eye)==enabled)
            throw FormatError("Arbiter eye lost transparent optics or became an emitter");
        auto other=eye;other.name="unrelated";
        if(!pt::glow_material(other))throw FormatError("Eye exception escaped the original shader");
        for(unsigned lod=0;lod<teeth.lods.size();++lod) {
            auto m=teeth;m.selected_shader_lod=lod;prepare(m,fixed);
            const auto source=pt::qualified_surface(m);
            if(bool(source)!=enabled)throw FormatError("Wrong tooth coverage policy");
            if(!enabled)continue;
            if(source->family!=family || source->stages!=15 || m.bump.width!=64 || m.bump.height!=32 ||
               m.forward_raster.alpha_function!=0x201 || m.forward_raster.alpha_reference!=255 ||
               (pt::material_response(m).texture[3]&pt::character_pbr_flag))
                throw FormatError("Teeth lost original cutout or treated coverage as gloss");
            auto bad=m;bad.forward_program.words[1]^=1u;
            if(pt::qualified_surface(bad))throw FormatError("Accepted an altered tooth alpha mux");
            const auto& words=m.forward_program.words;
            for(unsigned n=0;n<512;++n) {
                std::array<ShaderVector,4> textures;
                for(auto& stage:textures)for(float& c:stage)c=sample(random);
                const auto native=halo2_test::scalar_combiners(words,textures);
                const auto actual=pt::surface_color(family,pt::surface_constants(words,family),textures);
                for(unsigned c=0;c<4;++c)error=std::max(error,std::abs(native[c]-actual[c]));
                ++cases;
            }
            // Cast through one triangle spanning the complete mask. Compare
            // every texel against the original T2 bytes and the live alias.
            std::array<Vertex,3> triangle{};
            triangle[1].position={2,0,0};triangle[1].uv={2,0};
            triangle[2].position={0,2,0};triangle[2].uv={0,2};
            const auto roots=std::span(&m,1);
            auto scene=pt::build_scene(triangle,roots);
            WorldMaterialUniform bank{};bank.program=words;bank.forward_transforms=m.forward_transforms;
            const std::array inputs{pt::MaterialAliasInput{{1,0,0},&bank}};
            const auto aliases=pt::refresh_material_aliases(scene,roots,inputs);
            if(aliases.size()!=1 || m.bump.format!=11 || m.bump.pixels.size()<64*32*4)
                throw FormatError("Arbiter tooth mask unavailable");
            covered=0;
            const Bytes pixels(m.bump.pixels);
            for(unsigned y=0;y<32;++y)for(unsigned x=0;x<64;++x) {
                const Vec2 uv{(x+.5f)/64,(y+.5f)/32};
                const bool solid=(pixels.u32(4*(64*y+x))>>24)>=128;
                const auto root=pt::material_surface(scene,0,uv);
                const auto live=pt::material_surface(scene,aliases.front().material,uv);
                pt::Hit hit;
                if(!root || root!=live || ((*root)[3]<1.f)!=solid ||
                   pt::intersect(scene,{uv.x,uv.y,1},{0,0,-1},2,hit)!=solid)
                    throw FormatError("Arbiter tooth atlas, alias or ray disagrees with original cutout");
                covered+=solid;
            }
            if(covered!=839)throw FormatError("Arbiter tooth silhouette changed");
        }
    }
    if(error>=2.e-6f)throw FormatError("Tooth shader differs from native combiner");
    return {{"eyes_forward",true},{"eyes_excluded_from_glow",enabled},{"teeth_covered_texels",covered},
        {"teeth_scalar_cases",cases},{"teeth_max_error",error}};
}

nlohmann::json character_source_fixture(const Cache& gasgiant,const Cache& cairo,bool enabled) {
    using Finish=pt::CharacterFinish;
    using Family=pt::SurfaceFamily;
    struct Case {const char* shader;Finish finish;Family family=Family::TextureDetail;};
    constexpr std::array cases{
        Case{"objects\\characters\\masterchief\\shaders\\masterchief",Finish::Paint,Family::TextureFourChangeColor},
        Case{"objects\\characters\\masterchief\\fp\\shaders\\fp_arms",Finish::Paint,Family::TextureTwoChangeColor},
        Case{"objects\\characters\\masterchief\\shaders\\masterchief_visor",Finish::Visor},
        Case{"objects\\characters\\dervish\\shaders\\dervish_armor",Finish::Plate},
        Case{"objects\\characters\\dervish\\shaders\\dervish_helmet",Finish::Plate},
        Case{"objects\\characters\\dervish\\shaders\\dervish_cloth",Finish::Cloth},
        Case{"objects\\characters\\dervish\\shaders\\dervish_flesh",Finish::Flesh},
        Case{"objects\\characters\\dervish\\fp\\shaders\\fp_dervish_armor",Finish::Plate},
        Case{"objects\\characters\\dervish\\fp\\shaders\\fp_dervish_cloth",Finish::Cloth}};
    std::mt19937 random(0x1415u);
    auto rows=nlohmann::json::array();
    unsigned scalar_cases{},aliases{};
    float error{};
    for(const auto& [name,finish,family]:cases) {
        const auto& cache=family==Family::TextureTwoChangeColor?cairo:gasgiant;
        const auto tag=std::ranges::find_if(cache.tags(),[&](const auto& t) {
            return t.group=="shad" && t.address && t.name==name;
        });
        if(tag==cache.tags().end())throw FormatError("Missing character shader: "+std::string(name));
        const auto authored=cache.load_material(tag->datum);
        const auto profile=pt::character_response(finish);
        const bool paint=finish==Finish::Paint,visor=finish==Finish::Visor;
        const bool arbiter=!paint && !visor;
        if(pt::character_finish(name)!=(enabled?finish:Finish::None) || authored.lods.size()<3)
            throw FormatError("Wrong character finish or missing LODs: "+authored.name);
        for(unsigned lod=0;lod<authored.lods.size();++lod)for(bool fixed:{false,true}) {
            auto m=authored;m.selected_shader_lod=lod;
            const auto require=[&](bool ok,const char* message) {
                if(!ok)throw FormatError(std::string(message)+": "+m.name+" LOD "+std::to_string(lod)+(fixed?" fixed":" dynamic"));
            };
            require(fixed?prepare_default_object_material(cache,m,0.f):prepare_dynamic_material(cache,m,{},true,0.f),
                "Character pass did not prepare");
            const auto surface=pt::qualified_surface(m);
            const auto* reflection=pt::reflection_pass(m);
            const auto gpu=pt::material_response(m);
            const auto flags=gpu.texture[3];
            const auto expected=enabled && (flags&pt::character_pbr_flag)?
                (finish==Finish::Plate?pt::arbiter_plate_flag:finish==Finish::Flesh?pt::arbiter_skin_flag:0u):0u;
            require((flags&(pt::arbiter_plate_flag|pt::arbiter_skin_flag))==expected,"Wrong alloy or skin response");
            if(!enabled) {
                require(!(flags&pt::character_pbr_flag),"Disabled finish reached the ray material");
                if(arbiter)require(!surface && !(flags&pt::nearby_scene_reflection_flag),
                    "Disabled Arbiter finish retained its clamped program or scene reflections");
                if(paint)require(!(flags&pt::nearby_scene_reflection_flag),"Disabled paint kept scene reflections");
                continue;
            }
            // Chief's distant change-color program lacks a qualified gloss
            // channel. The other distant dynamic programs combine T0 + cube.
            const bool split=lod==0 || (paint && lod==1);
            const bool active=split || (!fixed && !paint);
            const bool reflected=fixed?paint && !lod:active;
            require(bool(flags&pt::character_pbr_flag)==active && bool(reflection)==reflected &&
                bool(pt::find_environment_maps(std::span(&m,1)).front())==reflected,"Wrong finish or cube admission");
            require(bool(flags&pt::nearby_scene_reflection_flag)==(reflected && (paint || visor || finish==Finish::Plate)) &&
                bool(flags&pt::visor_scene_reflection_flag)==(reflected && visor),"Wrong local reflection policy");
            if(!active)continue;
            require(gpu.detail[2]==(paint?pt::undersuit_response():0u),"Wrong undersuit profile");
            require(gpu.response[0]==profile.matte.roughness && std::bit_cast<float>(gpu.detail[3])==profile.polished &&
                profile.polished>0 && profile.polished<profile.matte.roughness,"Wrong GGX roughness endpoints");
            auto changed=m;changed.forward_program.words[38]^=1u;
            require(!(pt::material_response(changed).texture[3]&pt::character_pbr_flag),"Altered controls retained gloss");
            if(!split) {
                require(!surface && reflection==&m && !pt::reflection_pass(changed),"Unqualified combined cube");
                continue;
            }
            require(surface && surface->family==family && (fixed?gpu.color_guide[0]==pt::source_default_ambient_kind:
                pt::source_ambient_owner(m) && (flags&pt::source_ambient_flag)),"Lost texture family or ambient");
            changed=m;changed.forward_raster.alpha_test=true;
            require(!(pt::material_response(changed).texture[3]&pt::character_pbr_flag),"Coverage treated as gloss");
            if(arbiter) {
                require((flags&6u)==6u && surface->stages==3u,"Lost clamped T0 or detail T1");
                changed=m;changed.texture_states[0].address_u=1;
                require(!pt::qualified_surface(changed),"Accepted unclamped Arbiter base");
                changed=m;changed.name="objects\\characters\\elite\\shaders\\helmet";
                require(!pt::qualified_surface(changed),"Clamped pass escaped shader scope");
                error=std::max(error,character_combiner_error(m,random));scalar_cases+=512;
            }
            if(!fixed && !lod) {check_character_alias(m,*reflection);++aliases;}
        }
        rows.push_back({{"shader",name},{"map",cache.name()},{"lods",authored.lods.size()}});
        if(enabled) {
            rows.back()["matte"]=profile.matte.roughness;
            rows.back()["polished"]=profile.polished;
        }
    }
    if(error>=2.e-6f)throw FormatError("Arbiter detail or gloss differs from the native RGBA combiner");
    return {{"passed",true},{"enabled",enabled},{"materials",rows},{"aliases",aliases},
        {"arbiter_face",arbiter_face_fixture(gasgiant,enabled)},
        {"scalar_cases",scalar_cases},{"max_error",error}};
}
}
