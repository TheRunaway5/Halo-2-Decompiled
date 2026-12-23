#include "halo2/effect_light.hpp"
#include "halo2/effect_light_draw.hpp"
#include "halo2/world_material.hpp"
#include "halo2/resident_sphere_pass.hpp"
#include "../src/rendering/world/source_bsp_sphere_variants.hpp"
#include <cfenv>
#include <cstring>
#include "halo2/source_tag_metadata.hpp"
#include <algorithm>
#include <iostream>
#include <set>

using namespace halo2;
namespace {void check(bool b,const char* why){if(!b)throw FormatError(why);}}
namespace {
void compare_draw(const Material& full,const Material& actual) {
    const auto a=source_effect_light_draw(0,full,{});
    const auto b=source_effect_light_draw(0,actual,{});
    const auto ca=source_effect_light_raw_constants({},full);
    const auto cb=source_effect_light_raw_constants({},actual);
    check(a.program.words==b.program.words && a.program.fragment_offsets==b.program.fragment_offsets &&
        !std::memcmp(&a.constants,&b.constants,sizeof(a.constants)) &&
        !std::memcmp(&a.vertex_bank,&b.vertex_bank,sizeof(a.vertex_bank)) &&
        !std::memcmp(&ca,&cb,sizeof(ca)),"BSP sphere variant changed a completed packet");
}
void check_variants(const Cache& cache,const Material& authored,const EffectLightDefinition& definition,
    const ResidentSpherePass& initial,const std::filesystem::path& path) {
    detail::BspSphereVariants owner(authored,initial,true),multiple(authored,initial,false);
    EffectLightUniforms live{};
    for(unsigned c=0;c<live.constants.size();++c)live.constants[c]={.125f,float(c+1)/16.f,.375f,-0.f};
    const auto first=(unsigned(initial.switches[0])+1)%3;
    std::fenv_t saved;
    check(std::fegetenv(&saved)==0,"Cannot save sphere test controls");
    const int saved_error=errno;
    std::feclearexcept(FE_ALL_EXCEPT);
    std::feraiseexcept(FE_INVALID);
    errno=ERANGE;
    bool active=false;
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    active=!std::getenv("HALO2_REFERENCE_BSP_SPHERE_VARIANTS") &&
        !std::getenv("HALO2_REFERENCE_WORLD_MATERIAL_LOOKUPS") && !std::getenv("HALO2_REFERENCE_SPHERE_PASSES");
#endif
    bool prepared[3]{};
    for(auto shift:{first,(first+1)%3,first}) {
        live.color_shift=shift;
        // Successful full binds own the original list and descriptors.
        // Projected packets retain only the current raw draw inputs.
        const auto full=owner.complete(cache,definition,live,false);
        check(!full.layers.empty(),"Observed sphere skipped the original list");
        check(!multiple.complete(cache,definition,live,true).layers.empty(),"Non-single sphere reused a permutation");
        const auto cold=owner.complete(cache,definition,live,true);
        if(!prepared[shift])check(!cold.layers.empty(),"BSP sphere skipped a cold material bind");
        prepared[shift]=true;
        compare_draw(full,cold);
        live.constants[1][0]=-.25f;
        live.constants[6][2]=.625f;
        const auto expected=initial.complete(cache,authored,definition,live);
        const int error=errno,flags=std::fetestexcept(FE_ALL_EXCEPT);
        std::uint64_t reuses{};
        const auto hot=owner.complete(cache,definition,live,true,&reuses);
        check(error==errno && flags==std::fetestexcept(FE_ALL_EXCEPT),"BSP sphere changed FP flags or errno");
        check(hot.layers.empty()==active && reuses==unsigned(active),"BSP sphere did not honor its owner/reference state");
        compare_draw(expected,hot);
        errno=EDOM;
        check(!owner.complete(cache,definition,live,true).layers.empty(),"BSP sphere ignored errno");
        errno=error;
        std::feclearexcept(FE_ALL_EXCEPT);
        check(!owner.complete(cache,definition,live,true).layers.empty(),"BSP sphere ignored cleared sticky flags");
        std::feraiseexcept(flags);
        const auto mode=std::fegetround();
        check(std::fesetround(FE_DOWNWARD)==0,"Cannot set alternate rounding");
        check(!owner.complete(cache,definition,live,true).layers.empty(),"BSP sphere ignored rounding controls");
        check(std::fesetround(mode)==0,"Cannot restore sphere rounding");
    }
    auto malformed=definition;
    malformed.bytes[4]=std::byte{3};
    for(auto invalid:{first,3u,~0u}) {
        live.color_shift=invalid;
        const auto& light=invalid==first?malformed:definition;
        std::string reason;
        try {(void)initial.complete(cache,authored,light,live);}catch(const FormatError& error){reason=error.what();}
        check(!reason.empty(),"Invalid reference sphere was unexpectedly admitted");
        bool rejected=false;
        try {(void)owner.complete(cache,light,live,true);}catch(const FormatError& error){rejected=reason==error.what();}
        check(rejected,"BSP sphere hid or reordered the reference error");
    }
    live.color_shift=first;
    compare_draw(initial.complete(cache,authored,definition,live),owner.complete(cache,definition,live,true));
    auto broken=authored;
    broken.passes.at(initial.selected).textures.push_back({0,0,4,0});
    detail::BspSphereVariants unavailable(broken,initial,true);
    for(unsigned attempt=0;attempt<2;++attempt) {
        bool retried=false;
        try {(void)unavailable.complete(cache,definition,live,true);}
        catch(const FormatError& error){retried=std::string_view(error.what())=="world texture stage outside NV2A slots";}
        check(retried,"BSP sphere cached a failed image bind");
    }
    // Reconstruct a cache in place. Even identical map, shader and address
    // cannot confer ownership of an earlier generation's specialization.
    std::optional<Cache> replacement(std::in_place,path,path.parent_path());
    detail::BspSphereVariants local(authored,initial,true);
    std::feraiseexcept(FE_INVALID);errno=ERANGE;
    const auto full=local.complete(*replacement,definition,live,true);
    std::uint64_t reuses{};
    compare_draw(full,local.complete(*replacement,definition,live,true,&reuses));
    check(reuses==unsigned(active),"Prepared cache did not reuse its completed sphere");
    const auto before=replacement->shader_function_tables();
    replacement.emplace(path,path.parent_path());
    check(before!=replacement->shader_function_tables(),"Prepared test cache did not change generation");
    std::feraiseexcept(FE_INVALID);errno=ERANGE;
    const auto after=local.complete(*replacement,definition,live,true,&reuses);
    check(!after.layers.empty() && reuses==unsigned(active),"BSP sphere crossed cache generation");
    compare_draw(full,after);
    check(std::fesetenv(&saved)==0,"Cannot restore test controls");
    errno=saved_error;
    std::cout<<"BSP sphere variants checked with cache replacement, active="<<active<<'\n';
}
}
int main(int argc,char** argv)try {
    if(argc!=2 || !std::filesystem::is_regular_file(argv[1]))return 77;
    Cache cache(argv[1],std::filesystem::path(argv[1]).parent_path());
    check(cache.is_mcc(),"Supply the prepared MCC gameplay map");
    const auto light=[&](std::string_view name) {
        const auto at=std::ranges::find_if(cache.tags(),[&](const auto& t){return t.group=="ligh" && t.name==name;});
        check(at!=cache.tags().end(),"Authored light absent from the admitted map");
        return load_effect_light(cache,at->datum);
    };
    const auto control=light("effects\\objects\\weapons\\grenade\\frag_grenade\\grenade_frag_explosion");
    const std::array actual{
        light("effects\\generic_lights\\overcharge_fp"),
        light("objects\\weapons\\pistol\\plasma_pistol\\plasma_pistol_muzzle")};
    for(const auto& definition:actual)
        check((definition.flags&0x20u) && Bytes(definition.bytes).u16(4)==0,
            "The real first-person regression definitions ceased to be spheres");
    const auto metadata=cache.load_source_bsp_metadata(0);
    const Bytes root(metadata.bytes_at(metadata.source_address(),metadata.size()));
    const auto count=root.u32(16+0xa4),address=root.u32(16+0xa8);
    const Bytes materials(metadata.bytes_at(address,std::size_t(count)*32));
    std::set<std::uint32_t> seen;
    for(unsigned n=0;n<count;++n) {
        const auto shader=materials.u32(n*32+12);
        if(shader==0xffffffffu || !seen.insert(shader).second)continue;
        auto authored=cache.load_material(shader);
        for(unsigned lod=0;lod<authored.lods.size();++lod) {
            authored.selected_shader_lod=lod;
            EffectLightUniforms uniforms{};uniforms.constants[6]={.5f,.25f,.125f,0};
            // First establish that this actual receiver supports the existing
            // ordinary sphere path. Unsupported receivers cannot hide an FP
            // failure or create an expected light/driver admission result.
            try {
                if(prepare_effect_light_diffuse_material(cache,authored,control,uniforms).empty())continue;
            }catch(const FormatError&){continue;}
            unsigned passes{};
            for(const auto& definition:actual)for(unsigned shift=0;shift<3;++shift) {
                uniforms.color_shift=shift;
                std::vector<ResidentSpherePass> resident;
                const auto completed=preload_sphere_passes(cache,authored,definition,uniforms,resident);
                check(!completed.empty(),"Actual first-person sphere lost its supported receiver");
                check(completed.size()==resident.size(),"Lost resident sphere pass");
                if(!passes && !shift && resident.size()==1)
                    check_variants(cache,authored,definition,resident.front(),argv[1]);
                for(auto offset:{4,0x8e}) {
                    auto malformed=definition;malformed.bytes[offset]=std::byte{3};
                    bool rejected=false;
                    try {(void)resident.front().complete(cache,authored,malformed,uniforms);}
                    catch(const FormatError&){rejected=true;}
                    check(rejected,"Resident pass accepted an unsupported light shape");
                }
                auto foreign=authored;foreign.selected_shader_lod=unsigned(foreign.lods.size());
                bool rejected=false;
                try {(void)resident.front().complete(cache,foreign,definition,uniforms);}
                catch(const FormatError&){rejected=true;}
                check(rejected,"Resident pass accepted a foreign shader LOD");
                auto changed=uniforms;
                for(unsigned c=0;c<changed.constants.size();++c)
                    changed.constants[c]={.125f,float(c+1)/16.f,.375f,-0.f};
                for(auto color:{shift,(shift+1)%3}) {
                    changed.color_shift=color;
                    const auto expected=prepare_effect_light_diffuse_material(cache,authored,definition,changed);
                    check(expected.size()==resident.size(),"Sphere permutation changed pass count");
                    for(unsigned p=0;p<resident.size();++p) {
                        const auto material=resident[p].complete(cache,authored,definition,changed);
                        const auto a=source_effect_light_draw(p,expected[p],{});
                        const auto b=source_effect_light_draw(p,material,{});
                        check(a.program.words==b.program.words && a.program.fragment_offsets==b.program.fragment_offsets &&
                            !std::memcmp(&a.constants,&b.constants,sizeof(a.constants)) &&
                            !std::memcmp(&a.vertex_bank,&b.vertex_bank,sizeof(a.vertex_bank)),
                            "Resident sphere packet diverged from the full material");
                    }
                }
                for(const auto& pass:completed) {
                    // Whole31150:311FD/31200 sets feature bit0 for a sphere.
                    // Whole30D80:30D85 returns implementation1 before it ever
                    // reads the first-person definition flag at30D97.
                    check(pass.passes.at(pass.forward_pass_index).implementation==1,
                        "First-person sphere selected a projected implementation");
                    (void)source_effect_light_draw(0,pass,{});++passes;
                }
            }
            check(passes>=6,"First-person sphere regression covered no real passes");
            std::cout<<"Actual prepared MCC first-person sphere material: shader="<<shader
                <<" LOD="<<lod<<" passes="<<passes<<"; source31150/30D80 implementation1\n";
            return 0;
        }
    }
    throw FormatError("No supported actual sphere receiver was tested");
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
