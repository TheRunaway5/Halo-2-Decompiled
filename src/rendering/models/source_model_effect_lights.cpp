#include "halo2/source_model_effect_lights.hpp"
#include "halo2/source_tag_metadata.hpp"
#include "halo2/world_material.hpp"
#include "halo2/pstencil/shared_light_materials.hpp"
#include "halo2/pstencil/caster.hpp"
#include <map>
#include <set>
#include <tuple>
#include <type_traits>
namespace halo2 {
struct SourceModelEffectLights::Impl {
    const Cache& cache;
    std::shared_ptr<pstencil::SharedLightMaterials> materials;
    std::shared_ptr<const MenuWorldSourceSection> geometry;
    std::map<std::uint32_t,EffectLightDefinition> lights;
    using Key=std::tuple<std::uint32_t,std::uint32_t,unsigned,unsigned>;
    std::map<Key,const pstencil::SharedLightMaterials::Entry*> slots;
    // Per shader, LOD and light the source can select three brightness
    // ranges. Keep selected variants at stable addresses for older views.
    std::map<Key,std::vector<ResidentSpherePass>> variants;
    std::vector<std::string> unavailable;
    Impl(const Cache& c,Mesh& mesh,std::uint32_t model,unsigned section,
        std::span<const std::uint32_t> ids,std::shared_ptr<pstencil::SharedLightMaterials> shared):cache(c),
        materials(shared?std::move(shared):std::make_shared<pstencil::SharedLightMaterials>(c,mesh)),
        geometry(std::make_shared<const MenuWorldSourceSection>(load_menu_world_source_model_section(c,model,section))){
        for(auto id:ids)lights.emplace(id,load_completed_effect_light(cache,id));
        std::set<std::uint32_t> shaders;
        for(const auto& part:geometry->parts())if(part.shader!=0xffffffffu)shaders.insert(part.shader);
        const auto read=[&](std::uint32_t at,std::size_t n){return Bytes(cache.read_tag_bytes(at,n));};
        for(auto shader:shaders){
            const auto owned=cache.load_source_tag_metadata(shader);
            if(owned.group()!="shad")throw FormatError("source model light material requires its shad owner");
            const auto root=read(owned.source_address(),0x28);
            const auto stem=cache.load_source_tag_metadata(read(root.u32(0x24),4).u32(0));
            const auto post=read(read(stem.source_address(),0x60).u32(0x5c),8);
            const auto& authored=materials->authored(shader);
            for(unsigned lod=0;lod<post.u32(0);++lod)for(const auto& [id,definition]:lights)try{
                const auto& prepared=materials->preload(shader,lod,id,definition);
                for(unsigned pass=0;pass<prepared.size();++pass)
                    slots.emplace(Key{id,shader,lod,pass},&prepared[pass]);
            }catch(const FormatError& e){unavailable.push_back(std::to_string(id)+"/"+std::to_string(shader)+": "+e.what());}
            for(unsigned lod=0;lod<post.u32(0);++lod)for(const auto& [id,definition]:lights)try {
                materials->preload_specular(shader,lod,id,definition);
            }catch(const FormatError& e){unavailable.push_back("pStencil "+std::to_string(id)+"/"+authored.name+": "+e.what());}
        }
    }
};
SourceModelEffectLights::SourceModelEffectLights(const Cache& cache,Mesh& mesh,std::uint32_t model,unsigned section,
    std::span<const std::uint32_t> lights):SourceModelEffectLights(cache,mesh,model,section,lights,{}){}
SourceModelEffectLights::SourceModelEffectLights(const Cache& cache,Mesh& mesh,std::uint32_t model,unsigned section,
    std::span<const std::uint32_t> lights,std::shared_ptr<pstencil::SharedLightMaterials> shared)
    :impl_(std::make_shared<Impl>(cache,mesh,model,section,lights,std::move(shared))){}
SourceModelEffectLights::~SourceModelEffectLights()=default;
const std::vector<std::string>& SourceModelEffectLights::unavailable()const{return impl_->unavailable;}
SourceModelEffectLights::Packet::Packet(std::shared_ptr<const Impl> owner,const ResidentSpherePass& sphere,
    MenuWorldSourceBinding source,const SourceModelEffectLightDrawInput& in)
    :owner_(std::move(owner)),sphere_(&sphere),source_(std::move(source)),light_(in.light),shader_(in.shader),
     lod_(in.shader_lod),pass_(in.pass),uniforms_(in.uniforms),raster_(in.raster),
     clip_(in.clip_range),fog_(in.fog_parameters){}

std::optional<SourceModelEffectLights::Packet> SourceModelEffectLights::prepare(
    const SourceModelEffectLightDrawInput& in,MenuWorldSourceBindingCache& bindings) {
    auto& i=*impl_;
    const auto found=i.slots.find({in.light,in.shader,in.shader_lod,in.pass});
    if(!bindings.owns(i.cache) || in.object==0xffffffffu || found==i.slots.end())return {};
    const auto& slot=*found->second;
    const auto& definition=i.lights.at(in.light);
    const auto* sphere=&slot.sphere;
    if(!sphere->matches(*slot.authored,definition,in.uniforms)) {
        auto initial=in.uniforms;
        initial.color_shift=unsigned(sphere->switches[0]);
        if(in.uniforms.color_shift>2 || !sphere->matches(*slot.authored,definition,initial))return {};
        // A new permutation can change texture addressing. Resolve the
        // original complete pass list here, before publishing any work.
        const Impl::Key key{in.light,in.shader,in.shader_lod,in.uniforms.color_shift};
        auto at=i.variants.find(key);
        if(at==i.variants.end()) {
            std::vector<ResidentSpherePass> variants;
            preload_sphere_passes(i.cache,*slot.authored,definition,in.uniforms,variants);
            at=i.variants.emplace(key,std::move(variants)).first;
        }
        if(in.pass>=at->second.size())return {};
        sphere=&at->second[in.pass];
        if(!sphere->matches(*slot.authored,definition,in.uniforms))return {};
    }
    const MenuWorldSourceOwner owner{MenuWorldSourceOwnerKind::dynamic_object,i.geometry->owner_datum(),
        in.object&65535u,in.object};
    auto draw=menu_world_source_draw(i.geometry,in.part,in.topology,in.palette,in.range);
    auto source=bindings.bind(owner,std::move(draw),slot.pass.vertex_shader(),in.vertex_class,in.constants);
    return Packet(impl_,*sphere,std::move(source),in);
}

EffectLightRawDraw SourceModelEffectLights::Packet::complete()const {
    const auto& i=*owner_;
    const auto& slot=*i.slots.at({light_,shader_,lod_,pass_});
    const auto material=sphere_->complete(i.cache,*slot.authored,i.lights.at(light_),uniforms_);
    auto source=source_.with_constants(source_effect_light_raw_constants(source_.constants(),material));
    auto result=source_effect_light_raw_draw(slot.slot,material,slot.pass,std::move(source),raster_,clip_,fog_);
    result.pstencil_specular=i.materials->specular(shader_,lod_,light_,uniforms_);
    result.pstencil_casts_shadow=pstencil::shadow_casting_part(i.geometry->parts().at(source_.draw().part).type);
    return result;
}

void SourceModelLightBatch::add(std::size_t before,SourceModelEffectLights::Packet packet,
    std::vector<MenuWorldSourceIndexRange> ranges,std::uint32_t identity,std::uint32_t definition,Vec3 position) {
    if(!items_.empty() && before<items_.back().before)throw FormatError("Unordered model light packets");
    items_.push_back({before,std::move(packet),std::move(ranges),identity,definition,position});
    ranges_+=items_.back().ranges.size();
}

std::vector<EffectLightRawDraw> SourceModelLightBatch::complete(std::vector<EffectLightRawDraw> immediate) const {
    if(items_.empty())return immediate;
    return ordered(std::span(immediate));
}

std::vector<EffectLightRawDraw> SourceModelLightBatch::replay(std::span<const EffectLightRawDraw> immediate) const {
    if(items_.empty())return {immediate.begin(),immediate.end()};
    return ordered(immediate);
}

template<class Draw>
std::vector<EffectLightRawDraw> SourceModelLightBatch::ordered(std::span<Draw> immediate) const {
    if(items_.back().before>immediate.size())throw FormatError("Model light packet lost its BSP prefix");
    std::vector<EffectLightRawDraw> output;
    output.reserve(immediate.size()+ranges_);
    std::size_t cursor{};
    const auto append=[&](std::size_t end) {
        while(cursor<end) {
            if constexpr(std::is_const_v<Draw>)output.push_back(immediate[cursor++]);
            else output.push_back(std::move(immediate[cursor++]));
        }
    };
    for(const auto& item:items_) {
        append(item.before);
        auto draw=item.packet.complete();
        draw.light_identity=item.identity;
        draw.light_definition=item.definition;
        draw.point_light_position=item.position;
        // The binding owns this command's vertex class, generation, part
        // and palette. Only the selected indices change between ranges.
        for(std::size_t n=0;n<item.ranges.size();++n) {
            draw.source.set_index_range(item.ranges[n]);
            if(n+1==item.ranges.size())output.push_back(std::move(draw));
            else output.push_back(draw);
        }
    }
    append(immediate.size());
    return output;
}

EffectLightRawDraw SourceModelEffectLights::draw(const SourceModelEffectLightDrawInput& in)const{
    const auto& i=*impl_;
    if(in.object==0xffffffffu)throw FormatError("source model light binding requires its actual object identity");
    const auto found=i.slots.find({in.light,in.shader,in.shader_lod,in.pass});
    if(found==i.slots.end())throw FormatError("selected model light pass was not admitted during preload: light="+
        std::to_string(in.light)+" shader="+std::to_string(in.shader)+" lod="+std::to_string(in.shader_lod)+
        " pass="+std::to_string(in.pass)+" model="+std::to_string(i.geometry->owner_datum())+
        " section="+std::to_string(i.geometry->section())+" part="+std::to_string(in.part)+
        " object="+std::to_string(in.object)+" known_light="+std::to_string(i.lights.contains(in.light)));
    const auto& slot=*found->second;
    const auto completed=slot.sphere.complete(i.cache,*slot.authored,i.lights.at(in.light),in.uniforms);
    const auto constants=source_effect_light_raw_constants(in.constants,completed);
    const MenuWorldSourceOwner owner{MenuWorldSourceOwnerKind::dynamic_object,i.geometry->owner_datum(),
        in.object&65535u,in.object};
    auto draw=menu_world_source_draw(i.geometry,in.part,in.topology,in.palette,in.range);
    auto binding=menu_world_source_binding_class(i.cache,owner,std::move(draw),slot.pass.vertex_shader(),in.vertex_class,constants);
    auto result=source_effect_light_raw_draw(slot.slot,completed,slot.pass,std::move(binding),in.raster,
        in.clip_range,in.fog_parameters);
    result.pstencil_specular=i.materials->specular(in.shader,in.shader_lod,in.light,in.uniforms);
    result.pstencil_casts_shadow=pstencil::shadow_casting_part(i.geometry->parts().at(in.part).type);
    return result;
}
}
