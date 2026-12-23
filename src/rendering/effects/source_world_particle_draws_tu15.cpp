#include "halo2/source_effect_frame_tu15.hpp"
#include "halo2/source_world_particle_draws_tu15.hpp"
#include "particle_material_owner.hpp"
#include "halo2/source_particle_render_state_tu15.hpp"
#include "halo2/source_particle_sprite_context.hpp"
#include "halo2/particle_movement.hpp"
#include "halo2/particle_vertex.hpp"
#include "halo2/particle_view.hpp"
#include "halo2/particle_model.hpp"
#include "halo2/particle_resource_error.hpp"
#include "halo2/particle_material_validation.hpp"
#include "halo2/particle_draw_resource_validation.hpp"
#include "halo2/raw_datum_pool.hpp"
#include <algorithm>
#include <bit>
#include <cstdlib>
#include <map>
#include <set>
#include <sstream>
#include <tuple>

namespace halo2 {
namespace {
constexpr std::uint32_t none=0xffffffffu;
std::uint32_t word(const SourceRuntimeMemory &m,std::uint32_t p) {return Bytes(m.view(p,4)).u32(0);}
void put(PhysicsLiveWorldTu15 &world,std::uint32_t p,std::uint32_t value) {world.write_source_call_input(p,std::as_bytes(std::span(&value,1)));}
Bytes block(const Cache &cache,const Bytes &root,unsigned offset,unsigned stride) {
    const auto d=read_tag_block_descriptor(root,offset);const auto bytes=d.extent(stride,65536);
    if(!d.count)return Bytes(std::span<const std::byte>{});
    for(const auto &owner:cache.select_tags({.contains=TagAddressRange{d.address,bytes},.require_address=true,.minimum_size=1})) {
        (void)cache.tag_payload(owner.handle());return Bytes(cache.read_tag_bytes(d.address,bytes));
    }
    throw FormatError("Source swarm draw block has no retained metadata owner");
}
Bytes particle_system_rows(const Cache &cache,std::uint32_t owner,std::uint32_t event) {
    const auto tag=cache.query_tag({.handle=TagHandle{owner},.require_address=true});
    if(!tag)throw FormatError("Live particle parent has no actual Cache identity");
    const auto metadata=cache.load_source_tag_metadata(owner);
    if((tag->group=="prt3" || tag->group=="PRTM") && event==none) {
        // Original13A6B0 selects sprite48603C or model486048. Their
        // distinct18/1C methods read+84/+88 or+78/+7C, stride38.
        const auto offset=tag->group=="PRTM"?0x78u:0x84u;
        const Bytes root(metadata.bytes_at(metadata.source_address(),offset+8));
        return block(cache,root,offset,0x38);
    }
    if(tag->group=="bsdt" && event==none) {
        const Bytes root(metadata.bytes_at(metadata.source_address(),0x1c));
        return block(cache,root,0x14,0x38);
    }
    if(tag->group=="effe") {
        const Bytes root(metadata.bytes_at(metadata.source_address(),0x1c));
        if(event>=root.u32(0x14))throw FormatError("Live particle system has no authored event");
        const auto events=block(cache,root,0x14,0x38);
        return block(cache,events,event*0x38+0x30,0x38);
    }
    throw FormatError("Live particle parent group/event requires its original resource dispatch");
}
std::uint32_t identity(const SourceRuntimeMemory &m,std::uint32_t global,std::uint32_t pointer,unsigned stride) {
    const auto pool=word(m,global),first=word(m,pool+0x44),high=word(m,pool+0x38);
    if(word(m,pool+0x24)!=stride || high>word(m,pool+0x20) || pointer<first ||
        (pointer-first)%stride || (pointer-first)/stride>=high)
        throw FormatError("Source particle command lost its actual pool pointer");
    const auto index=(pointer-first)/stride;
    return std::uint32_t(Bytes(m.view(pointer,2)).u16(0))*65536u+index;
}
struct LiveParticleCensus {
    std::set<std::uint32_t> definitions;
    std::vector<std::tuple<std::uint32_t,std::uint32_t,std::uint16_t>> systems;
};
LiveParticleCensus live_particle_census(const SourceRuntimeMemory &m){
    LiveParticleCensus out;
    const SourceRawDatumPoolServices storage{.read=[&](auto p,auto n){return m.view(p,n);}};
    const auto inspect=[&](std::uint32_t global,unsigned stride,unsigned definition_offset) {
        const auto pool=word(m,global);
        if(!pool)throw FormatError("Live particle resource census lacks its original pool owner");
        const auto capacity=word(m,pool+0x20u),high=word(m,pool+0x38u);
        const auto rows=word(m,pool+0x44u),bits=word(m,pool+0x48u);
        if(!capacity || capacity>65536u || high>capacity || word(m,pool+0x24u)!=stride)
            throw FormatError("Live particle resource census lost its actual pool layout");
        (void)m.view(rows,std::size_t(capacity)*stride);
        (void)m.view(bits,((capacity+31u)/32u)*4u);
        for(unsigned index=0;index<high;++index) {
            if(!(word(m,bits+(index/32u)*4u)&(1u<<(index%32u))))continue;
            const auto body=rows+index*stride;
            const auto salt=Bytes(m.view(body,2)).u16(0);
            const auto id=(std::uint32_t(salt)<<16)|index;
            if(!salt || source_raw_datum_lookup(pool,id,storage)!=body)
                throw FormatError("Live particle resource census lost a full allocation identity");
            const auto definition=word(m,body+definition_offset);
            const auto tag=word(m,0x4f0414u)+(definition&65535u)*16u;
            const auto group=definition==none?0u:word(m,tag);
            const bool typed=group==0x65666665u ||
                (global==0x51df74u && (group==0x70727433u || group==0x5052544du || group==0x62736474u) && word(m,body+0x14u)==none);
            if(definition==none || !typed || word(m,tag+4u)!=definition) {
                std::ostringstream message;
                message<<"Live particle resource census lost its full authored effect identity"
                    <<std::hex<<" [pool_global="<<global<<" allocation="<<id
                    <<" body="<<body<<" definition_offset="<<definition_offset
                    <<" definition="<<definition;
                if(definition!=none)try {
                    message<<" tag_group="<<word(m,tag)<<" tag_handle="<<word(m,tag+4u);
                }catch(const std::exception &error){message<<" tag_read_error="<<error.what();}
                message<<']';
                throw FormatError(message.str());
            }
            out.definitions.insert(definition);
            if(global==0x51df74u)out.systems.emplace_back(definition,word(m,body+0x14u),Bytes(m.view(body+0xeu,2)).u16(0));
        }
    };
    // A retained system can outlive its effect; both original pools remain
    // authoritative. The same scan serves preload and read-only admission.
    inspect(0x4f720cu,400u,4u);inspect(0x51df74u,84u,0x10u);return out;
}
}
struct SourceWorldParticleDrawsTu15::Impl {
    struct Resource {
        ParticleSpriteDefinition sprite;
        SourceParticleSpriteContext context;
        std::shared_ptr<const ParticleModelDefinition> model;
        std::shared_ptr<const ParticleMaterial> material;
    };
    using System=std::tuple<std::uint32_t,std::uint32_t,std::uint16_t>;
    using FailureKey=std::pair<std::uint32_t,ResourcePhase>;
    struct Plan {std::vector<std::pair<System,std::uint32_t>> systems;bool lens{};};
    bool lens_requests{};
    const Cache &cache;
    MaterialValidator material_validator;
    std::set<std::uint32_t> effects;
    std::set<std::uint32_t> preloaded_world_effects;
    std::set<std::uint32_t> inspected_world_effects;
    std::set<System> systems;
    std::set<std::uint32_t> first_person_effects;
    std::set<System> first_person_systems;
    using Resources=std::map<std::uint32_t,std::shared_ptr<const Resource>>;
    Resources resources;
    std::map<FailureKey,std::string> rejected;
    std::vector<ResourceFailure> failures;

