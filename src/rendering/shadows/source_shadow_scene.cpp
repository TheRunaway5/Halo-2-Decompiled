#include "halo2/source_shadow_scene.hpp"
#include "source_shadow_draw_packets.hpp"
#include "source_shadow_material_completion.hpp"
#include "source_shadow_ordered_plan.hpp"
#include "source_shadow_raw_plan_internal.hpp"
#include "source_shadow_root_reads.hpp"
#include "assets/tag_owner_index.hpp"
#include "halo2/source_live_shadow_phase_inputs_tu15.hpp"
#include "halo2/physics_live_world_tu15.hpp"
#include "halo2/source_effect_light_opaque.hpp"
#include "halo2/source_live_model_geometry_tu15.hpp"
#include "halo2/source_live_projected_model_palette_tu15.hpp"
#include "halo2/model_selection.hpp"
#include "halo2/source_transparent_parts.hpp"
#include "halo2/source_shadow_bitmap_frames.hpp"
#include "halo2/source_view_projection.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <map>
#include <mutex>
#include <set>
#include <thread>
#include <tuple>

namespace halo2 {
// The cache library validates immutable pass capsules without a World. Their
// native allocation must be admitted here, in the World-owning systems layer.
static std::uint32_t native_shadow_pass_address(
    PhysicsLiveWorldTu15& world,const Cache& cache,const MenuWorldSourcePass& pass) {
    if(&pass.cache_owner()!=&cache)
        throw FormatError("raw shadow native pass has a foreign Cache owner");
    const auto& expected=pass.implementation_record();
    const auto backing=world.resident_cache_address(cache,pass.implementation_address(),expected.size());
    const auto& memory=world.memory();const auto address=memory.source_address(backing,expected.size());
    if(!std::ranges::equal(memory.view(address,expected.size()),expected))
        throw FormatError("raw shadow native implementation differs from its complete Cache preimage");
    return address;
}
SourceShadowRawPassOwnerTu15 source_shadow_raw_pass_owner_tu15(
    PhysicsLiveWorldTu15& world,const Cache& cache,const MenuWorldSourcePass& pass) {
    const auto address=native_shadow_pass_address(world,cache,pass);
    // Independent callers may supply a temporary or subsequently replace the
    // pass. Give those proofs an immutable snapshot of their own.
    return SourceShadowRawPassOwnerTu15(std::make_shared<const MenuWorldSourcePass>(pass),address);
}
namespace {
bool reference_shadow_collection() {
    static const bool reference=[] {
        const auto* value=std::getenv("HALO2_REFERENCE_SHADOW_COLLECTION");
        return value && *value;
    }();
    return reference;
}
template<class F>decltype(auto) shadow_preload_context(const std::string& context,F&& run) {
    try {return run();}
    catch(const FormatError& error) {throw FormatError("shadow scene preload ["+context+"]: "+error.what());}
    catch(const std::out_of_range& error) {throw std::out_of_range("shadow scene preload ["+context+"]: "+error.what());}
    catch(const std::invalid_argument& error) {throw std::invalid_argument("shadow scene preload ["+context+"]: "+error.what());}
}
std::uint32_t word(const SourceRuntimeMemory& memory,std::uint32_t address) {
    return Bytes(memory.view(address,4)).u32(0);
}
const Tag& bsp_tag(const Cache& cache,std::uint32_t datum) {
    const auto* tag=cache.find_tag({datum},tag_groups::scenario_structure_bsp);
    // Original disc directory rows remain unloaded until the source BSP
    // publisher installs their scenario-mapped physical root. MCC instead
    // retains the complete converted tag allocation before native delivery.
    if(!tag || (cache.is_mcc() && (!tag->address || tag->size<0x160)))
        throw FormatError("shadow scene lacks its complete salted BSP tag owner");
    return *tag;
}
void same_parts(const SourceRuntimeMemory& memory,std::uint32_t resident,
    const SourceBspRangeGeometry& geometry) {
    if(!resident || word(memory,resident)!=geometry.parts.size())
        throw FormatError("shadow scene lost its actual resident part bank");
    if(!geometry.parts.empty() && std::memcmp(memory.view(word(memory,resident+4u),
            geometry.parts.size()*72u).data(),geometry.parts.data(),geometry.parts.size()*72u))
        throw FormatError("shadow scene native parts differ from immutable resources");
}
// Constant animation still needs a separate owner. Bitmap-frame animation is
// completed from this Scene's immutable pass and actual native model below.
void static_pass(const Material& material) {
    const auto& pass=material.passes.at(material.forward_pass_index);
    //17 is this root's completed opacity.22 is the authored constant-one
    //shadow-darkening scalar. All other consumed externs need a new owner.
    if(!pass.state_externs.empty() || !pass.vertex_externs.empty() ||
       std::any_of(pass.pixel_externs.begin(),pass.pixel_externs.end(),
           [](const auto& r){return (r.source!=17 && r.source!=22) || (r.component&7)>=4;}))
        throw FormatError("shadow scene selected an unresolved live material extern");
    const auto& a=material.animation;
    if(a.overlays.empty())return;
    if(pass.template_pass>=a.passes.size())
        throw FormatError("shadow scene animation pass escapes authored metadata");
    const auto range=a.passes[pass.template_pass];
    if(pass.implementation>=range.count() || range.first()+range.count()>a.implementations.size())
        throw FormatError("shadow scene animation implementation escapes authored metadata");
    const auto& impl=a.implementations[range.first()+pass.implementation];
    if(impl.pixel_constants.count() || impl.vertex_constants.count())
        throw FormatError("shadow scene selected animation without its live function owner: material="+
            material.name+" shader="+std::to_string(material.source_shader_datum)+
            " lod="+std::to_string(material.selected_shader_lod)+
            " template_pass="+std::to_string(pass.template_pass)+
            " implementation="+std::to_string(pass.implementation)+
            " bitmap_mappings="+std::to_string(impl.bitmap_transforms.count())+
            " pixel_mappings="+std::to_string(impl.pixel_constants.count())+
            " vertex_mappings="+std::to_string(impl.vertex_constants.count()));
}
void phase_input(const SourceShadowScenePhaseInput& input,unsigned phase) {
    if(!input.controls.depth_clamp || (input.controls.cull!=0 &&
        input.controls.cull!=0x900 && input.controls.cull!=0x901) ||
        input.raster.stencil.enabled || input.raster.source_stencil_mode)
        throw FormatError("shadow scene lacks the fixed phase raster controls");
    const auto &surface_clip=input.controls.surface_clip;
    if(!surface_clip[2] || !surface_clip[3] ||
       surface_clip[0]>std::uint32_t(std::numeric_limits<std::int32_t>::max()) ||
       surface_clip[1]>std::uint32_t(std::numeric_limits<std::int32_t>::max()))
        throw FormatError("shadow scene lacks actual representable SURFACE_CLIP state");
    const std::array<float,2> offset=phase?std::array<float,2>{0,0}:std::array<float,2>{2,550};
    if(input.raster.window_exclusive ||
       std::memcmp(input.raster.depth_factor_offset.data(),offset.data(),sizeof(offset)))
        throw FormatError("shadow scene offset/window differs from the original fixed phase");
    for(float size:input.surface_size)if(!std::isfinite(size) || size<=0)
        throw FormatError("shadow scene lacks actual bound surface/source-AA dimensions");
    for(auto scale:input.raster.surface_scale)if(scale<=0)
        throw FormatError("shadow scene lacks actual source-AA/renderer surface scale");
}
std::set<std::uint32_t> shadow_model_roots(const Cache& cache,
    std::span<const std::uint32_t> models) {
    std::string context="hlmt index";
    return shadow_preload_context(context,[&] {
    std::set<std::uint32_t> roots(models.begin(),models.end());
    if(roots.empty())return roots;
    std::map<std::uint32_t,SourceTagMetadata> retained;
    const auto read=[&](std::uint32_t address,std::size_t extent)->std::span<const std::byte> {
        if(!address || !extent || extent>(std::uint64_t{1}<<32)-address)
            throw FormatError("shadow child metadata has an invalid resident extent");
        const Tag* backing=nullptr;
        for(const auto* candidate:indexed_tag_owners(cache,{.group=tag_groups::model,
            .contains=TagAddressRange{address,extent},.require_address=true,.minimum_size=1})) {
            if(backing && (candidate->address!=backing->address || candidate->size!=backing->size ||
                candidate->group!=backing->group))
                throw FormatError("shadow child metadata has ambiguous resident hlmt backing");
            backing=candidate;
        }
        if(!backing)throw FormatError("shadow child metadata escapes resident hlmt backing");
        auto at=retained.find(backing->datum);
        if(at==retained.end())at=retained.emplace(backing->datum,cache.load_source_tag_metadata(backing->datum)).first;
        const auto& owner=at->second;
        if(owner.group()!="hlmt" || owner.source_address()!=backing->address || owner.size()!=backing->size)
            throw FormatError("shadow child metadata lost its full resident hlmt identity");
        return owner.bytes_at(address,extent);
    };
    std::map<std::uint32_t,std::vector<std::uint32_t>> owners;
    for(const auto& tag:cache.select_tags({.group=tag_groups::model,.require_address=true})) {
        context="hlmt index owner="+std::to_string(tag.datum);
        const auto metadata=cache.load_source_tag_metadata(tag.datum);
        const auto model=Bytes(metadata.bytes_at(metadata.source_address(),8)).u32(4);
        if(model!=0xffffffffu)owners[model].push_back(tag.datum);
    }
    std::vector<std::uint32_t> pending;
    std::set<std::uint32_t> visited;
    const auto include_owner=[&](std::uint32_t owner) {
        if(owner!=0xffffffffu && visited.insert(owner).second)pending.push_back(owner);
    };
    const auto include_mode=[&](std::uint32_t model) {
        if(model==0xffffffffu)return;
        roots.insert(model);
        if(const auto at=owners.find(model);at!=owners.end())
            for(auto owner:at->second)include_owner(owner);
    };
    for(auto model:models)include_mode(model);
    // Common C0790 creates children for every object class. Retain all
    // authored variants before later native/script selection can reach them.
    for(std::size_t next=0;next<pending.size();++next) {
        const auto owner=pending[next];
        context="child owner="+std::to_string(owner);
        const auto metadata=cache.load_source_tag_metadata(owner);
        if(metadata.group()!="hlmt")throw FormatError("shadow scene child owner is not hlmt metadata");
        const Bytes root(metadata.bytes_at(metadata.source_address(),0x58));
        const auto variants=read_tag_block_descriptor(root,0x50);
        const auto owner_context=context+" root="+std::to_string(metadata.source_address());
        context=owner_context+" variants address="+std::to_string(variants.address)+" count="+std::to_string(variants.count);
        const auto extent=variants.extent(0x38,65536);
        // MCC may share complete variant/child arrays across hlmt payloads.
        // Resolve their actual resident owner, retaining its full salted tag.
        const Bytes rows(variants.count?read(variants.address,extent):std::span<const std::byte>{});
        for(unsigned n=0;n<unsigned(variants.count);++n) {
            const auto children=read_tag_block_descriptor(rows,n*0x38u+0x1cu);
            const auto child_context=owner_context+" variant="+std::to_string(n)+" children address="+
                std::to_string(children.address)+" count="+std::to_string(children.count);
            context=child_context;
            const auto extent=children.extent(0x10,65536);
            const Bytes entries(children.count?read(children.address,extent):std::span<const std::byte>{});
            for(unsigned child=0;child<unsigned(children.count);++child) {
                const auto definition=entries.u32(child*0x10u+0xcu);
                if(definition==0xffffffffu)continue;
                context=child_context+" child="+std::to_string(child)+" definition="+std::to_string(definition);
                const auto initial=cache.load_initial_model_definition(definition);
                include_owner(initial.model);
                include_mode(initial.render_model);
            }
        }
    }
    return roots;
    });
}
}
struct SourceShadowScene::Impl {
    const Cache& cache;
    std::size_t bsp_index;
    std::uint32_t bsp_datum,bsp_address;
    struct Section {
        std::shared_ptr<const MenuWorldSourceSection> raw;
        SourceBspRangeGeometry ranges;
        std::uint32_t source_section{};
    };
    using SectionKey=std::tuple<MenuWorldSourceSectionKind,std::uint32_t,unsigned>;
    std::map<SectionKey,Section> sections;
    struct Instance {MenuWorldSourceBspOwner owner;Transform transform;std::uint32_t address;};
    std::vector<Instance> instances;
    std::map<std::uint32_t,Material> shaders;
    using MaterialKey=std::tuple<SourceShadowPhase,std::uint32_t,unsigned,unsigned>;
    struct Slot {
        unsigned material_slot;
        detail::ResidentShadowMaterial material;
        detail::ResidentShadowPass resident_pass;
        bool single_pass;
        Slot(unsigned slot,std::shared_ptr<const SourceShadowMaterial> material,
            MenuWorldSourcePass pass,bool single)
            :material_slot(slot),material(std::move(material)),resident_pass(std::move(pass)),single_pass(single){}
    };
    std::map<MaterialKey,Slot> slots;
    std::vector<SourceShadowRawPlanMaterial> resident;
    SourceShadowModelPartBank model_parts;
    using OrderedPlans=detail::ShadowOrderedPlans<Section,Slot>;
    mutable OrderedPlans ordered_plans;
    // A scene owns immutable sections and shader declarations. Only the
    // input layout is shared across roots, never a live palette or owner.
    mutable MenuWorldSourceBindingCache bindings{cache};
    mutable std::mutex bindings_mutex;

