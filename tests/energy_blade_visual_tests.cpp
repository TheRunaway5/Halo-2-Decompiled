#include "halo2/content.hpp"
#include "halo2/fp_registration.hpp"
#include "halo2/model.hpp"
#include "halo2/model_markers.hpp"
#include "halo2/muzzle_effects.hpp"
#include "halo2/object_lighting.hpp"
#include "halo2/simulation.hpp"
#include "halo2/source_effect_location_admission.hpp"
#include "halo2/source_weapon_material_input.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <map>
#include <set>

using namespace halo2;
namespace {
void check(bool value,const char *why) {if(!value)throw FormatError(why);}
void check_rotated_pose() {
    const auto camera=camera_transform({2,4,1},{0,1,0},{0,0,1});
    Transform completed,shown;
    completed.position={1,0,0};
    shown.position={0,2,0};
    shown.basis={{{0,1,0},{-1,0,0},{0,0,1}}};
    const std::array poses{FirstPersonParticlePose::sample(1,2,camera,
        compose_transform(camera,completed),compose_transform(camera,shown))};
    ParticleRenderState state;
    state.emitters.push_back({{{1,0,0},{0,1,0},{0,0,1}},{2,0,1},{}});
    ParticleSystemRenderDefinition def;
    def.coordinates=1;
    present_first_person_emitters(state,def,1,2,poses); // world view
    state.first_person=true;
    def.coordinates=0;
    present_first_person_emitters(state,def,1,2,poses); // detached trajectory
    const auto &e=state.emitters.front();
    check(e.position.x==2 && e.position.y==0 && e.rotation.forward.x==1,"Moved a world-space emitter");
    def.coordinates=1;
    present_first_person_emitters(state,def,1,2,poses);
    check(e.position.x==0 && e.position.y==3 && e.position.z==1 &&
          e.rotation.forward.y==1 && e.rotation.left.x==-1 && e.rotation.up.z==1,
          "Sword emitter did not rotate around its sampled node");
}
struct BladePass {
    std::array<std::uint32_t,60> words;
    ShaderConstants constants;
    std::array<ShaderVector,8> transforms;
    bool operator==(const BladePass &)const=default;
};
std::vector<BladePass> blade_passes(const Cache &cache) {
    const auto names=SourceWeaponMaterialNames::from_cache(cache);
    std::vector<BladePass> result;
    for(const auto *edge:{"top","bottom"}) {
        const auto name=std::string("objects\\weapons\\melee\\energy_blade\\shaders\\energy_blade_")+edge;
        const auto *tag=cache.query_tag({.group=tag_groups::shader,.name=name});
        check(tag,"Missing blade shader");
        auto material=cache.load_material(tag->datum);
        check(prepare_dynamic_material(cache,material,{},true) && material.forward_blend==3 &&
              material.animation.overlays.size()==24 &&
              names.builtin(material.animation.overlays.back().range)==0x09000568u,
              "Blade lost its additive pass or turned_on animation");
        // Exercise the same retained bank through off, on and depletion.
        for(unsigned t:{0,15,19,20,21,24,54,119,120}) {
            const SourceWeaponShaderState state{13,t<21?0u:0x20u,t==120?1.f:0.f};
            const auto input=[&](std::uint32_t id) {
                const auto value=source_weapon_material_input(id,state,{},{},{},
                    *cache.shader_function_tables(),float(t)*tick_seconds,{},names);
                return value?value->value:0.f;
            };
            animate_forward_material(material,double(t)/30,input);
            check(material.forward_program.words[43]==(t>=21 && t<120?0xff000000u:0u),
                  "Blade combiner disagrees with the live weapon");
            result.push_back({material.forward_program.words,material.program_constants,material.forward_transforms});
        }
    }
    return result;
}
struct Sample {
    unsigned tick;
    bool ignition;
    std::array<ShaderVector,16> attributes;
    std::shared_ptr<const ParticleMaterial> material;
};
void compare_material(const ParticleMaterial &a,const ParticleMaterial &b) {
    check(a.vertex.classification==b.vertex.classification && a.vertex.program==b.vertex.program &&
          a.pass.program.words==b.pass.program.words && a.pass.constants==b.pass.constants,
          "Different imported sword particle shader");
    check(a.sampler_writes==b.sampler_writes && a.pass.texture_states==b.pass.texture_states,
          "Different imported sword particle sampler");
    for(unsigned i=0;i<a.textures.size();++i) {
        const auto &x=a.textures[i],&y=b.textures[i];
        check(bool(x)==bool(y),"Different imported sword texture bindings");
        if(!x)continue;
        check(x->width==y->width && x->height==y->height && x->format==y->format &&
              x->layers==y->layers && x->depth==y->depth && x->pixels==y->pixels &&
              std::ranges::equal(x->mips,y->mips,[](const TextureMip &u,const TextureMip &v){
                  return u.width==v.width && u.height==v.height && u.depth==v.depth &&
                         u.offset==v.offset && u.size==v.size;
              }),"Different imported sword particle texture or mip chain");
    }
}
std::vector<Sample> pickup(const Cache &cache,unsigned representation) {
    const auto content=cache.load_content(0,true);
    const auto found=std::find_if(content.weapons.begin(),content.weapons.end(),
        [](const auto &entry){return entry.second.name.ends_with("\\energy_blade");});
    check(found!=content.weapons.end(),"Missing Lockout sword");
    const auto &weapon=found->second;
    const auto tag=cache.load_source_tag_metadata(weapon.datum);
    const Bytes root(tag.bytes_at(tag.source_address(),0x9c));
    check(root.u32(0x94)>0,"Missing sword attachment bank");
    check(weapon.inventory_flags&(1u<<24),"Wrong sword inventory flag");
    const Bytes attachment(tag.bytes_at(root.u32(0x98),0x18));
    const auto glow=attachment.u32(4),alias=attachment.u32(8),ready=weapon.ready_effect;
    check(cache.string_id(alias)=="glow_1","Missing sword attachment marker");
    const auto names=SourceWeaponMaterialNames::from_cache(cache);
    check(names.attachment_scale(attachment.u32(16),false)==0x09000568u &&
          names.attachment_scale(attachment.u32(20),false)==0u &&
          !names.attachment_scale(0xffffffffu,false),"Attachment lost cache-local turned_on or slot default");
    const auto replace=cache.is_mcc()?0x0700055au:0x0700054eu;
    check(cache.string_id(replace)=="replace" &&
        source_effect_attachment_marker_tu15(replace,alias,cache.is_mcc())==alias,"Reserved attachment replacement lost");
    const auto model_id=cache.load_first_person_binding(weapon.datum,representation).weapon_model;
    const auto model=cache.load_model(model_id,false);
    const auto nodes=pose_model_nodes_world(model,Transform{},nullptr,0);
    const auto metadata=cache.load_source_tag_metadata(model_id);
    NativeMuzzleEffects effects(cache,0x12345678u);
    check(!effects.attachment_requires_gameplay(glow),"Blade glow acquired gameplay parts");
    std::map<std::uint32_t,std::vector<Transform>> markers;
    std::map<std::string,unsigned> counts;
    for(auto effect:{ready,glow})for(auto name:effects.marker_names(effect)) {
        const auto bank=source_model_markers(metadata,name);
        for(const auto &marker:pose_model_markers(bank,nodes)) {
            check(marker.node==unsigned(effect==glow),"Wrong sword marker node");
            markers[name].push_back(marker.world);
            ++counts[std::string(cache.string_id(name))];
        }
    }
    check(counts==std::map<std::string,unsigned>{{"blade_activate",1},{"glow_1",8},{"glow_2",8},{"flare",1}},
        "Missing sword ignition, edge or flare markers");
    constexpr std::uint32_t owner=0x30000;
    MuzzleEffectView view{};view.forward={0,1,0};view.up={0,0,1};view.position={2,4,1};
    view.orientation={0,1,0,-1,0,0,0,0,1};view.width=640;view.height=480;
    const auto camera=camera_transform(view.position,view.forward,view.up);
    const auto placement=[&](std::uint32_t name){return markers.at(name);};
    SourceWeaponShaderState shader{13,0,0};
    auto remaining=source_weapon_ready_begin(shader,weapon.ready_seconds,30);
    effects.advance(0,tick_seconds);
    effects.request({ready,owner,null_datum,0,0},0);
    std::set<const ParticleMaterial*> ignition_materials,glow_materials;
    std::vector<Sample> samples;
    bool early_burst=false;
    for(unsigned t=0;t<120;++t) {
        const auto on=source_weapon_turned_on(shader);
        check(on.enabled==(t>=21),"Wrong sword reveal tick");
        effects.attachment(glow,owner,t,{on.value,1},on.enabled,alias);
        effects.pose(owner,placement,view,t,tick_seconds);
        effects.advance(t,tick_seconds);
        const auto draws=effects.draw(owner,view,t,.5f,tick_seconds);
        for(const auto &draw:draws) {
            const bool ignition=draw.effect_definition==ready;
            check(draw.effect_owner==owner && (ignition || draw.effect_definition==glow),"Unexpected effect owner");
            check(ignition?t>=15:on.enabled,"Sword effect drawn before activation");
            early_burst|=ignition && !on.enabled;
            (ignition?ignition_materials:glow_materials).insert(draw.material.get());
            samples.push_back({t,ignition,draw.vertex.attributes,draw.material});
        }
        if(t==19 || t==26) {
            // Same camera, two different node deltas. A stale salted weapon
            // must not claim the effect even if its slot index is identical.
            Transform moved=camera;moved.position.x+=.125f;
            Transform edge=camera;edge.position.z-=.25f;
            const std::array poses{FirstPersonParticlePose::sample(owner^0x10000u,ready,camera,camera,edge),
                FirstPersonParticlePose::sample(owner,ready,camera,camera,moved),
                FirstPersonParticlePose::sample(owner,glow,camera,camera,edge)};
            const auto shown=effects.draw(owner,view,t,.5f,tick_seconds,poses);
            const auto repeat=effects.draw(owner,view,t,.5f,tick_seconds);
            check(!draws.empty() && draws.size()==shown.size() && draws.size()==repeat.size(),"Draw changed population");
            for(std::size_t i=0;i<draws.size();++i) {
                auto expected=draws[i].vertex.attributes;
                check(repeat[i].vertex.attributes==expected,"Draw mutated completed emitters");
                if(draws[i].effect_definition==ready)expected[4][0]+=.125f;
                else expected[4][2]-=.25f;
                for(unsigned j=0;j<16;++j)for(unsigned k=0;k<4;++k)
                    check(std::abs(shown[i].vertex.attributes[j][k]-expected[j][k])<1e-6f,"Wrong sampled sword effect pose");
            }
        }
        source_weapon_ready_tick(shader,remaining);
    }
    check(early_burst && ignition_materials.size()==3 && glow_materials.size()==3,"Incomplete sword effects");
    return samples;
}
}
int main(int argc,char **argv)try {
    if(argc<2 || argc>3)return 2;
    for(int i=1;i<argc;++i)if(!std::filesystem::is_regular_file(argv[i]))return 77;
    check_rotated_pose();
    Cache original(argv[1],std::filesystem::path(argv[1]).parent_path());
    const auto passes=blade_passes(original);
    std::unique_ptr<Cache> imported;
    if(argc==3) {
        imported=std::make_unique<Cache>(argv[2],std::filesystem::path(argv[2]).parent_path());
        check(imported->is_mcc(),"Expected MCC map");
        check(passes==blade_passes(*imported),"Imported blade shaders differ from the original");
    }
    for(unsigned representation:{2,3}) {
        const auto expected=pickup(original,representation);
        if(imported) {
            const auto actual=pickup(*imported,representation);
            check(expected.size()==actual.size(),"Different imported sword draw count");
            std::map<const ParticleMaterial*,const ParticleMaterial*> pairs;
            for(std::size_t i=0;i<expected.size();++i) {
                const auto &a=expected[i],&b=actual[i];
                check(a.tick==b.tick && a.ignition==b.ignition,"Different imported sword effect timing");
                const auto [pair,first]=pairs.emplace(a.material.get(),b.material.get());
                check(pair->second==b.material.get(),"Imported particle material switched between draws");
                if(first)compare_material(*a.material,*b.material);
                for(unsigned j=0;j<16;++j)for(unsigned k=0;k<4;++k)
                    check(std::abs(a.attributes[j][k]-b.attributes[j][k])<1e-6f,"Different imported sword attributes");
            }
        }
        std::cout<<"PASS representation "<<representation<<", "<<expected.size()<<" sword draws\n";
    }
}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}