    std::string description(std::uint32_t id)const {
        const auto* tag=cache.query_tag({.handle=TagHandle{id}});
        return tag?tag->name+" ["+std::to_string(id)+"]":std::to_string(id);
    }
    void reject(std::uint32_t id,ResourcePhase phase,const ParticleResourceError& error) {
        const auto key=FailureKey{id,phase};
        if(rejected.contains(key))return;
        const std::string reason=std::string(error.what()).substr(0,512);
        rejected.emplace(key,reason);
        if(failures.size()<64)failures.push_back({id,phase,reason});
    }
    std::shared_ptr<const Resource> load_resource(std::uint32_t datum) {
        Resource resource;
        try {
            const auto tag=cache.query_tag({.handle=TagHandle{datum},.require_address=true});
            if(!tag)throw FormatError("Particle resource lost its Cache identity");
            if(tag->group=="PRTM") {
                resource.model=std::make_shared<const ParticleModelDefinition>(load_particle_model(cache,datum));
                validate_particle_draw_resource(*resource.model);
            }else {
                resource.sprite=cache.load_particle_sprite(datum);
                const auto context=source_particle_sprite_context(cache,datum,resource.sprite);
                if(!context)throw FormatError("Particle has no admitted bitmap data");
                resource.context=*context;
                if(!context->has_bitmap)resource.sprite.bitmap_type=-1;
                validate_particle_draw_resource(resource.sprite,resource.context);
            }
            resource.material=particle_material_owner(cache,datum,15,0,resource.model?1:0);
            const auto type=resource.material->vertex.classification;
            if(resource.model?type!=1:type!=7 && type!=8 && type!=9)
                throw FormatError("Particle requires its supported vertex owner");
            (void)validate_particle_material(*resource.material);
        }catch(const FormatError& error) {
            // This boundary owns immutable Cache content, not live pools,
            // renderer/device calls, allocation failures or native execution.
            throw ParticleResourceError(description(datum)+": "+error.what());
        }
        // A caller may supply a stricter CPU resource validator. Keep it out
        // of the FormatError conversion above so device/system errors cannot
        // accidentally become a recoverable authored-content rejection.
        if(material_validator)material_validator(resource.material);
        return std::make_shared<const Resource>(std::move(resource));
    }
    Plan plan(std::uint32_t effect,bool first_person,bool swarm_only)const {
        Plan result;
        try {
            const auto tag=cache.query_tag({.handle=TagHandle{effect},.require_address=true});
            if(!tag)throw FormatError("Particle effect lost its Cache identity");
            const auto packet=cache.load_source_tag_metadata(effect);
            const auto admit_rows=[&](std::uint32_t event,const Bytes& rows) {
                for(unsigned system=0;system<rows.size()/0x38;++system) {
                    const auto at=system*0x38;
                    const auto camera=rows.u16(at+0x12);
                    if(camera==(first_person?2:1))continue;
                    if(swarm_only) {
                        const auto emitters=block(cache,rows,at+0x30,0xb8);bool swarm{};
                        for(unsigned e=0;e<rows.u32(at+0x30);++e) {
                            const auto movement=emitters.u32(e*0xb8+4);if(movement==none)continue;
                            const auto controllers=load_particle_movement_definition(cache,movement);
                            swarm|=std::any_of(controllers.controllers.begin(),controllers.controllers.end(),
                                [](const auto& value){return value.type==2;});
                        }
                        if(!swarm)continue;
                    }
                    const auto render=cache.load_particle_system_render_definition(effect,event,system);
                    validate_particle_draw_resource(render);
                    result.systems.push_back({{effect,event,std::uint16_t(system)},render.particle_datum});
                }
            };
            if(tag->group!="effe")admit_rows(none,particle_system_rows(cache,effect,none));
            else {
                const Bytes definition(packet.bytes_at(packet.source_address(),0x1c));
                const auto events=block(cache,definition,0x14,0x38);
                for(unsigned event=0;event<definition.u32(0x14);++event) {
                    if(!first_person) {
                        const auto parts=block(cache,events,event*0x38+0x18,0x38);
                        for(unsigned part=0;part<events.u32(event*0x38+0x18);++part)
                            result.lens|=parts.u32(part*0x38+8)==0x6c656e73u && parts.u32(part*0x38+0x10)!=none;
                    }
                    admit_rows(event,block(cache,events,event*0x38+0x30,0x38));
                }
            }
        }catch(const FormatError& error) {
            throw ParticleResourceError(description(effect)+": "+error.what());
        }
        return result;
    }
    bool preload(std::uint32_t effect,bool first_person,bool swarm_only=false,bool honor_rejected=false) {
        if(first_person && first_person_effects.contains(effect))return true;
        if(!first_person && !swarm_only && inspected_world_effects.contains(effect))
            return preloaded_world_effects.contains(effect);
        const auto tag=cache.query_tag({.handle=TagHandle{effect},.require_address=true});
        if(!tag || (tag->group!="effe" && tag->group!="prt3" && tag->group!="PRTM" && tag->group!="bsdt"))return false;
        const auto pending=plan(effect,first_person,swarm_only);
        Resources staged_resources;
        std::set<System> staged_systems;
        for(const auto& [system,datum]:pending.systems) {
            if(!resources.contains(datum) && !staged_resources.contains(datum)) {
                const auto failed=rejected.find({datum,ResourcePhase::catalog});
                if(honor_rejected && failed!=rejected.end())throw ParticleResourceError(failed->second);
                staged_resources.emplace(datum,load_resource(datum));
            }
            staged_systems.insert(system);
        }
        const bool admitted=!staged_systems.empty();
        // Allocate every publication node before changing resident state.
        // Node merges then commit the complete effect without copying large
        // bitmap banks or leaving earlier systems behind after a later error.
        std::set<std::uint32_t> staged_effects,staged_preloaded,staged_inspected;
        if(admitted)staged_effects.insert(effect);
        if(!first_person && !swarm_only) {
            if(admitted)staged_preloaded.insert(effect);
            staged_inspected.insert(effect);
        }
        resources.merge(staged_resources);
        for(const auto& [system,datum]:pending.systems){(void)system;rejected.erase({datum,ResourcePhase::catalog});}
        (first_person?first_person_systems:systems).merge(staged_systems);
        (first_person?first_person_effects:effects).merge(staged_effects);
        preloaded_world_effects.merge(staged_preloaded);
        inspected_world_effects.merge(staged_inspected);
        lens_requests|=pending.lens;
        rejected.erase({effect,first_person?ResourcePhase::first_person:ResourcePhase::world});
        return admitted;
    }
    bool try_preload(std::uint32_t effect,bool first_person,bool swarm_only=false) {
        const auto phase=first_person?ResourcePhase::first_person:ResourcePhase::world;
        if(rejected.contains({effect,phase}))return false;
        if(effect==none)return false;
        if(!cache.query_tag({.handle=TagHandle{effect},.require_address=true})) {
            reject(effect,phase,ParticleResourceError(description(effect)+": Particle effect lost its Cache identity"));
            return false;
        }
        try {return preload(effect,first_person,swarm_only,true);}
        catch(const ParticleResourceError& error){reject(effect,phase,error);return false;}
    }
    CatalogAdmission preload_catalog() {
        CatalogAdmission result;
        for(const auto& tag:cache.tags()) {
            if(!tag.address || (tag.group!="prt3" && tag.group!="PRTM"))continue;
            ++result.requested;
            if(resources.contains(tag.datum)){++result.admitted;continue;}
            if(rejected.contains({tag.datum,ResourcePhase::catalog})){++result.rejected;continue;}
            try {
                Resources staged;
                staged.emplace(tag.datum,load_resource(tag.datum));resources.merge(staged);
                ++result.admitted;
            }catch(const ParticleResourceError& error) {
                reject(tag.datum,ResourcePhase::catalog,error);++result.rejected;
            }
        }
        return result;
    }
    explicit Impl(const Cache &c,std::span<const ScenarioObject> objects,MaterialValidator validator)
        :cache(c),material_validator(std::move(validator)) {
        std::set<std::uint32_t> inspected;
        for(const auto& object:objects) {
            if(object.definition==none || (object.type!=6 && object.type!=7 && object.type!=11))continue;
            std::vector<std::uint32_t> attached;
            try {
                const auto metadata=c.load_source_tag_metadata(object.definition);
                const Bytes root(metadata.bytes_at(metadata.source_address(),0x9c));
                const auto attachments=block(c,root,0x94,24);
                for(unsigned a=0;a<root.u32(0x94);++a) {
                    const auto effect=attachments.u32(a*24+4);
                    if(effect==none || !inspected.insert(effect).second)continue;
                    const auto* tag=c.query_tag({.handle=TagHandle{effect},.require_address=true});
                    if(tag && tag->group=="effe")attached.push_back(effect);
                }
            }catch(const FormatError& error) {
                reject(object.definition,ResourcePhase::world,
                    ParticleResourceError(description(object.definition)+": "+error.what()));
                continue;
            }
            // Keep callbacks outside the Cache-format boundary above. A
            // system/device failure from a caller's validator stays fatal.
            for(auto effect:attached)try_preload(effect,false,true);
        }
    }
};
SourceWorldParticleDrawsTu15::SourceWorldParticleDrawsTu15(const Cache &c,std::span<const ScenarioObject> objects,
    MaterialValidator validator):impl_(std::make_unique<Impl>(c,objects,std::move(validator))){}
SourceWorldParticleDrawsTu15::~SourceWorldParticleDrawsTu15()=default;
bool SourceWorldParticleDrawsTu15::active()const{return impl_->lens_requests || !impl_->effects.empty() || !impl_->first_person_effects.empty();}
const Cache &SourceWorldParticleDrawsTu15::resident_cache()const noexcept{return impl_->cache;}
SourceWorldParticleDrawsTu15::ResourceState SourceWorldParticleDrawsTu15::resource_state()const noexcept {
    return {impl_->resources.size(),impl_->systems.size(),impl_->first_person_systems.size()};
}
bool SourceWorldParticleDrawsTu15::preload_first_person(std::uint32_t effect){return impl_->preload(effect,true);}
bool SourceWorldParticleDrawsTu15::first_person_effect(std::uint32_t effect)const{return impl_->first_person_effects.contains(effect);}
bool SourceWorldParticleDrawsTu15::preload_world(std::uint32_t effect){return impl_->preload(effect,false);}
bool SourceWorldParticleDrawsTu15::world_effect(std::uint32_t effect)const{return impl_->preloaded_world_effects.contains(effect);}
bool SourceWorldParticleDrawsTu15::try_preload_first_person(std::uint32_t effect){return impl_->try_preload(effect,true);}
bool SourceWorldParticleDrawsTu15::try_preload_world(std::uint32_t effect){return impl_->try_preload(effect,false);}
SourceWorldParticleDrawsTu15::CatalogAdmission SourceWorldParticleDrawsTu15::preload_catalog() {
    return impl_->preload_catalog();
}
std::vector<std::shared_ptr<const ParticleMaterial>> SourceWorldParticleDrawsTu15::resident_materials()const {
    std::vector<std::shared_ptr<const ParticleMaterial>> result;result.reserve(impl_->resources.size());
    for(const auto& [datum,resource]:impl_->resources){(void)datum;result.push_back(resource->material);}
    return result;
}
std::span<const SourceWorldParticleDrawsTu15::ResourceFailure> SourceWorldParticleDrawsTu15::resource_failures()const noexcept {
    return impl_->failures;
}
std::size_t SourceWorldParticleDrawsTu15::resource_failure_count()const noexcept{return impl_->rejected.size();}
std::vector<std::uint32_t> SourceWorldParticleDrawsTu15::preload_live_world(const SourceRuntimeMemory &m) {
    const auto live=live_particle_census(m);
    for(const auto definition:live.definitions) {
        (void)impl_->try_preload(definition,false);
        (void)impl_->try_preload(definition,true);
    }
    return {live.definitions.begin(),live.definitions.end()};
}
std::vector<std::uint32_t> SourceWorldParticleDrawsTu15::require_live_world_resident(const SourceRuntimeMemory &m)const {
    const auto live=live_particle_census(m);
    for(const auto &[effect,event,system]:live.systems){
        const auto rows=particle_system_rows(impl_->cache,effect,event);
        if(system>=rows.size()/0x38)throw FormatError("Live particle system has no authored system");
        const auto camera=rows.u16(system*0x38+0x12);
        if(impl_->rejected.contains({effect,camera==1?ResourcePhase::first_person:ResourcePhase::world}))continue;
        const auto &admitted=camera==1?impl_->first_person_systems:impl_->systems;
        if(!admitted.contains({effect,event,system}))throw FormatError("Live particle system was not resident before renderer upload");
        const auto render=impl_->cache.load_particle_system_render_definition(effect,event,system);
        if(!impl_->resources.contains(render.particle_datum))throw FormatError("Live particle material was not resident before renderer upload");
    }
    return {live.definitions.begin(),live.definitions.end()};
}
void SourceWorldParticleDrawsTu15::publish_observer(PhysicsLiveWorldTu15 &world,
    unsigned local_view,Vec3 position,Vec3 forward,Vec3 up,float horizontal_angle) {
    if(!(std::isfinite(horizontal_angle) && horizontal_angle>0 && horizontal_angle<3.141592654f))
        throw FormatError("Source particle observer requires the actual horizontal lens");
    world.publish_native_observer_position(local_view,position);
    auto owner=world.prepare_source_call();owner.gp[1]=local_view;
    world.run_actual(0x172200u,owner);
    if(!owner.gp[0])throw FormatError("Source particle observer has no retained camera record");
    const auto record=owner.gp[0];
    // Native supplies its completed aiming frame in retained caller-stack
    // scratch. Only the completed lens scale belongs to this boundary;
    // preserve the real observer's controller/aim/displacement history.
    const auto scratch=owner.gp[4]+0x100u;
    const std::array<std::byte,0x54> packet{};
    world.write_source_call_input(scratch,packet);
    const std::array<float,10> input{forward.x,forward.y,forward.z,up.x,up.y,up.z,
        horizontal_angle,1.3333333730697632f,0.f,0.f};
    world.write_source_call_input(scratch+0x20,std::as_bytes(std::span(input)));
    owner=world.prepare_source_call();owner.gp[6]=scratch;
    world.run_actual(0x174bf0u,owner);
    const auto scale=word(world.memory(),scratch+0x50);
    world.write_source_call_input(record+0x50,std::as_bytes(std::span(&scale,1)));
}
void SourceWorldParticleDrawsTu15::prepare_storage(PhysicsLiveWorldTu15 &world) {
    if(!active())return;
    auto &m=world.memory();
    if(!word(m,0x4c2aa8u) && !(world.call_actual(0x1e0f0u)&255u))
        throw FormatError("Original transparent particle storage could not construct");
}
void SourceWorldParticleDrawsTu15::advance(PhysicsLiveWorldTu15 &world,float seconds) {
    // Graphics census gates storage construction, not the global source frame.
    prepare_storage(world);source_effect_frame_tu15(world,seconds,SourceFirstPersonPhaseObserverTu15{});
}
std::vector<ParticleDraw> SourceWorldParticleDrawsTu15::draw(PhysicsLiveWorldTu15 &world,
    const SourcePortalVisibilitySet &visibility,const MuzzleEffectView &view,
    unsigned local_view,float angle,float lighting_scale,bool lens_gates_prepared,bool main_commands_prepared) {
    return draw_pass(world,visibility,view,local_view,angle,lighting_scale,false,
        lens_gates_prepared,main_commands_prepared);
}
std::vector<ParticleDraw> SourceWorldParticleDrawsTu15::draw_first_person(PhysicsLiveWorldTu15 &world,
    const SourcePortalVisibilitySet &visibility,const MuzzleEffectView &view,
    unsigned local_view,float angle,float lighting_scale,std::span<const FirstPersonParticlePose> poses) {
    return draw_pass(world,visibility,view,local_view,angle,lighting_scale,true,false,false,poses);
}
void SourceWorldParticleDrawsTu15::prepare_view(PhysicsLiveWorldTu15 &world,
    const SourcePortalVisibilitySet &visibility,const MuzzleEffectView &view,
    unsigned local_view,float angle,float lighting_scale,std::optional<std::int32_t> actual_user) {
    if(local_view>=4 || (actual_user && (*actual_user< -1 || *actual_user>=4)))
        throw FormatError("Original particle view exceeds its actual ordinal/user bank");
    for(const auto p:{0x4c65c0u,0x491e38u}) {
        for(const auto &[offset,v]:std::array<std::pair<unsigned,Vec3>,3>{{{0,view.position},{12,view.forward},{24,view.up}}}) {
            put(world,p+offset,std::bit_cast<std::uint32_t>(v.x));put(world,p+offset+4,std::bit_cast<std::uint32_t>(v.y));put(world,p+offset+8,std::bit_cast<std::uint32_t>(v.z));
        }
        put(world,p+0x28,std::bit_cast<std::uint32_t>(angle));put(world,p+0x2c,std::bit_cast<std::uint32_t>(lighting_scale));
    }
    put(world,0x4c66f8u,std::bit_cast<std::uint32_t>(actual_user.value_or(std::int32_t(local_view))));
    world.publish_render_visibility(visibility);
    SourcePhysicsWorldRuntimeAbi reset{};reset.gp[4]=0x600f0000u;reset.gp[2]=0x556e18u;
    reset.fs_base=0x60200000u;reset.eflags=2;reset.floating_point=SourcePhysicsFactoryFloatingPoint{0x27f,0x1f80};
    put(world,reset.gp[4],0x60300000u);world.run_actual(0x1373f0u,reset);
    world.call_actual(0x136ea0u,std::array{0x556e18u});
}
void SourceWorldParticleDrawsTu15::command_visibility(PhysicsLiveWorldTu15 &world,
    const SourcePortalVisibilitySet &visibility,const MuzzleEffectView &view,
    unsigned local_view,float angle,float lighting_scale,bool foreground) {
    // 1770C0 owns the distance and skipped-view stamp paths. Its queue is
    // scratch. It is reset again by the next ordinary or foreground pass.
    // Never resubmit lens requests, execute a draw or age the geometry cache.
    put(world,0x4c2aa0u,0);put(world,0x4c2aa4u,0);
    prepare_view(world,visibility,view,local_view,angle,lighting_scale);
    put(world,0x4c66f4u,local_view);
    const auto& m=world.memory();
    const auto mode=word(m,0x4f3218u);
    if(!mode)throw FormatError("Command particle visibility lost the original 40F08 mode owner");
    if(word(m,mode+8)!=3)world.call_actual(0x1770c0u,std::array{0u});
    if(foreground)world.call_actual(0x1770c0u,std::array{1u});
}
// The 1E4C0 queue and the live particle pools can both change after admission.
// Keep the ordered 176B30 operands, including the sort fields outside the
// callback's payload. No queue offsets or World-backed views cross this point.
struct SourceWorldParticleDrawsTu15::DrawInputs::Command {
    SourceParticleRenderStateTu15 state;
    std::shared_ptr<const Impl::Resource> resident;
    std::uint32_t owner,effect;
    float depth;
    Vec3 center;