    Impl(const Cache& c,Mesh& mesh,std::size_t bsp,std::span<const std::uint32_t> models)
      :cache(c),bsp_index(bsp),bsp_datum(c.bsps().at(bsp).datum),
       bsp_address(c.is_mcc()?bsp_tag(c,bsp_datum).address:c.bsps().at(bsp).memory_address+16u) {
        std::string context="BSP metadata datum="+std::to_string(bsp_datum);
        shadow_preload_context(context,[&] {
        const auto metadata=cache.load_source_bsp_metadata(bsp);
        // The raw resource APIs retain the legacy chunk-header view. MCC's
        // actual sbsp tag root is separately allocated and relocated; it need
        // not be chunk+16 even when both views describe the same resources.
        const Bytes root(metadata.bytes_at(c.bsps().at(bsp).memory_address+16u,0x160));
        std::set<std::uint32_t> shader_ids,model_shader_ids;
        const auto add=[&](MenuWorldSourceSectionKind kind,std::uint32_t owner,unsigned n,
            std::uint32_t source_section) {
            const SectionKey key{kind,owner,n};if(sections.contains(key))return;
            context="section kind="+std::to_string(unsigned(kind))+" owner="+std::to_string(owner)+
                " index="+std::to_string(n)+" address="+std::to_string(source_section);
            auto raw=std::make_shared<const MenuWorldSourceSection>(kind==MenuWorldSourceSectionKind::render_model?
                load_menu_world_source_model_section(cache,owner,n):
                load_menu_world_source_bsp_section(cache,bsp,kind,n));
            auto ranges=kind==MenuWorldSourceSectionKind::render_model?
                source_model_range_geometry(*raw):source_bsp_range_geometry(*raw);
            for(const auto& part:raw->parts())if(part.shader!=0xffffffffu) {
                shader_ids.insert(part.shader);
                if(kind==MenuWorldSourceSectionKind::render_model)model_shader_ids.insert(part.shader);
            }
            sections.emplace(key,Section{std::move(raw),std::move(ranges),source_section});
        };
        for(unsigned n=0;n<root.u32(0x9c);++n) {
            const auto address=root.u32(0xa0)+n*0xb0u;
            context="BSP cluster="+std::to_string(n)+" address="+std::to_string(address);
            if(Bytes(metadata.bytes_at(address+0x24u,2)).u16(0))
                add(MenuWorldSourceSectionKind::bsp_cluster,bsp_datum,n,address);
        }
        for(unsigned n=0;n<root.u32(0x138);++n) {
            const auto address=root.u32(0x13c)+n*0xc8u;
            context="BSP instance definition="+std::to_string(n)+" address="+std::to_string(address);
            if(Bytes(metadata.bytes_at(address+0x24u,2)).u16(0))
                add(MenuWorldSourceSectionKind::bsp_instance_definition,bsp_datum,n,address);
        }
        for(unsigned n=0;n<root.u32(0x140);++n) {
            const auto address=root.u32(0x144)+n*88u;Transform transform;
            context="BSP instance="+std::to_string(n)+" address="+std::to_string(address);
            std::memcpy(&transform,metadata.bytes_at(address,sizeof(transform)).data(),sizeof(transform));
            instances.push_back({load_menu_world_source_bsp_owner(cache,bsp,n),transform,address});
        }
        // Preload every authored material row as well as referenced raw parts.
        // Unused materials may still have source-selected shadow passes.
        for(unsigned n=0;n<root.u32(0xa4);++n) {
            context="BSP material="+std::to_string(n)+" rows="+std::to_string(root.u32(0xa8));
            const auto shader=Bytes(metadata.bytes_at(root.u32(0xa8)+n*32u+12u,4)).u32(0);
            if(shader!=0xffffffffu)shader_ids.insert(shader);
        }
        context="model child closure";
        for(auto model:shadow_model_roots(cache,models)) {
            context="model metadata datum="+std::to_string(model);
            const auto metadata=cache.load_source_tag_metadata(model);
            if(metadata.group()!="mode")throw FormatError("shadow scene model preload is not mode metadata");
            const Bytes root(metadata.bytes_at(metadata.source_address(),0x68));
            for(unsigned n=0;n<root.u32(0x60);++n) {
                context="model="+std::to_string(model)+" material="+std::to_string(n)+
                    " root="+std::to_string(metadata.source_address())+" rows="+std::to_string(root.u32(0x64));
                const auto shader=Bytes(metadata.bytes_at(root.u32(0x64)+n*32u+12u,4)).u32(0);
                if(shader!=0xffffffffu) {
                    shader_ids.insert(shader);model_shader_ids.insert(shader);
                }
            }
            for(unsigned n=0;n<root.u32(0x24);++n) {
                const auto address=root.u32(0x28)+n*92u;
                context="model="+std::to_string(model)+" section="+std::to_string(n)+" address="+std::to_string(address);
                if(Bytes(metadata.bytes_at(address+4u,2)).u16(0))
                    add(MenuWorldSourceSectionKind::render_model,model,n,address);
            }
        }
        std::map<std::uint32_t,std::vector<std::uint32_t>> layer_banks;
        for(const auto& [key,section]:sections)if(std::get<0>(key)==MenuWorldSourceSectionKind::render_model)
            for(unsigned part=0;part<section.raw->parts().size();++part) {
                const auto shader=section.raw->parts()[part].shader;
                if(shader!=~0u && !layer_banks.contains(shader))
                    layer_banks.emplace(shader,cache.load_source_transparent_shader(shader).template_lod_layers);
                const auto& bytes=section.ranges.parts.at(part);
                const auto type=Bytes(bytes).u16(0);
                model_parts.emplace(std::tuple{std::get<1>(key),std::get<2>(key),part},
                    SourceShadowModelPart{shader,type,shader==~0u?std::vector<std::uint32_t>{}:layer_banks.at(shader)});
            }
        for(auto shader:shader_ids) {
            const auto shader_context="shader="+std::to_string(shader);
            context=shader_context+" authored material";
            const auto at=shaders.emplace(shader,cache.load_material(shader)).first;
            auto& authored=at->second;
            for(unsigned lod=0;lod<authored.lods.size();++lod) {
                authored.selected_shader_lod=lod;
                for(unsigned phase=0;phase<2;++phase) {
                    // Fixed-root168900 clears BSP caster bit2000 at168A39/
                    //168A69. The collector maps it to unit flag4, required
                    // by category2 Generate; BSP shaders only reach Apply.
                    if(!phase && !model_shader_ids.contains(shader))continue;
                    context=shader_context+" lod="+std::to_string(lod)+" phase="+(phase?"Apply":"Generate");
                    const auto kind=phase?SourceShadowPhase::Apply:SourceShadowPhase::Generate;
                    auto materials=prepare_shadow_material(cache,authored,kind,true,false,1.f);
                    for(unsigned n=0;n<materials.size();++n) {
                        const auto layer=phase?11u:10u;
                        const auto& lod_bank=authored.lods.at(lod);
                        if(layer>=lod_bank.layers.count() ||
                           lod_bank.layers.first()+layer>=authored.layers.size())
                            throw FormatError("shadow scene preload layer escapes selected LOD");
                        const auto range=authored.layers[lod_bank.layers.first()+layer];
                        const auto& selected=materials[n].material.passes.at(materials[n].material.forward_pass_index);
                        if(selected.template_pass<range.first() || selected.template_pass-range.first()>=range.count())
                            throw FormatError("shadow scene preload pass escapes selected layer");
                        const auto pass_ordinal=unsigned(selected.template_pass-range.first());
                        context=shader_context+" lod="+std::to_string(lod)+" phase="+(phase?"Apply":"Generate")+
                            " pass="+std::to_string(pass_ordinal);
                        const auto slot=unsigned(mesh.materials.size());
                        // Mesh retains textures for renderer residency. The separate
                        // immutable authored value keeps a stable identity thereafter.
                        mesh.materials.push_back(materials[n].material);
                        auto material=std::make_shared<const SourceShadowMaterial>(std::move(materials[n]));
                        auto pass=load_menu_world_source_pass(cache,shader,{lod,layer,pass_ordinal,phase?4u:0u});
                        const auto pointer=material.get();
                        if(!slots.try_emplace(MaterialKey{kind,shader,lod,pass_ordinal},
                                slot,std::move(material),std::move(pass),materials.size()==1).second)
                            throw FormatError("shadow scene preload duplicated an original pass ordinal");
                        resident.push_back({slot,pointer});
                    }
                }
            }
        }
        });
    }
    const Section& section(const SourceCullDrawUnit& unit)const {
        const auto& u=unit.words;const bool model=u[1]!=0xffffffffu;
        const bool instance=!model && (u[0]&0x1000u);
        const auto kind=model?MenuWorldSourceSectionKind::render_model:instance?
            MenuWorldSourceSectionKind::bsp_instance_definition:MenuWorldSourceSectionKind::bsp_cluster;
        const auto n=instance?instances.at(u[3]>>18&2047u).owner.section:(u[3]>>9&511u);
        const auto at=sections.find({kind,model?u[1]:bsp_datum,n});
        if(at==sections.end())throw FormatError("shadow scene selected a section that was not preloaded: kind="+
            std::to_string(unsigned(kind))+" owner="+std::to_string(model?u[1]:bsp_datum)+
            " section="+std::to_string(n));
        return at->second;
    }
};
struct SourceShadowSealedRoot::Impl {
    // Scene slots are immutable after preload. Pin them while an ordered
    // plan and its batches refer to them, even if admission is abandoned.
    const std::shared_ptr<const SourceShadowScene::Impl> scene;
    const std::thread::id producer=std::this_thread::get_id();
    SourceShadowSceneRoot output;
    std::array<detail::ShadowDrawPackets,2> phases;
    std::optional<detail::ShadowPacketResult> prepared;
    std::array<ShaderVector,12> camera{};
    std::unique_ptr<SourceShadowScene::Impl::OrderedPlans::Root> ordered_plan;
    bool fresh{};
    explicit Impl(std::shared_ptr<const SourceShadowScene::Impl> owner):scene(std::move(owner)){}
};
SourceShadowSealedRoot::SourceShadowSealedRoot(std::shared_ptr<Impl> impl):impl_(std::move(impl)){}
SourceShadowSealedRoot::SourceShadowSealedRoot(SourceShadowSealedRoot&&) noexcept=default;
SourceShadowSealedRoot& SourceShadowSealedRoot::operator=(SourceShadowSealedRoot&&) noexcept=default;
SourceShadowSealedRoot::~SourceShadowSealedRoot()=default;
void SourceShadowSealedRoot::require_producer() const {
    if(!impl_)throw FormatError("shadow root has already been consumed");
    if(impl_->producer!=std::this_thread::get_id())
        throw FormatError("shadow root moved to a different display lane");
}
bool SourceShadowSealedRoot::has_receiver_draws() const {
    require_producer();
    return !impl_->phases[1].empty();
}
SourceShadowRawPlanRoot SourceShadowSceneRoot::view() const {
    return {owner_,uniforms_,command_masks_,casters_,receivers_,model_commands_};
}
SourceShadowScene::SourceShadowScene(const Cache& cache,Mesh& mesh,std::size_t bsp,
    std::span<const std::uint32_t> models):impl_(std::make_shared<Impl>(cache,mesh,bsp,models)){}
SourceShadowScene::~SourceShadowScene()=default;
std::span<const SourceShadowRawPlanMaterial> SourceShadowScene::resident()const{return impl_->resident;}
const SourceShadowModelPartBank& SourceShadowScene::model_parts()const{return impl_->model_parts;}
SourceShadowBitmapFrameOwnerTu15 SourceShadowScene::complete_bitmap_frames(
    PhysicsLiveWorldTu15& world,const MenuWorldSourcePass& pass,
    const MenuWorldSourceOwner& owner,SourceShadowMaterial& completed)const {
    const auto& i=*impl_;const auto& choice=pass.choice();
    if(&pass.cache_owner()!=&i.cache || (choice.layer!=10 && choice.layer!=11))
        throw FormatError("shadow bitmap completion has a foreign Cache or phase owner");
    const auto phase=choice.layer==10?SourceShadowPhase::Generate:SourceShadowPhase::Apply;
    const auto slot=i.slots.find({phase,pass.shader(),choice.shader_lod,choice.pass_in_layer});
    if(slot==i.slots.end())throw FormatError("shadow bitmap completion has no immutable resident pass");
    const auto& authored=slot->second.material.authored();const auto& original=authored.material;
    const auto& selected=original.passes.at(original.forward_pass_index);
    const auto& actual=completed.material;
    if(!source_shadow_raw_pass_owner_tu15(world,i.cache,pass).matches(slot->second.resident_pass.pass(),
            world.memory().source_address(world.resident_cache_address(i.cache,
                pass.implementation_address(),pass.implementation_record().size()),pass.implementation_record().size())) ||
       actual.source_shader_datum!=original.source_shader_datum ||
       actual.selected_shader_lod!=original.selected_shader_lod ||
       actual.forward_pass_index!=original.forward_pass_index || selected.template_pass!=pass.template_pass() ||
       selected.implementation!=choice.implementation || completed.external_targets!=authored.external_targets)
        throw FormatError("shadow bitmap completion changed its immutable selected pass");
    if(owner.kind!=MenuWorldSourceOwnerKind::dynamic_object || !owner.generation ||
       *owner.generation==0xffffffffu || owner.ordinal!=(*owner.generation&65535u))
        throw FormatError("shadow bitmap completion requires its full salted native model owner");
    (void)world.object_body(*owner.generation);
    std::array<std::size_t,4> counts{};
    for(unsigned stage=0;stage<counts.size();++stage) {
        counts[stage]=original.animated_textures[stage].size();
        if(actual.animated_textures[stage].size()!=counts[stage])
            throw FormatError("shadow bitmap completion changed its immutable frame bank");
    }
    const ShaderInput input=[&](std::uint32_t function) {
        // Same original scalar owner as model_build_world and native loop
        // inputs: BCB70 initializes the result, honors the32 override slots,
        // then executes the actual object's authored functions/handlers.
        const auto output=world.prepare_source_call().gp[4]+0x100u;
        auto call=world.prepare_source_call(std::array{*owner.generation,function,output});
        world.run_actual(0xbcb70u,call);
        return Bytes(world.memory().view(output,4)).f32(0);
    };
    completed.material.texture_frames=source_shadow_bitmap_frames(original,input);
    return SourceShadowBitmapFrameOwnerTu15(completed,pass,owner,counts);
}
SourceShadowSceneRoot SourceShadowScene::draw(PhysicsLiveWorldTu15& world,
    const SourceLiveShadowRootTu15& root,const SourceShadowUniforms& uniforms,
    const std::array<SourceShadowScenePhaseInput,2>& inputs)const {
    return draw_with_phase(world,root,uniforms,[&](SourceShadowPhase phase,
        const SourceLiveShadowPassTu15&,unsigned,const SourceShadowMaterial&)->const SourceShadowScenePhaseInput& {
        return inputs[phase==SourceShadowPhase::Apply?1u:0u];
    },[&] {
        std::array<ShaderVector,12> camera;std::copy_n(inputs[0].constants.begin(),camera.size(),camera.begin());return camera;
    },&inputs);
}
SourceShadowSceneRoot SourceShadowScene::draw(PhysicsLiveWorldTu15& world,
    const SourceLiveShadowRootTu15& root,const SourceShadowUniforms& uniforms,
    const SourceLiveShadowPhaseInputsTu15& owner,const RendererTargets::Use& use)const {
    return draw_live(world,root,uniforms,owner,use,nullptr);
}
SourceShadowSealedRoot SourceShadowScene::seal(PhysicsLiveWorldTu15& world,
    const SourceLiveShadowRootTu15& root,const SourceShadowUniforms& uniforms,
    const SourceLiveShadowPhaseInputsTu15& owner,const RendererTargets::Use& use)const {
    auto pending=std::make_shared<SourceShadowSealedRoot::Impl>(impl_);
    pending->output=draw_live(world,root,uniforms,owner,use,pending.get());
    return SourceShadowSealedRoot(std::move(pending));
}
SourceShadowScene::PacketJob::PacketJob(SourceShadowSealedRoot&& root):root_(std::move(root)){}
SourceShadowScene::PacketJob SourceShadowScene::packet_job(SourceShadowSealedRoot root)const {
    root.require_producer();
    if(root.impl_->scene!=impl_)throw FormatError("shadow packet job has a foreign Scene owner");
    if(root.impl_->prepared)throw FormatError("shadow packet job has already been prepared");
    return PacketJob(std::move(root));
}
SourceShadowSealedRoot SourceShadowScene::PacketJob::build() && {
    if(!root_.impl_)throw FormatError("shadow packet job has already been consumed");
    auto& pending=*root_.impl_;
    if(source_shadow_raw_phases_present(pending.output.command_masks_))
        pending.prepared.emplace(pending.phases,pending.output.uniforms_);
    return std::move(root_);
}
SourceShadowScene::PacketJob::Draft::Draft(std::shared_ptr<const SourceShadowSealedRoot::Impl> input)
    :input_(std::move(input)) {
    if(!input_)throw FormatError("shadow packet job has already been consumed");
    if(source_shadow_raw_phases_present(input_->output.command_masks_))
        prepared_.emplace(input_->phases,input_->output.uniforms_);
}
SourceShadowScene::PacketJob::Draft SourceShadowScene::PacketJob::draft() const & {
    return Draft(root_.impl_);
}
SourceShadowSealedRoot SourceShadowScene::PacketJob::adopt(Draft draft) && {
    root_.require_producer();
    if(root_.impl_!=draft.input_)throw FormatError("shadow packet draft belongs to another root");
    if(draft.prepared_)root_.impl_->prepared.emplace(std::move(*draft.prepared_));
    return std::move(root_);
}
SourceShadowSceneRoot SourceShadowScene::finish(SourceShadowSealedRoot sealed)const {
    sealed.require_producer();
    auto& pending=*sealed.impl_;
    if(pending.scene!=impl_)throw FormatError("shadow root has a foreign Scene owner");
    auto& output=pending.output;
    if(!source_shadow_raw_phases_present(output.command_masks_))return std::move(output);
    if(pending.prepared)std::move(*pending.prepared).publish(output.casters_,output.receivers_);
    else {
        std::move(pending.phases[0]).finish(output.casters_,output.uniforms_);
        std::move(pending.phases[1]).finish(output.receivers_,output.uniforms_);
    }
    validate_root(output,pending.camera,pending.fresh);
    if(pending.ordered_plan)impl_->ordered_plans.publish(std::move(pending.ordered_plan));
    return std::move(output);
}
SourceShadowSceneRoot SourceShadowScene::draw_live(PhysicsLiveWorldTu15& world,
    const SourceLiveShadowRootTu15& root,const SourceShadowUniforms& uniforms,
    const SourceLiveShadowPhaseInputsTu15& owner,const RendererTargets::Use& use,
    SourceShadowSealedRoot::Impl* pending)const {
    return draw_with_phase(world,root,uniforms,[&](SourceShadowPhase phase,
        const SourceLiveShadowPassTu15& pass,unsigned vertex_class,
        const SourceShadowMaterial& material)->const SourceShadowScenePhaseInput& {
        if(reference_shadow_collection())
            return owner.phase(use,impl_->cache,phase,pass.pass(),vertex_class,material);
        return owner.phase(use,impl_->cache,phase,pass,vertex_class,material);
    },[&] {return owner.camera(use);},nullptr,pending);
}
SourceShadowSceneRoot SourceShadowScene::draw_with_phase(PhysicsLiveWorldTu15& world,
    const SourceLiveShadowRootTu15& root,const SourceShadowUniforms& uniforms,
    const PhaseProvider& provide,const CameraProvider& provide_camera,
    const std::array<SourceShadowScenePhaseInput,2>* diagnostic_inputs,
    SourceShadowSealedRoot::Impl* pending)const {
    const auto& i=*impl_;SourceShadowSceneRoot output;
    if(root.owner==0xffffffffu || root.route!=SourceLiveShadowRootRouteTu15::projected ||
       !root.frame || !root.uniforms || !root.commands)
        throw FormatError("shadow scene requires a completed original projected root");
    const auto& retained=*root.uniforms;
    if(std::memcmp(uniforms.projection.data(),retained.projection.data(),sizeof(uniforms.projection)) ||
       std::memcmp(uniforms.constants.data(),retained.constants.data(),sizeof(uniforms.constants)) ||
       uniforms.texture_width!=retained.texture_width || uniforms.texture_height!=retained.texture_height ||
       std::bit_cast<std::uint32_t>(uniforms.opacity)!=std::bit_cast<std::uint32_t>(retained.opacity) ||
       std::bit_cast<std::uint32_t>(uniforms.opacity)!=std::bit_cast<std::uint32_t>(root.frame->opacity))
        throw FormatError("shadow scene uniforms changed the completed original root bank");
    output.owner_=root.owner;output.uniforms_=uniforms;
    output.command_masks_={(*root.commands)[1].header[2],(*root.commands)[0].header[2]};
    if(!source_shadow_raw_phases_present(output.command_masks_)) {
        if(root.ordered_draws)for(const auto& phase:*root.ordered_draws)if(!phase.records.empty())
            throw FormatError("shadow scene ordered records precede original command guard");
        return output;
    }
    if(!root.collected || !root.ordered_draws)
        throw FormatError("shadow scene lacks completed original units or ordered descriptors");
    const auto& state=root.collected->state;
    if(state.draw_count>state.units.size() || state.main_prefix>state.draw_count ||
       state.override_count>state.overrides.size() || state.arena.used>512 ||
       root.collected->main_arena.used>512 || root.collected->main_arena_address!=0x557074u ||
       root.collected->secondary_arena_address!=0x559b54u)
        throw FormatError("shadow scene collected bank exceeds original capacities");
    auto& memory=world.memory();
    const auto* scenario=i.cache.find_tag(i.cache.scenario_tag(),tag_groups::scenario);
    if(!scenario || !scenario->address || !scenario->size)
        throw FormatError("shadow scene lacks its actual Cache scenario owner");
    (void)world.resident_cache_address(i.cache,scenario->address,scenario->size);
    // Converted MCC metadata has its own admitted runtime allocation. Resolve
    // immutable cache addresses through that same owner before comparing or
    // reading the live bank, as the ordinary model/resource consumers do.
    const auto resident=[&](std::uint32_t address,std::size_t bytes) {
        if(!i.cache.is_mcc()){(void)memory.view(address,bytes);return address;}
        return memory.source_address(world.resident_cache_address(i.cache,address,bytes),bytes);
    };
    const auto expected_bsp=resident(i.bsp_address,i.cache.is_mcc()?bsp_tag(i.cache,i.bsp_datum).size:0x160u);
    const auto table=word(memory,0x4f0414u);
    const auto tag=std::uint64_t(table)+(i.bsp_datum&65535u)*16u;
    if(!table || tag>0xfffffff0u || world.source_bsp_index()!=i.bsp_index ||
       word(memory,0x4ecc18u)!=expected_bsp || word(memory,std::uint32_t(tag))!=tag_groups::scenario_structure_bsp.value ||
       word(memory,std::uint32_t(tag)+4u)!=i.bsp_datum || word(memory,std::uint32_t(tag)+8u)!=expected_bsp)
        throw FormatError("shadow scene current BSP differs from preloaded immutable owner");
    if(diagnostic_inputs) {
        for(unsigned phase=0;phase<diagnostic_inputs->size();++phase)phase_input((*diagnostic_inputs)[phase],phase);
        if(std::memcmp((*diagnostic_inputs)[0].constants.data(),(*diagnostic_inputs)[1].constants.data(),12*sizeof(ShaderVector)))
            throw FormatError("shadow scene phases do not retain the same actual main camera bank");
    }
    //Active empty roots still execute Generate-clear/filter/Apply. Validate
    //their actual native lease/camera without inventing a selected pass or
    //exposing a phase bank. Inactive command guards already returned above.
    const auto camera=provide_camera();
    struct Completed {
        const SourceShadowMaterial* material{};
        std::optional<SourceShadowBitmapFrameOwnerTu15> frames;
        // The native implementation mapping belongs only to this root,
        // even when its immutable pass is shared by other roots or views.
        std::uint32_t pass_address{};
        unsigned pass_interval{},phase_interval{};
        std::array<const SourceShadowScenePhaseInput*,7> inputs{};
    };
    using CompletedKey=std::tuple<Impl::MaterialKey,unsigned,std::uint32_t,std::uint32_t,std::uint32_t>;
    std::map<CompletedKey,Completed> completed;
    const bool reference=reference_shadow_collection();
    const bool reuse=!reference && !diagnostic_inputs;
    using OrderedPlans=Impl::OrderedPlans;
    auto ordered_plan=reuse && !OrderedPlans::reference()?i.ordered_plans.take(root.owner):nullptr;
    detail::ShadowRootReads reads(state.draw_count,reuse,
        (*root.ordered_draws)[0].records.size()+(*root.ordered_draws)[1].records.size());
    const auto first_interval=reads.interval();
    auto* stats=detail::shadow_collection_stats();
    const auto model_owner=[&](detail::ShadowRootReads::Unit& current,std::uint32_t context) {
        if(!current.object) {
            const auto object=word(memory,context);
            (void)world.object_body(object);
            current.object=object;
        } else if(stats)++stats->object_hits;
        return *current.object;
    };
    for(unsigned phase=0;phase<2;++phase) {
        const auto kind=phase?SourceShadowPhase::Apply:SourceShadowPhase::Generate;
        const auto& ordered=(*root.ordered_draws)[phase];
        const auto& bank=(*root.commands)[phase?0:1];
        const auto address=phase?0x4ce280u:0x4ce298u,capacity=phase?1024u:512u;
        if(bank.address!=address || bank.header[0]!=capacity || bank.header[1]!=bank.commands.size() ||
           bank.header[1]>capacity || bank.header[3]>bank.header[1] || ordered.owner!=root.owner ||
           ordered.phase!=kind || ordered.bank!=address || ordered.category!=(phase?1u:2u) ||
           ordered.layer!=(phase?11u:10u) || ordered.capacity!=2560 || ordered.records.size()>ordered.capacity)
            throw FormatError("shadow scene phase bank differs from its original ordered owner");
        // The validated command bank is dense. Unowned entries must still
        // reject a descriptor that tries to mark one as a model command.
        std::array<unsigned,1024> model_command_indices;
        if(ordered_plan)ordered_plan->phases[phase].resize(ordered.records.size());
        if(phase) {
            std::fill_n(model_command_indices.begin(),bank.commands.size(),~0u);
            if(ordered_plan)ordered_plan->models.resize(bank.commands.size()-bank.header[3]);
        }
        if(phase)for(unsigned index=bank.header[3];index<bank.commands.size();++index) {
            const auto& command=bank.commands[index];const auto unit_index=command[3]>>8&65535u;
            if(unit_index>=state.draw_count)throw FormatError("shadow model part command escaped actual unit bank");
            const auto& unit=state.units[unit_index];const auto& u=unit.words;
            if(u[1]==~0u || state.override_slots[unit_index]!=255)continue;
            const auto section=u[3]>>9&511u,part=command[3]&255u,lod=command[5]>>8&255u;
            const OrderedPlans::ModelKey selected{u[1],section,command};
            auto* prior=ordered_plan?&ordered_plan->models[index-bank.header[3]]:nullptr;
            if(stats)++stats->planned_models;
            if(prior && *prior==selected) {
                if(stats)++stats->model_reuses;
            } else {
                const auto& authored=i.model_parts.at({u[1],section,part});
                if(command[0]!=0x4cbe0u || command[1]!=0x4d0a0u || command[2]!=authored.shader ||
                   lod>=authored.template_lod_layers.size() || command[4]!=authored.template_lod_layers[lod])
                    throw FormatError("shadow model command lost its authored shader/template-LOD layers");
                if(prior)*prior=selected;
            }
            const auto owner=model_owner(reads.unit(unit_index),u[4]);
            model_command_indices[index]=unsigned(output.model_commands_.size());
            output.model_commands_.push_back({owner,u[1],section,part,command[2],lod,command[4],false});
        }
        auto& draws=phase?output.receivers_:output.casters_;
        auto* packets=pending?&pending->phases[phase]:nullptr;
        if(packets)packets->reserve(ordered.records.size());
        else draws.reserve(ordered.records.size());
        detail::ShadowPhaseConstants phase_constants(uniforms);
        for(unsigned ordinal=0;ordinal<ordered.records.size();++ordinal) {
            const auto& descriptor=ordered.records[ordinal];const auto command_index=descriptor[0]&65535u;
            if(command_index<bank.header[3] || command_index>=bank.commands.size())
                throw FormatError("shadow scene descriptor escapes its actual command interval");
            const auto& command=bank.commands[command_index];const auto unit_index=command[3]>>8&65535u;
            if(unit_index>=state.draw_count || state.override_slots[unit_index]!=255)
                throw FormatError("shadow scene unit or shader override has no admitted owner");
            const auto& unit=state.units[unit_index];const auto& u=unit.words;
            if(!(u[0]&1u))throw FormatError("shadow scene command consumes an unadmitted original unit");
            auto* prepared_draw=ordered_plan?&ordered_plan->phases[phase][ordinal]:nullptr;
            const auto draw_key=OrderedPlans::Draw::key(unit,command);
            const bool planned=prepared_draw && prepared_draw->matches(draw_key);
            if(stats){++stats->planned_draws;if(planned)++stats->draw_reuses;}
            const auto& section=planned?*prepared_draw->section:i.section(unit);
            const bool model=u[1]!=0xffffffffu;
            const bool instance=!model && (u[0]&0x1000u);
            const auto part=command[3]&255u;
            if(!planned && (part>=section.raw->parts().size() || section.raw->parts()[part].shader!=command[2]))
                throw FormatError("shadow scene selected a missing part or unowned shader override");
            auto& current=reads.unit(unit_index);
            auto& owner=current.owner;auto& palette=current.palette;
            if(current.geometry) {
                if(stats)++stats->geometry_hits;
            } else if(model) {
                const auto salted_owner=model_owner(current,u[4]);
                owner={MenuWorldSourceOwnerKind::dynamic_object,u[1],salted_owner&65535u,salted_owner};
                if(reference) {
                    const auto live=source_live_model_command_geometry_tu15(world,unit);
                    if(!live.geometry.resident || live.geometry.parts!=section.ranges.parts)
                        throw FormatError("shadow scene live model parts differ from preloaded resources");
                    palette=source_live_model_palette_rows_tu15(world,unit,live);
                } else palette=source_live_shadow_model_palette_tu15(memory,unit,section.ranges.parts);
            } else {
                const auto native_section=resident(section.source_section,instance?0xc8u:0xb0u);
                same_parts(memory,word(memory,native_section+0x50u),section.ranges);
                if(instance) {
                    const auto n=u[3]>>18&2047u;const auto& actual=i.instances.at(n);
                    if(u[7]!=resident(actual.address,88) || std::memcmp(memory.view(u[7],sizeof(Transform)).data(),
                            &actual.transform,sizeof(Transform)))
                        throw FormatError("shadow scene instance lost its actual source transform");
                    owner={MenuWorldSourceOwnerKind::bsp_instance,i.bsp_datum,n,{}};
                    palette.push_back(actual.owner.rows);
                } else owner={MenuWorldSourceOwnerKind::bsp_cluster,i.bsp_datum,u[3]>>9&511u,{}};
            }
            current.geometry=true;
            const Impl::MaterialKey key{kind,command[2],command[5]>>8&255u,command[5]&255u};
            const auto* slot=planned?prepared_draw->slot:nullptr;
            if(!slot) {
                const auto found=i.slots.find(key);
                if(found==i.slots.end())throw FormatError("shadow scene selected a pass that was not preloaded");
                slot=&found->second;
                if(prepared_draw)prepared_draw->select(draw_key,section,*slot);
            }
            // Empty filtered descriptors still own a source binding. Validate
            // their command identity even though no nonempty GPU range follows.
            const auto& pass=slot->resident_pass.pass();
            const bool animated=slot->material.animated();
            const CompletedKey completed_key{key,animated?unsigned(owner.kind):0u,
                animated?owner.scope_datum:0xffffffffu,animated?owner.ordinal:0xffffffffu,
                animated?owner.generation.value_or(0xffffffffu):0xffffffffu};
            auto& bound=completed[completed_key];
            if(reuse) {
                if(bound.pass_interval!=reads.interval()) {
                    bound.pass_address=native_shadow_pass_address(world,i.cache,pass);
                    bound.pass_interval=reads.interval();
                } else if(stats)++stats->pass_hits;
                if(stats)++stats->shared_passes;
            }
            auto pass_owner=reuse?
                SourceShadowRawPassOwnerTu15(slot->resident_pass.share(),bound.pass_address):
                source_shadow_raw_pass_owner_tu15(world,i.cache,pass);
            if(command[0]!=0x4cbe0u || command[1]!=0x4d0a0u ||
               !(command[4]&(1u<<(phase?11u:10u))) ||
               (descriptor[0]>>16)!=(command[2]&65535u) ||
               (descriptor[1]&255u)!=(phase?4u:0u) ||
               (descriptor[1]>>8&255u)!=((u[3]>>29)<=1?1u:2u) ||
               ((u[3]>>29)!=0 && descriptor[3]!=((u[3]>>9&511u)|((u[1]&65535u)<<11))) ||
               !pass_owner.matches(pass,descriptor[4]) || descriptor[5]!=u[4])
                throw FormatError("shadow scene original descriptor/command identity changed");
            if(!bound.material) {
                // A multi-pass layer must still complete every sibling, even
                // if the command names only one of its implementations.
                std::shared_ptr<const SourceShadowMaterial> material;
                std::optional<SourceShadowBitmapFrameOwnerTu15> frames;
                if(!reference && slot->single_pass)
                    material=slot->material.complete(uniforms.opacity);
                if(!material) {
                    if(auto* stats=detail::shadow_collection_stats())++stats->full;
                    auto authored=i.shaders.at(command[2]);authored.selected_shader_lod=command[5]>>8&255u;
                    auto values=prepare_shadow_material(i.cache,authored,kind,true,false,uniforms.opacity);
                    const auto& expected=slot->material.authored().material;
                    const auto& expected_pass=expected.passes.at(expected.forward_pass_index);
                    const auto selected=std::find_if(values.begin(),values.end(),[&](const auto& value) {
                        const auto& m=value.material;const auto& pass=m.passes.at(m.forward_pass_index);
                        return pass.template_pass==expected_pass.template_pass && pass.implementation==expected_pass.implementation;
                    });
                    if(selected==values.end())throw FormatError("shadow scene selected pass disappeared during completion");
                    auto fresh=std::make_shared<SourceShadowMaterial>(std::move(*selected));
                    if(animated) {
                        static_pass(fresh->material);
                        // The only callback into the live executor in this
                        // walk is BCB70. Keep this descriptor's captured
                        // rows and pass, then validate all future live reads
                        // and the phase camera again after its return.
                        reads.source_call();
                        if(stats)++stats->source_calls;
                        frames=complete_bitmap_frames(world,pass,owner,*fresh);
                    }
                    material=std::move(fresh);
                }
                if(!animated) {
                    static_pass(material->material);
                    (void)source_shadow_bitmap_frames(material->material,[](std::uint32_t)->float {
                        throw FormatError("shadow bitmap function lost its actual native model owner");
                    });
                }
                output.materials_.push_back(std::move(material));
                bound.material=output.materials_.back().get();bound.frames=std::move(frames);
            }
            const auto* material=bound.material;
            const auto vertex_class=descriptor[2]&65535u;
            if(bound.phase_interval!=reads.interval()) {
                bound.inputs.fill(nullptr);
                bound.phase_interval=reads.interval();
            }
            const auto* prepared=reuse && vertex_class<bound.inputs.size()?bound.inputs[vertex_class]:nullptr;
            if(!prepared) {
                static_pass(material->material);
                prepared=&provide(kind,slot->resident_pass.selected(),vertex_class,*material);
                phase_input(*prepared,phase);
                if(std::memcmp(camera.data(),prepared->constants.data(),sizeof(camera)))
                    throw FormatError("shadow scene selected phases changed the actual main camera bank");
                if(vertex_class<bound.inputs.size())bound.inputs[vertex_class]=prepared;
            } else if(stats)++stats->phase_hits;
            const auto& input=*prepared;
            std::optional<SourceShadowRawEntryOwnerTu15> entry;
            auto clip_range=input.clip_range;
            // c18..36 and c40..48 are disjoint from the optional entry c0..3.
            // Populate both in the same owned constant bank.
            auto& constants=phase_constants.prepare(input.constants,*material,reuse?reads.interval():0u);
            if(u[0]&0x800u) {
                //4D630's EAX0/BL1 selects the same completed submitting
                // projection as12D30's normal entry, then stores all16
                // ordered products before multiplying each stored float.
                // Reuse that authenticated arithmetic, not a second matrix
                // construction or a scale of an already transformed vertex.
                SourceViewProjectionBank projection;
                std::memcpy(&projection,memory.view(0x4c6634u,sizeof(projection)).data(),sizeof(projection));
                const auto distance=std::bit_cast<float>(word(memory,0x491e7cu));
                const auto ordinary=source_view_shader_constants(projection,distance,false);
                if(!memory.is_read_only(0x44a8a0u,4) || word(memory,0x44a8a0u)!=0x3e19999au ||
                   std::memcmp(ordinary.data(),input.constants.data(),sizeof(ordinary)))
                    throw FormatError("Shadow per-entry projection lost its actual main bank or authenticated44A8A0 operand");
                const auto foreground=source_view_shader_constants(projection,distance,true);
                std::copy_n(foreground.begin(),4,constants.begin());
                clip_range[2]=source_shadow_raw_entry_minimum_w_tu15(clip_range[2],
                    std::bit_cast<float>(word(memory,0x44a8a0u)));
                std::array<ShaderVector,12> current;std::copy_n(constants.begin(),12,current.begin());
                entry=SourceShadowRawEntryOwnerTu15(kind,u,camera,current,clip_range);
            }
            // Construct the owned raw resource/class/palette binding first.
            // This is native raw admission, never an invented1CAA0 return.
            const auto topology=(u[0]&0x200u) && !(section.raw->parts()[part].flags&8u)?
                MenuWorldSourceTopology::triangle_strip:MenuWorldSourceTopology::triangle_list;
            auto whole=model || instance?menu_world_source_draw(section.raw,part,topology,palette):
                menu_world_source_cluster_draw(section.raw,part,topology);
            const auto shader=pass.vertex_shader();
            auto whole_binding=[&] {
                if(reference)return menu_world_source_binding_class(i.cache,owner,std::move(whole),
                    shader,vertex_class,constants);
                const std::lock_guard lock(i.bindings_mutex);
                return i.bindings.bind(owner,std::move(whole),shader,vertex_class,constants);
            }();
            const SourceBspRangeArena* arena=&root.collected->main_arena;
            auto arena_address=root.collected->main_arena_address;
            if((u[0]&0x40u) && u[5] && section.ranges.subpart_count) {
                const auto contains=[&](std::uint32_t base) {
                    return base && u[5]>=base && std::uint64_t(u[5])<std::uint64_t(base)+2048u && !((u[5]-base)&3u);
                };
                const bool main=contains(root.collected->main_arena_address),
                    secondary=contains(root.collected->secondary_arena_address);
                if(main==secondary)throw FormatError("shadow scene mask has no unique main/secondary arena owner");
                if(secondary){arena=&state.arena;arena_address=root.collected->secondary_arena_address;}
            }
            SourceOpaquePartRanges transient;
            bool range_hit=false;
            if(!prepared_draw)
                transient=source_effect_light_part_ranges(unit,section.ranges,part,*arena,arena_address);
            const auto& ranges=prepared_draw?prepared_draw->resolve(unit,*arena,arena_address,range_hit):transient;
            if(stats && range_hit)++stats->range_reuses;
            bool submitted=false;
            SourceShadowRawCommandTu15 proof{kind,root.owner,address,phase?1u:2u,phase?11u:10u,
                ordinal,unit_index,descriptor,command,u,owner};
            proof.native_pass_owner=std::move(pass_owner);
            if(packets && !reference && ranges.topology==topology) {
                submitted=packets->append(slot->material_slot,*material,pass,
                    std::move(whole_binding),std::move(proof),input,clip_range,bound.frames,entry,ranges.ranges);
            } else for(const auto& range:ranges.ranges) {
                if(!range.count)continue;
                // Every filtered range belongs to this same admitted part.
                // Keep the range checks and the original independent bind
                // if the range producer selected a different topology.
                const bool last=&range==&ranges.ranges.back();
                auto binding=last?std::move(whole_binding):whole_binding;
                if(reference || ranges.topology!=topology) {
                    auto raw=model || instance?menu_world_source_draw(section.raw,part,ranges.topology,palette,range):
                        menu_world_source_cluster_draw(section.raw,part,ranges.topology,range);
                    if(!raw.triangle_count())continue;
                    binding=menu_world_source_binding_class(i.cache,owner,std::move(raw),shader,vertex_class,constants);
                } else {
                    binding.set_index_range(range);
                    if(!binding.draw().triangle_count())continue;
                }
                if(packets)packets->append(slot->material_slot,*material,pass,
                    std::move(binding),last?std::move(proof):proof,input,clip_range,bound.frames,entry);
                else draws.push_back(source_shadow_raw_draw(slot->material_slot,*material,pass,
                        std::move(binding),last?std::move(proof):proof,uniforms,input.controls,input.raster,
                        clip_range,input.fog_parameters,input.surface_size,bound.frames,entry));
                submitted=true;
            }
            if(!submitted) {
                ++output.empty_descriptors_;
                if(phase && model)output.model_commands_.at(model_command_indices.at(command_index)).empty_ranges=true;
            }
        }
    }
    const bool fresh=reuse && reads.interval()==first_interval;
    if(pending) {
        pending->camera=camera;
        pending->fresh=fresh;
        pending->ordered_plan=std::move(ordered_plan);
    } else {
        validate_root(output,camera,fresh);
        if(ordered_plan)i.ordered_plans.publish(std::move(ordered_plan));
    }
    return output;
}
void SourceShadowScene::validate_root(const SourceShadowSceneRoot& output,
    const std::array<ShaderVector,12>& camera,bool fresh) const {
    const auto view=output.view();SourceShadowRawPlan plan;
    plan.camera=camera;plan.roots=std::span(&view,1);
    // source_shadow_raw_draw checked every draw as it was emitted. If the
    // root remained private and no bitmap callback ran, only the cross-draw,
    // root, camera and residency joins remain. Published plans still undergo
    // the complete independent validation before recording.
    if(fresh)detail::ShadowScenePlanChecks::validate_new_root(plan,impl_->resident);
    else (void)validate_source_shadow_raw_plan(plan,impl_->resident);
}
} // namespace halo2