    void initialize(ParticleRenderValueCache& values) const {
        const auto &resource=*resident;
        if(!resource.model) {
            values.system_identity=state.state.system_identity;values.location_identity=state.state.location_identity;
            complete_particle_values(values.values,resource.sprite.required_values&0x107f0u,state.state.sources);
        }
    }
    void append(std::vector<ParticleDraw> &out,const MuzzleEffectView &view,
        const ShaderFunctionTables &tables,std::span<const FirstPersonParticlePose> poses,bool hide) {
        ParticleRenderValueCache values;
        initialize(values);
        present_first_person_emitters(state.state,state.definition,owner,effect,poses);
        emit(out,view,tables,values,hide);
    }
    void emit(std::vector<ParticleDraw> &out,const MuzzleEffectView &view,
        const ShaderFunctionTables &tables,ParticleRenderValueCache& values,bool hide) const {
        const auto &resource=*resident;
        for_each_particle_render_input(state.definition,state.state,values,tables,
            [&](auto,const ParticleSpriteInput &input,ParticleValueCache &cache_values,const ParticleValueSources &sources) {
                ParticleDraw d;d.effect_owner=owner;d.effect_definition=effect;d.material=resource.material;
                std::copy(resource.material->pass.constants[1].begin(),resource.material->pass.constants[1].end(),d.vertex.constants.begin()+18);
                std::copy(view.camera.begin(),view.camera.end(),d.vertex.constants.begin());
                std::copy(view.fog.begin(),view.fog.end(),d.vertex.constants.begin()+12);
                const auto orientation=particle_view_constants(view.orientation);std::copy(orientation.begin(),orientation.end(),d.vertex.constants.begin()+148);
                d.vertex.constants[174]={1,0,0,0};d.vertex.constants[175]={0,1,0,0};d.vertex.constants[176]={0,0,1,0};
                if(resource.model) {
                    if(!sources.particle)throw FormatError("Source particle model lost its actual simulation seed owner");
                    const auto model=particle_model_submission(*resource.model,input,sources.particle->random[3],
                        cache_values,sources,tables);
                    d.model=resource.model;d.model_first=model.first;d.model_count=model.count;
                    std::copy(model.transform.begin(),model.transform.end(),d.vertex.attributes.begin()+12);
                    d.vertex.attributes[2]=input.color;
                }else {
                    auto completed=input;completed.width=resource.context.width;
                    completed.selected_sequence=resource.context.selected_sequence;
                    const auto sprite=particle_sprite_submission(resource.sprite,completed,cache_values,sources,tables);
                    d.vertex.attributes=particle_sprite_vertex_attributes(sprite);
                }
                d.vertex.clip_range=view.clip_range;
                d.vertex.surface_fog={float(view.width),float(view.height),1,1};d.depth={view.clip_range,{0,0,1,1}};
                d.scene_sort_depth=depth;
                d.scene_sort_owner=ParticleDraw::SortOwner{state.state.system_identity,state.state.location_identity,center};
                if(!hide)out.push_back(std::move(d));
            });
    }
};
SourceWorldParticleDrawsTu15::DrawInputs::DrawInputs()=default;
SourceWorldParticleDrawsTu15::DrawInputs::DrawInputs(DrawInputs &&)noexcept=default;
SourceWorldParticleDrawsTu15::DrawInputs &
SourceWorldParticleDrawsTu15::DrawInputs::operator=(DrawInputs &&)noexcept=default;
SourceWorldParticleDrawsTu15::DrawInputs::~DrawInputs()=default;
std::size_t SourceWorldParticleDrawsTu15::DrawInputs::size()const noexcept{return commands_.size();}

SourceWorldParticleDrawsTu15::DrawInputs SourceWorldParticleDrawsTu15::admit_world(
    PhysicsLiveWorldTu15 &world,const SourcePortalVisibilitySet &visibility,const MuzzleEffectView &view,
    unsigned local_view,float angle,float lighting_scale,bool lens_gates_prepared,bool main_commands_prepared) {
    DrawInputs inputs;
    draw_pass(world,visibility,view,local_view,angle,lighting_scale,false,lens_gates_prepared,
        main_commands_prepared,{},&inputs);
    return inputs;
}
std::vector<ParticleDraw> SourceWorldParticleDrawsTu15::finish_world(DrawInputs inputs) {
    return finish_first_person(std::move(inputs),{});
}
std::vector<ParticleDraw> SourceWorldParticleDrawsTu15::replay_world(const DrawInputs& inputs) {
    std::vector<ParticleDraw> out;
    for(const auto& command:inputs.commands_) {
        ParticleRenderValueCache values;
        command.initialize(values);
        command.emit(out,inputs.view_,*inputs.tables_,values,inputs.hide_);
    }
    return out;
}
SourceWorldParticleDrawsTu15::FirstPersonInputs SourceWorldParticleDrawsTu15::admit_first_person(
    PhysicsLiveWorldTu15 &world,const SourcePortalVisibilitySet &visibility,const MuzzleEffectView &view,
    unsigned local_view,float angle,float lighting_scale) {
    FirstPersonInputs inputs;
    draw_pass(world,visibility,view,local_view,angle,lighting_scale,true,false,false,{},&inputs);
    return inputs;
}
std::vector<ParticleDraw> SourceWorldParticleDrawsTu15::finish_first_person(FirstPersonInputs inputs,
    std::span<const FirstPersonParticlePose> poses) {
    std::vector<ParticleDraw> out;
    for(auto &command:inputs.commands_)
        command.append(out,inputs.view_,*inputs.tables_,poses,inputs.hide_);
    return out;
}
std::vector<ParticleDraw> SourceWorldParticleDrawsTu15::draw_pass(PhysicsLiveWorldTu15 &world,
    const SourcePortalVisibilitySet &visibility,const MuzzleEffectView &view,
    unsigned local_view,float angle,float lighting_scale,bool first_person,
    bool lens_gates_prepared,bool main_commands_prepared,std::span<const FirstPersonParticlePose> poses,
    DrawInputs *deferred) {
    std::vector<ParticleDraw> out;if(!active())return out;
    auto &m=world.memory();
    if(local_view>=4 || !word(m,0x4c2aa8u))
        throw FormatError("Original particle queue requires its constructed native world-pass owner");
    if(main_commands_prepared && (first_person || !lens_gates_prepared))
        throw FormatError("Collected world particles lack their actual main-view admission");
    if(!main_commands_prepared) {
      // Standalone/FP callers retain their original queue producer. Ordinary
      // main40E80 already reset and filled this bank; never repeat its phase.
      put(world,0x4c2aa0u,0);put(world,0x4c2aa4u,0);
      prepare_view(world,visibility,view,local_view,angle,lighting_scale);
      if(first_person)world.call_actual(0x1770c0u,std::array{1u});
      else {
        // Original12B4E and2B68C: run the actual pool gates with retained source
        // state. The native query owner supplies this once before real views;
        // standalone particle consumers retain the existing frame-zero gate.
        if(!lens_gates_prepared) {
            if(local_view==0)world.call_actual(0x20680u);
            auto request_view=world.prepare_source_call();request_view.gp[0]=local_view;
            world.run_actual(0x20700u,request_view);
        }
        put(world,0x4c66f4u,local_view); // Literal2BA24, actual submitting view.
        // Original main layer40F14/40F31 requests completed effect parts before
        // the ordinary40F1A particle queue producer. Use the retained mode owner.
        const auto mode_owner=word(m,0x4f3218u);
        if(!mode_owner)throw FormatError("Original lens request phase lacks its retained40F08 mode owner");
        if(word(m,mode_owner+8)==3)world.call_actual(0x179b40u);
        else {world.call_actual(0x179a40u);world.call_actual(0x1770c0u,std::array{0u});}
      }
    }
    const auto count=word(m,0x4c2aa0u),commands=word(m,0x4c2aa8u);
    if(count>1024)throw FormatError("Original particle queue exceeds its constructed capacity");
    const auto hide_option=std::getenv("HALO2_REFERENCE_SOURCE_ATTACHMENTS_HIDE");
    const bool hide=hide_option && *hide_option;
    for(unsigned n=0;n<count;++n) {
        const auto p=commands+n*112;
        if(word(m,p)!=3 || word(m,p+0x20)!=0x176b30u)continue;
        const auto s=word(m,p+0x24),l=word(m,p+0x28),effect=word(m,s+0x10);
        const auto &effects=first_person?impl_->first_person_effects:impl_->effects;
        const auto &systems=first_person?impl_->first_person_systems:impl_->systems;
        if(!effects.contains(effect))continue;
        if(!systems.contains({effect,word(m,s+0x14),Bytes(m.view(s+0xe,2)).u16(0)}))continue;
        auto state=source_particle_render_state_tu15(impl_->cache,m,
            identity(m,0x51df74u,s,84),identity(m,0x52d71cu,l,52),{view.position,view.forward,view.up,{}});
        const auto &resource=impl_->resources.at(state.definition.particle_datum);
        if(!resource->model && !resource->context.has_bitmap)continue;
        const auto effect_id=word(m,s+0x18);std::uint32_t owner=none;
        if(effect_id!=none) {
            const auto pool=word(m,0x4f720cu);owner=word(m,word(m,pool+0x44)+(effect_id&65535u)*400u+0x48);
        }
        DrawInputs::Command command{std::move(state),resource,owner,effect,std::bit_cast<float>(word(m,p+4)),
            {std::bit_cast<float>(word(m,p+0x64)),std::bit_cast<float>(word(m,p+0x68)),std::bit_cast<float>(word(m,p+0x6c))}};
        if(deferred) {
            if(deferred->commands_.empty()) {
                deferred->tables_=impl_->cache.shader_function_tables();
                deferred->view_=view;
                deferred->hide_=hide;
            }
            deferred->commands_.push_back(std::move(command));
        } else command.append(out,view,*impl_->cache.shader_function_tables(),poses,hide);
    }
    return out;
}
}
