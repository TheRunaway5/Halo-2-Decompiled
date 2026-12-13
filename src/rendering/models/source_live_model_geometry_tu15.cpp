#include "halo2/model_section_index.hpp"
#include "halo2/source_live_model_geometry_tu15.hpp"
#include "halo2/source_live_projected_model_palette_tu15.hpp"
#include "halo2/physics_live_world_tu15.hpp"
#include "halo2/source_prt.hpp"
#include "halo2/source_dynamic_model_shaders.hpp"
#include "halo2/model.hpp"
#include "halo2/model_skin_submission.hpp"
#include "model_skin_vertices.hpp"
#include "model_frame_pose_cache.hpp"
#include "retained_model_draws.hpp"
#include <algorithm>
#include <bit>
#include <cstring>
#include <cstdlib>

namespace halo2 {
namespace {
std::vector<Vertex> selected_vertices(std::uint32_t owner,unsigned lod,
    const RenderModel& model,std::span<const Transform> nodes,std::span<const unsigned> sections,
    const SourceLiveModelPoseProviderTu15& provide_pose,bool materialize) {
    if(nodes.size()!=model.bones.size())throw FormatError("posed model world bank count changed");
    if(model.skin.size()!=model.mesh.vertices.size())throw FormatError("invalid model skin mapping");
    std::vector<Vertex> owned_pose;
    std::span<const Vertex> posed;
    const auto *scalar=std::getenv("HALO2_REFERENCE_SCALAR_SKINNING");
    const auto *verify=std::getenv("HALO2_VERIFY_SIMD_SKINNING");
    if(provide_pose && !(scalar && *scalar) && !(verify && *verify))
        posed=provide_pose(owner,lod,model,nodes);
    else {owned_pose=skin_model_world_nodes(model,nodes);posed=owned_pose;}
    if(posed.size()!=model.mesh.vertices.size())
        throw FormatError("Selected WORLD pose provider lost its complete model vertex bank");
    std::vector<Vertex> vertices;
    // Count selected ordinals before appending. A collector may repeat or
    // reorder sections, so the full pose size isn't an allocation bound.
    if(!sections.empty()) {
        const auto index=model_section_index(model);
        std::size_t count{};
        bool ordered=true;
        for(const auto section:sections) {
            const auto ids=index->section(section);
            if(ids.empty())throw FormatError("Third-person collector selected an unprepared original section");
            if(ids.size()>vertices.max_size()-count)
                throw FormatError("Third-person collector exceeded its vertex bank");
            // Ordinals within a section are strictly increasing.
            ordered=ordered && ids.front()==count && ids.back()==count+ids.size()-1;
            count+=ids.size();
        }
        static const bool verify_index=[] {
            const auto* value=std::getenv("HALO2_VERIFY_SECTION_INDEX");return value && *value;
        }();
        if(!materialize && !verify_index)return {};
        if(ordered && !verify_index) {
            if(!owned_pose.empty()) {
                owned_pose.resize(count);
                return owned_pose;
            }
            return {posed.begin(),posed.begin()+count};
        }
        vertices.reserve(count);
    }
    for(auto section:sections)
        if(!model_section_select(model,posed,section,vertices))
            throw FormatError("Third-person collector selected an unprepared original section");
    return vertices;
}
}
std::vector<Vertex> source_live_model_selected_vertices_tu15(std::uint32_t owner,unsigned lod,
    const RenderModel& model,std::span<const Transform> nodes,std::span<const unsigned> sections,
    const SourceLiveModelPoseProviderTu15& provide_pose) {
    return selected_vertices(owner,lod,model,nodes,sections,provide_pose,true);
}
void validate_selected_model_pose(std::uint32_t owner,unsigned lod,const RenderModel& model,
    std::span<const Transform> nodes,std::span<const unsigned> sections,
    const SourceLiveModelPoseProviderTu15& provide_pose) {
    (void)selected_vertices(owner,lod,model,nodes,sections,provide_pose,false);
}
namespace {
bool admit_model_base(const SourceLiveModelBaseDrawTu15& draw,std::uint32_t owner,
    std::uint32_t definition,std::uint32_t render_model,unsigned lod,
    std::span<const RenderModel,6> lods,std::span<const Transform> nodes) {
    if(draw.object!=owner || draw.definition!=definition)
        throw FormatError("source unit base lost its full owner/definition identity");
    if(draw.unit.words[1]!=render_model || draw.lighting_class!=2 ||
       draw.override_slot!=255 || !(draw.unit.words[0]&1u))return false;
    if(draw.lod>=6)throw FormatError("source unit base selected a LOD outside its six banks");
    if(draw.lod!=lod)throw FormatError("source unit base changed LOD within one completed owner");
    if(nodes.size()!=lods[lod].bones.size())
        throw FormatError("source unit base lacks its completed render WORLD hierarchy");
    return true;
}
}
std::shared_ptr<const ModelBaseVertices> RetainedModelDraws::select(ModelFramePoseCache& frame,
    std::uint32_t owner,std::uint32_t definition,std::uint32_t render_model,
    std::span<const SourceLiveModelBaseDrawTu15> input,std::span<const RenderModel,6> lods,
    const SourceDynamicModelShaders& programs,std::span<const Transform> nodes,const SourceModelShaderView& view,
    unsigned material_base) {
    if(input.empty() || nodes.empty())return {};
    const auto lod=input.front().lod;
    std::shared_ptr<const ModelSectionIndex> index;
    std::span<const Vertex> pose;
    std::vector<Draw> selected;selected.reserve(input.size());
    std::size_t count=0;
    for(const auto& draw:input) {
        if(!admit_model_base(draw,owner,definition,render_model,lod,lods,nodes))return {};
        if(!index) {
            pose=frame.update(owner,lod,lods[lod],nodes);
            if(pose.size()!=lods[lod].mesh.vertices.size())
                throw FormatError("source unit pose provider lost its complete model vertex bank");
            index=model_section_index(lods[lod]);
        }
        const auto section=draw.unit.words[3]>>9&511u;
        const auto ids=index->section(section);
        if(ids.empty())return {};
        count+=ids.size();
        // Always run this view's shader decisions, even for a stationary
        // object. Only the resulting ordered material bindings are reusable.
        auto slots=programs.select_parts({0,draw.coverage},view);
        selected.push_back({section,source_shader_instance_stipple_level(std::uint8_t(draw.unit.words[6]>>16)),
            std::move(slots)});
    }
    auto& slot=frame.poses_.at({owner,lod});
    const auto& previous=slot.selection;
    if(previous && previous->publication==slot.publication() && previous->shaders==&programs &&
       previous->material_base==material_base && previous->draws==selected)return previous;

    auto result=std::make_shared<RetainedModelDraws>();
    result->material_base=material_base;
    result->vertices.reserve(count);result->ordinals.reserve(count);
    for(const auto& draw:selected) {
        SourceDynamicModelShaders::PartLookup lookup{programs.parts_,draw.slots};
        for(const auto id:index->section(draw.section)) {
            const auto material=lookup(pose[id]);
            if(material==0xffffffffu)continue;
            auto& vertex=result->vertices.emplace_back(pose[id]);
            vertex.material=material+material_base;vertex.source_stipple_level=draw.stipple;
            result->material_runs.append(vertex.material);
            result->ordinals.push_back(id);
        }
    }
    if(result->vertices.empty())return {};
    result->material_runs.publish(result->vertices);
    result->draws=std::move(selected);result->publication=slot.publication();result->shaders=&programs;
    slot.selection=result;
    return result;
}
std::optional<std::vector<Vertex>> source_live_model_base_vertices_tu15(
    std::uint32_t owner,std::uint32_t definition,std::uint32_t render_model,
    std::span<const SourceLiveModelBaseDrawTu15> draws,std::span<const RenderModel,6> lods,
    const SourceDynamicModelShaders& shaders,std::span<const Transform> nodes,
    const SourceModelShaderView& view,const SourceLiveModelPoseProviderTu15& provide_pose,
    std::shared_ptr<const ModelSkinGeometry>* deferred_skin,
    const SourceLiveModelDeferredPoseProviderTu15& provide_deferred,
    std::vector<std::uint32_t>* source_ordinals) {
    if(deferred_skin)deferred_skin->reset();
    if(source_ordinals)source_ordinals->clear();
    if(draws.empty() || nodes.empty())return std::nullopt;
    std::shared_ptr<ModelSkinGeometry> gpu;
    std::vector<Vertex> owned_pose;
    std::span<const Vertex> posed;
    std::shared_ptr<const ModelSectionIndex> index;
    const auto* reference=std::getenv("HALO2_REFERENCE_COPY_MODEL_SECTIONS");
    const auto* verify=std::getenv("HALO2_VERIFY_SECTION_INDEX");
    const bool gather=(reference && *reference) || (verify && *verify);
    std::vector<Vertex> result;
    for(const auto& draw:draws) {
        if(!admit_model_base(draw,owner,definition,render_model,draws.front().lod,lods,nodes))return std::nullopt;
        const auto& model=lods[draw.lod];
        if(!index) {
            // The guard above admits exactly one LOD for this complete owner.
            if(deferred_skin) {
                ModelSkinWorldPose owned;
                ModelSkinWorldPoseView prepared;
                if(provide_deferred)prepared=provide_deferred(owner,draw.lod,model,nodes);
                else {
                    owned=model_skin_world_pose(model,nodes,true);
                    prepared={owned.vertices,owned.palette,owned.gpu};
                }
                if(prepared.gpu) {
                    gpu=std::make_shared<ModelSkinGeometry>();
                    gpu->owner=owner;gpu->definition=definition;gpu->render_model=render_model;
                    gpu->lod=draw.lod;gpu->palette.assign(prepared.palette.begin(),prepared.palette.end());
                    // model_skin_world_pose admitted the whole local bank with
                    // this palette; selection below only filters and sets materials.
                    gpu->arithmetic_admitted=true;
                }
                if(provide_deferred)posed=prepared.vertices;
                else {owned_pose=std::move(owned.vertices);posed=owned_pose;}
            } else if(provide_pose)posed=provide_pose(owner,draw.lod,model,nodes);
            else {owned_pose=skin_model_world_nodes(model,nodes);posed=owned_pose;}
            if(posed.size()!=model.mesh.vertices.size())
                throw FormatError("source unit pose provider lost its complete model vertex bank");
            index=model_section_index(model);
            // Reserve for the actual draws, including repeated sections.
            // Owner, LOD and material validation still run in draw order.
            std::size_t extent=0;
            for(const auto& entry:draws)extent+=index->section(entry.unit.words[3]>>9&511u).size();
            result.reserve(extent);
            if(source_ordinals)source_ordinals->reserve(extent);
            if(gpu) {gpu->source_vertices.reserve(extent);gpu->bindings.reserve(extent);}
        }
        const auto section=draw.unit.words[3]>>9&511u;
        const auto ordinals=index->section(section);
        const auto first=result.size();
        auto* selected=gpu?&gpu->source_vertices:source_ordinals;
        const SourceModelShaderCollector collector{0,draw.coverage};
        if(!gather && !ordinals.empty() && ordinals.back()-ordinals.front()==ordinals.size()-1) {
            // Dense sections can be filtered directly from the immutable
            // complete pose. Append only the accepted shader parts.
            const auto run=posed.subspan(ordinals.front(),ordinals.size());
            std::optional<SourceDynamicModelShaders::SelectedOrdinals> ids;
            if(selected)ids.emplace(ordinals,*selected);
            shaders.append_selected(result,run,collector,view,0,ids);
        } else {
            std::vector<Vertex> vertices;
            std::vector<std::uint32_t> ids;
            if(!model_section_select(model,posed,section,vertices,selected?&ids:nullptr))return std::nullopt;
            if(selected) {
                shaders.select_indexed(vertices,ids,collector,view);
                selected->insert(selected->end(),ids.begin(),ids.end());
            } else shaders.select(vertices,collector,view);
            result.insert(result.end(),vertices.begin(),vertices.end());
        }
        const auto stipple=source_shader_instance_stipple_level(std::uint8_t(draw.unit.words[6]>>16));
        for(auto& vertex:std::span(result).subspan(first))vertex.source_stipple_level=stipple;
        if(gpu) {
            const auto ids=std::span(gpu->source_vertices).subspan(first);
            for(const auto ordinal:ids)gpu->bindings.push_back(model.skin.at(ordinal));
            if(source_ordinals)source_ordinals->insert(source_ordinals->end(),ids.begin(),ids.end());
        }
    }
    if(result.empty())return std::nullopt;
    if(gpu) {gpu->vertices=result;*deferred_skin=std::move(gpu);}
    return result;
}
namespace {
struct Reader {
    SourceRuntimeMemory& memory;
    template<class T>T get(std::uint32_t at)const {
        T value;const auto bytes=memory.view(at,sizeof(T));
        std::memcpy(&value,bytes.data(),sizeof(T));return value;
    }
    std::uint32_t word(std::uint32_t p)const{return get<std::uint32_t>(p);}
    std::uint32_t model(const SourceCullDrawUnit& unit)const {
        const auto id=unit.words[1];
        if(id==0xffffffffu)throw FormatError("live model geometry requires a model draw unit");
        const auto row=word(0x4f0414u)+(id&65535u)*16u;
        if(word(row)!=0x6d6f6465u || word(row+4u)!=id)
            throw FormatError("live model geometry lost its full render-model identity");
        return word(row+8u);
    }
    std::uint32_t section(std::uint32_t model,const SourceCullDrawUnit& unit)const {
        const auto index=(unit.words[3]>>9)&511u;
        if(index>=word(model+0x24u))throw FormatError("live model section escapes its actual owner");
        return word(model+0x28u)+index*92u;
    }
};
}
std::vector<Vertex> source_live_model_collector_vertices_tu15(PhysicsLiveWorldTu15& world,
    const SourceObjectDrawCollector& collector,unsigned ordinal,const RenderModel& model,
    std::span<const Transform> presented_nodes) {
    const Bytes c(collector.bytes);const auto count=std::bit_cast<std::int16_t>(c.u16(0x166u));
    if(count<0 || count>5 || ordinal>=unsigned(count) || c.u16(0x168u)>=6 ||
        std::to_integer<unsigned>(c.slice(0x16cu,1).front()))
        throw FormatError("Secondary native palette requires a completed WORLD collector row");
    const auto regions=c.u32(0x18u+ordinal*4u);
    if(regions>16 || model.skin.size()!=model.mesh.vertices.size())
        throw FormatError("Secondary native palette lost its prepared region/skin bank");
    if(!presented_nodes.empty()) {
        // The primary draw already sampled this complete WORLD hierarchy.
        // Retain the native collector's current sections/LOD, but materialize
        // them from that same bank so secondary rays see the presented pose.
        std::vector<unsigned> sections;
        for(unsigned region=0;region<regions;++region) {
            const auto section=std::to_integer<unsigned>(c.slice(0x75u+ordinal*16u+region,1).front());
            if(section!=255)sections.push_back(section);
        }
        return source_live_model_selected_vertices_tu15(c.u32(0x34u+ordinal*4u),c.u16(0x168u),
            model,presented_nodes,sections);
    }
    const Reader r{world.memory()};std::vector<Vertex> result;
    for(unsigned region=0;region<regions;++region) {
        const auto section=std::to_integer<unsigned>(c.slice(0x75u+ordinal*16u+region,1).front());
        if(section==255)continue;
        SourceCullDrawUnit unit;unit.words[1]=c.u32(0x5cu+ordinal*4u);
        unit.words[2]=c.u32(4u+ordinal*4u);unit.words[3]=(section<<9u)|region;
        const auto classification=r.get<std::int16_t>(r.section(r.model(unit),unit));
        if(classification<0 || classification>3)
            throw FormatError("Secondary native palette has an unsupported source vertex classification");
        unit.words[3]|=unsigned(classification)<<29u;
        const auto geometry=source_live_model_command_geometry_tu15(world,unit);
        const auto& palette=geometry.palette;
        if(!geometry.geometry.resident || region>=palette.regions.size() ||
            palette.base_count>palette.matrices.size())
            throw FormatError("Secondary native palette lost its current resident geometry");
        std::vector<std::array<float,12>> logical;
        if(classification==0) {
            // The native WORLD-space VP consumes no c50 matrix.
        } else if(classification==1) {
            // Native rigid VP consumes c50's first uploaded matrix. Its
            // current rigid-node branch, not mapped(0) or a reconstructed
            // WORLD root, selects that exact matrix.
            const auto upload=source_live_model_palette_rows_tu15(world,unit,geometry);
            if(upload.empty())throw FormatError("Secondary native rigid palette has no current matrix upload");
            logical.push_back(upload.front());
        } else if(!(geometry.model_flags&4u)) {
            logical.assign(palette.matrices.begin(),palette.matrices.begin()+palette.base_count);
        } else {
            // RenderModel bindings retain global node identities. Compact
            // native palettes keep only matrix0 plus each region's current
            // remapped upload, so restore the logical lookup from those
            // literal resident map bytes, independently for every region.
            logical.resize(256);const auto range=palette.regions[region];
            const auto resident=r.word(r.section(r.model(unit),unit)+0x34u);
            const auto count=r.word(resident+0x64u),map=r.word(resident+0x68u);
            if(count>256 || range.first>palette.matrices.size() ||
                range.count>palette.matrices.size()-range.first || (count && count!=range.count))
                throw FormatError("Secondary native compact palette has an invalid current region map");
            std::array<bool,256> present{};
            for(unsigned n=0;n<range.count;++n) {
                const auto node=count?r.get<std::uint8_t>(map+n):n;
                if(node>=logical.size())throw FormatError("Secondary native compact node escapes its logical bank");
                logical[node]=palette.matrices[range.first+n];present[node]=true;
            }
            for(std::size_t n=0;n<model.mesh.vertices.size();++n)if(model.mesh.vertices[n].source_section==section)
                for(unsigned influence=0;influence<4;++influence)if(model.skin[n].weights[influence]!=0 &&
                    (model.skin[n].bones[influence]>=present.size() || !present[model.skin[n].bones[influence]]))
                    throw FormatError("Secondary native compact palette omitted an active authored node");
        }
        std::vector<Vertex> vertices;std::vector<SkinBinding> bindings;
        for(std::size_t n=0;n<model.mesh.vertices.size();++n)if(model.mesh.vertices[n].source_section==section) {
            vertices.push_back(model.mesh.vertices[n]);bindings.push_back(model.skin[n]);
            if(classification==1) {bindings.back().bones={0,0,0,0};bindings.back().weights={1,0,0,0};}
        }
        if(vertices.empty())throw FormatError("Secondary native palette selected an unprepared original section");
        const auto* scalar=std::getenv("HALO2_REFERENCE_SCALAR_SKINNING");
        const auto* verify=std::getenv("HALO2_VERIFY_SIMD_SKINNING");
        auto expected=verify && *verify?vertices:std::vector<Vertex>{};
        skin_model_vertices(vertices,bindings,logical,!(scalar && *scalar));
        if(verify && *verify) {
            skin_model_vertices_scalar(expected,bindings,logical);
            if(std::memcmp(vertices.data(),expected.data(),vertices.size()*sizeof(Vertex)))
                throw FormatError("Secondary native palette SIMD skin differs from its scalar source control");
        }
        result.insert(result.end(),vertices.begin(),vertices.end());
    }
    return result;
}
void SourceLiveModelBaseSelectionTu15::remember(const SourceObjectDrawCollector& collector) {
    const Bytes c(collector.bytes);
    const auto count=std::bit_cast<std::int16_t>(c.u16(0x166));
    if(count<=0)return;
    const auto lod=c.u16(0x168);
    if(count>5 || lod>5)throw FormatError("live base collector exceeds original model/LOD bank");
    for(unsigned n=0;n<unsigned(count);++n)
        lods_[{c.u32(0x5cu+n*4u),c.u32(0x48u+n*4u)}]=lod;
}
ObjectColors source_live_model_base_colors_tu15(const SourceLiveModelBaseDrawTu15& draw,ObjectColors retained) {
    if(draw.color_count>retained.size())throw FormatError("live base colors exceed their original destination bank");
    constexpr float scale=std::bit_cast<float>(0x3b808081u);
    for(unsigned n=0;n<draw.color_count;++n) {
        const auto rgb=draw.packed_colors[n];
        retained[n]={float(rgb>>16&255u)*scale,float(rgb>>8&255u)*scale,float(rgb&255u)*scale};
    }
    return retained;
}
std::vector<SourceLiveModelBaseDrawTu15> SourceLiveModelBaseSelectionTu15::copy(
    PhysicsLiveWorldTu15& world,const SourceDrawUnitState& state,
    const std::function<bool(const SourceCullDrawUnit&)>& available)const {
    if(state.main_prefix!=state.draw_count || state.draw_count>state.units.size())
        throw FormatError("live base handoff requires the completed main prefix before secondary queries");
    const Reader r{world.memory()};std::vector<SourceLiveModelBaseDrawTu15> result;
    for(unsigned n=0;n<state.main_prefix;++n) {
        const auto& unit=state.units[n];if(unit.words[1]==0xffffffffu)continue;
        if(available && !available(unit))continue;
        const auto selected=lods_.find({unit.words[1],unit.words[4]});
        if(selected==lods_.end())throw FormatError("live base unit has no completed builder selection");
        SourceLiveModelBaseDrawTu15 out;
        out.unit=unit;out.ordinal=n;out.lod=selected->second;out.lighting_class=unit.words[0]>>29;
        out.coverage=state.coverage[n];out.override_slot=state.override_slots[n];
        if(out.override_slot!=255) {
            if(out.override_slot>=state.override_count || out.override_slot>=state.overrides.size())
                throw FormatError("live base override escaped its completed bank");
            out.shader_override=state.overrides[out.override_slot];
        }
        const auto context=unit.words[4];out.object=r.word(context);
        const auto body=world.source_object_body(out.object);
        out.definition=r.word(body);
        out.object_flags=r.word(body+4u);
        out.sphere=r.get<ShadowCasterSphere>(body+0x30u);
        out.lighting=r.get<ObjectLightingState>(context+0x10u);
        out.lighting_metadata=r.word(context+0x60u);
        out.color_count=r.get<std::uint8_t>(context+0x74u);
        if(out.color_count>4)throw FormatError("live base colors exceed the original four-channel bank");
        for(unsigned i=0;i<out.color_count;++i)out.packed_colors[i]=r.word(context+0x64u+i*4u);
        out.geometry=source_live_model_command_geometry_tu15(world,unit);
        out.palette_rows=source_live_model_palette_rows_tu15(world,unit,out.geometry);
        if(out.geometry.geometry.resident) {
            const auto model=r.model(unit),count=r.word(model+0x74u);
            if(count==1u) {
                const auto header=r.word(model+0x78u);
                SourcePrtDefinition definition;definition.render_model=unit.words[1];
                definition.order=r.get<std::uint16_t>(header);
                definition.clusters=r.get<std::uint16_t>(header+2u);
                definition.pca_vectors=r.get<std::uint16_t>(header+4u);
                out.prt_bank=source_live_model_prt_bank_tu15(world,unit,definition);
            } else if(count)throw FormatError("live model has ambiguous PRT coefficient definitions");
        }
        result.push_back(std::move(out));
    }
    return result;
}
std::uint32_t source_live_model_section_header_tu15(PhysicsLiveWorldTu15& world,const SourceCullDrawUnit& unit) {
    const Reader r{world.memory()};
    return r.section(r.model(unit),unit)+0x38u;
}
namespace {
struct CommandPaletteView {
    bool resident{};
    std::uint16_t base_count{},region_count{};
    std::int16_t rigid_node{};
    std::array<SourceModelPaletteRange,16> regions;
    std::span<const std::byte> parts,matrices;
};

CommandPaletteView read_model_command_banks(const Reader& r,const SourceCullDrawUnit& unit,
    SourceModelCommandGeometry* owned) {
    CommandPaletteView palette;
    const auto model=r.model(unit),section=r.section(model,unit),resident=r.word(section+0x34u);
    palette.resident=resident!=0;
    if(owned)owned->geometry.resident=palette.resident;
    if(!resident)return palette; // Original449D0's unresident branch consumes no palette.
    const auto parts=r.word(resident);
    if(parts>256u)throw FormatError("live model part bank exceeds source capacity");
    if(owned)owned->geometry.parts.resize(parts);
    if(parts) {
        palette.parts=r.memory.view(r.word(resident+4u),parts*72u);
        if(owned)std::memcpy(owned->geometry.parts.data(),palette.parts.data(),palette.parts.size());
    }
    const auto count=r.word(model+0x60u),materials=r.word(model+0x64u);
    if(count>65535u)throw FormatError("live model material bank exceeds source capacity");
    if(count) {
        const auto extent=(count-1u)*32u+4u;
        // A contiguous read proves every shader word. Only consumers
        // retaining the geometry need the values. Keep the individual
        // reads for holes, wrapping addresses and split memory owners.
        if(owned)owned->materials.reserve(count);
        std::optional<std::span<const std::byte>> words;
        if(std::uint64_t(materials)+12u+extent<=(std::uint64_t{1}<<32))
            words=r.memory.try_read_view(materials+12u,extent);
        if(words) {
            if(owned)for(unsigned n=0;n<count;++n) {
                std::uint32_t shader;
                std::memcpy(&shader,words->data()+n*32u,sizeof(shader));
                owned->materials.push_back({shader,255});
            }
        } else {
            for(unsigned n=0;n<count;++n) {
                const auto shader=r.word(materials+n*32u+12u);
                if(owned)owned->materials.push_back({shader,255});
            }
        }
    }
    const auto model_flags=r.get<std::uint16_t>(model+4u);
    palette.rigid_node=r.get<std::int16_t>(section+0x2cu);
    if(owned) {owned->model_flags=model_flags;owned->rigid_node=palette.rigid_node;}
    // Whole1D690 resolves only a nonnegative token into the current49433C arena.
    const auto token=unit.words[2];
    if(std::bit_cast<std::int32_t>(token)<0)throw FormatError("live model current palette is absent");
    const auto offset=token&0x0fffffffu,cursor=r.word(0x494338u);
    if(offset>cursor || cursor-offset<0x44u)throw FormatError("live model palette is outside the current geometry arena");
    const auto at=0x49433cu+offset;
    palette.base_count=r.get<std::uint16_t>(at);
    if(owned)owned->palette.base_count=palette.base_count;
    palette.region_count=r.get<std::uint16_t>(at+2u);
    if(palette.region_count>palette.regions.size())throw FormatError("live model palette region bank exceeds source capacity");
    static_assert(sizeof(SourceModelPaletteRange)==4);
    if(palette.region_count) {
        const auto extent=palette.region_count*sizeof(SourceModelPaletteRange);
        if(const auto bank=r.memory.try_read_view(at+4u,extent))
            std::memcpy(palette.regions.data(),bank->data(),extent);
        else for(unsigned n=0;n<palette.region_count;++n)
            palette.regions[n]=r.get<SourceModelPaletteRange>(at+4u+n*4u);
        if(owned)owned->palette.regions.assign(palette.regions.begin(),palette.regions.begin()+palette.region_count);
    }
    unsigned matrices=palette.base_count;
    for(const auto& range:std::span(palette.regions).first(palette.region_count))
        matrices=std::max(matrices,unsigned(range.first)+range.count);
    if(matrices>256u || matrices*48u>cursor-offset-0x44u)
        throw FormatError("live model palette matrices escape the current arena");
    if(owned)owned->palette.matrices.resize(matrices);
    if(matrices) {
        palette.matrices=r.memory.view(at+0x44u,matrices*48u);
        if(owned)std::memcpy(owned->palette.matrices.data(),palette.matrices.data(),palette.matrices.size());
    }
    return palette;
}
}
SourceModelCommandGeometry source_live_model_command_geometry_tu15(
    PhysicsLiveWorldTu15& world,const SourceCullDrawUnit& unit) {
    SourceModelCommandGeometry out;
    read_model_command_banks(Reader{world.memory()},unit,&out);
    return out;
}
std::shared_ptr<const VertexProgramBank> source_live_model_prt_bank_tu15(
    PhysicsLiveWorldTu15& world,const SourceCullDrawUnit& unit,const SourcePrtDefinition& definition) {
    const Reader r{world.memory()};const auto count=r.word(0x515ec8u);
    if(count>24)throw FormatError("live PRT owner cache exceeds original capacity");
    if(!count)return {};
    const auto owner=r.word(unit.words[4]);
    std::uint32_t record=0;
    for(unsigned n=0;n<count;++n)if(r.word(0x4c51d0u+n*104u)==owner){record=0x4c51d0u+n*104u;break;}
    if(!record)return {};
    const auto region=unit.words[3]&15u;
    const auto nodes=std::min(unsigned(r.get<std::uint8_t>(record+76u+region)),2u);
    if(!nodes)return {};
    if(definition.render_model!=unit.words[1] || definition.order!=3 || definition.clusters!=10 || definition.pca_vectors!=4)
        throw FormatError("live PRT draw requires its admitted original coefficient dimensions");
    const auto token=r.word(record+8u),offset=r.word(record+12u+region*4u);
    if(std::bit_cast<std::int32_t>(token)<0)throw FormatError("live PRT coefficient allocation is absent");
    const auto first=std::uint64_t(token&0x0fffffffu)+std::uint64_t(offset)*4u;
    const auto bytes=nodes*640u,cursor=r.word(0x494338u);
    if(first>cursor || bytes>cursor-first)throw FormatError("live PRT coefficients escape the current arena");
    auto bank=std::make_shared<VertexProgramBank>();bank->first_constant=68;bank->prt_inputs=true;
    const auto incident=r.get<Vec3>(record+92u);
    bank->constants.push_back({incident.x,incident.y,incident.z,0});bank->constants.push_back(source_prt_scale_constants());
    bank->constants.resize(2u+nodes*40u);
    std::memcpy(bank->constants.data()+2,r.memory.view(0x49433cu+std::uint32_t(first),bytes).data(),bytes);
    return bank;
}
SourceCullDrawBanks source_live_model_cull_geometry_tu15(
    PhysicsLiveWorldTu15& world,const SourceCullDrawUnit& unit,const SourceBspRangeGeometry& ranges) {
    const Reader r{world.memory()};SourceCullDrawBanks out;out.geometry_resolved=true;
    const auto model=r.model(unit),section=r.section(model,unit);
    const auto geometry=r.word(section+0x34u);
    if(!geometry)return out;
    // Bind the immutable cache inputs to the current resident resource,
    // including MCC shared-cache owners and restored World allocations.
    // A matching model identity alone does not prove these resource bytes.
    if(r.get<std::int32_t>(geometry+0x30u)!=ranges.accelerator_count ||
       r.get<std::int32_t>(geometry+8u)!=ranges.subpart_count)
        throw FormatError("live model cull resource counts differ from its cache owner");
    if(ranges.accelerator_count<=0) {
        if(ranges.subpart_count<0 || std::size_t(ranges.subpart_count)!=ranges.subparts.size() ||
           r.word(geometry+0x10u)!=ranges.bounds.size())
            throw FormatError("live model cull literal resource shape differs from its cache owner");
        const auto subparts=r.word(geometry+0xcu),bounds=r.word(geometry+0x14u);
        for(unsigned n=0;n<ranges.subparts.size();++n)
            if(r.get<std::uint16_t>(subparts+n*8u+4u)!=Bytes(ranges.subparts[n]).u16(4))
                throw FormatError("live model cull literal bound index differs from its cache owner");
        for(unsigned n=0;n<ranges.bounds.size();++n) {
            const auto& bound=ranges.bounds[n];const auto at=bounds+n*20u;
            if(std::memcmp(r.memory.view(at,12).data(),&bound.center,12) ||
               r.word(at+12u)!=std::bit_cast<std::uint32_t>(bound.radius) ||
               r.get<std::uint8_t>(at+16u)!=bound.node)
                throw FormatError("live model cull bound fields differ from its cache owner");
            // The source never reads the final three padding bytes.
        }
    }
    out.geometry=source_bsp_sphere_cull_geometry(ranges);
    if(unit.words[7])out.transform=r.get<Transform>(unit.words[7]);
    if(ranges.accelerator_count>0)return out;
    out.geometry->resolve_owner_pose=[&world,model,context=unit.words[4]] {
        const Reader r{world.memory()};
        SourceCullOwnerPose pose;pose.owner=r.word(context);
        if(pose.owner!=0xffffffffu) {
            (void)world.object_body(pose.owner);
            const auto body=r.word(r.word(r.word(0x4ecbd0u)+0x44u)+(pose.owner&65535u)*12u+8u);
            const auto bytes=r.get<std::int16_t>(body+0x114u),offset=r.get<std::int16_t>(body+0x116u);
            if(bytes<0 || bytes%52 || offset<0)throw FormatError("live model WORLD node bank is malformed");
            const unsigned count=unsigned(bytes)/52u;
            pose.nodes.resize(count);
            if(count)std::memcpy(pose.nodes.data(),r.memory.view(body+unsigned(offset),count*52u).data(),count*52u);
            const auto inverse_count=r.word(model+0x48u),inverse=r.word(model+0x4cu);
            if(inverse_count>256u)throw FormatError("live model inverse-bind bank exceeds source capacity");
            for(unsigned n=0;n<inverse_count;++n)pose.inverse_bind.push_back(r.get<Transform>(inverse+n*96u+0x28u));
        }
        return pose;
    };
    return out;
}
namespace {
using PaletteMatrix=std::array<float,12>;
static_assert(sizeof(PaletteMatrix)==48u);

std::vector<PaletteMatrix> rigid_palette_rows(const Reader& r,std::uint32_t transform) {
    const auto t=r.get<Transform>(transform);
    return {{{t.basis[0].x,t.basis[1].x,t.basis[2].x,t.position.x,
              t.basis[0].y,t.basis[1].y,t.basis[2].y,t.position.y,
              t.basis[0].z,t.basis[1].z,t.basis[2].z,t.position.z}}};
}

struct SelectedPalette {
    unsigned first{},count{},declared_count{};
    bool needs_node_map{};
    const char* fault{};
};

SelectedPalette select_palette(const SourceCullDrawUnit& unit,std::int16_t rigid_node,
    unsigned base_count,std::span<const SourceModelPaletteRange> regions,std::size_t matrices) {
    if(unit.words[2]==0xffffffffu)return {.fault="live model c50 upload has no actual palette"};
    const auto region=unit.words[3]&15u;
    if(region>=regions.size())return {.fault="live model c50 region is absent"};
    const auto selected=regions[region];
    auto first=std::int32_t(std::bit_cast<std::int16_t>(selected.first));
    unsigned count=selected.count;
    bool rigid_ordinal=false;
    if((unit.words[3]&0xe0000000u)==0x20000000u && rigid_node!=-1) {
        if(count!=1u) {
            first=rigid_node;
            rigid_ordinal=true;
        }
        count=1;
    }
    if(first<0 || !count || count>40u || std::size_t(first)+count>matrices)
        return {.fault="live model c50 upload escapes its produced palette"};
    return {unsigned(first),count,selected.count,!rigid_ordinal && unsigned(first)>=base_count};
}

SelectedPalette select_palette(const SourceCullDrawUnit& unit,const CommandPaletteView& palette) {
    return select_palette(unit,palette.rigid_node,palette.base_count,
        std::span(palette.regions).first(palette.region_count),palette.matrices.size()/sizeof(PaletteMatrix));
}

SelectedPalette copy_selected_palette(const SourceCullDrawUnit& unit,const CommandPaletteView& palette,
    std::vector<PaletteMatrix>& rows) {
    const auto selected=select_palette(unit,palette);
    if(!selected.fault) {
        rows.resize(selected.count);
        std::memcpy(rows.data(),palette.matrices.data()+selected.first*sizeof(PaletteMatrix),
            selected.count*sizeof(PaletteMatrix));
    }
    return selected;
}

void assign_presented_palette_rows(const Reader& r,const SourceCullDrawUnit& unit,
    const SelectedPalette& selected,std::span<const PaletteMatrix> presented,std::vector<PaletteMatrix>& rows) {
    // Translate compact c50 rows back to logical node indices before using
    // the render pose. The current resident node map belongs to this call.
    std::span<const std::byte> node_map;
    if(selected.needs_node_map) {
        const auto resident=r.word(r.section(r.model(unit),unit)+0x34u);
        const auto nodes=r.word(resident+0x64u),map=r.word(resident+0x68u);
        if(!map || nodes!=selected.declared_count)
            throw FormatError("presented model c50 range lost its resident node map");
        node_map=r.memory.view(map,nodes);
    }
    rows.clear();
    rows.reserve(selected.count);
    for(unsigned n=0;n<selected.count;++n) {
        const auto node=node_map.empty()?selected.first+n:std::to_integer<unsigned>(node_map[n]);
        if(node>=presented.size())
            throw FormatError("presented model c50 node escapes the completed render pose");
        rows.push_back(presented[node]);
    }
}

std::vector<PaletteMatrix> owned_palette_rows(const Reader& r,const SourceCullDrawUnit& unit,
    const SourceModelCommandGeometry& geometry,std::span<const PaletteMatrix> presented) {
    if(unit.words[7])return rigid_palette_rows(r,unit.words[7]);
    const auto& palette=geometry.palette;
    const auto selected=select_palette(unit,geometry.rigid_node,palette.base_count,
        palette.regions,palette.matrices.size());
    if(selected.fault)throw FormatError(selected.fault);
    if(!presented.empty()) {
        std::vector<PaletteMatrix> rows;
        assign_presented_palette_rows(r,unit,selected,presented,rows);
        return rows;
    }
    return {palette.matrices.begin()+selected.first,palette.matrices.begin()+selected.first+selected.count};
}
}

std::vector<PaletteMatrix> source_live_model_palette_rows_tu15(
    PhysicsLiveWorldTu15& world,const SourceCullDrawUnit& unit,const SourceModelCommandGeometry& geometry,
    std::span<const PaletteMatrix> presented) {
    return owned_palette_rows(Reader{world.memory()},unit,geometry,presented);
}

bool source_live_model_base_matches_tu15(const SourceLiveModelBaseDrawTu15& base,
    PhysicsLiveWorldTu15& world,const SourceCullDrawUnit& unit) {
    const auto& a=base.unit.words;const auto& b=unit.words;
    if(a[1]!=b[1] || a[2]!=b[2] || a[4]!=b[4] ||
        (a[3]&0xe003fe0fu)!=(b[3]&0xe003fe0fu) || base.lighting_class!=(b[0]>>29))return false;
    const Reader r{world.memory()};if(base.object!=r.word(b[4]))return false;
    // Validate the same resource banks as an owned command. There are no
    // intervening callbacks or writes, so compare c50 in place.
    const auto palette=read_model_command_banks(r,unit,nullptr);
    if(b[7]) {
        const auto rows=rigid_palette_rows(r,b[7]);
        return rows.size()==base.palette_rows.size() &&
            !std::memcmp(rows.data(),base.palette_rows.data(),rows.size()*sizeof(PaletteMatrix));
    }
    const auto selected=select_palette(unit,palette);
    if(selected.fault)throw FormatError(selected.fault);
    return selected.count==base.palette_rows.size() &&
        !std::memcmp(palette.matrices.data()+selected.first*sizeof(PaletteMatrix),
                     base.palette_rows.data(),selected.count*sizeof(PaletteMatrix));
}

std::vector<PaletteMatrix> source_live_shadow_model_palette_tu15(
    SourceRuntimeMemory& memory,const SourceCullDrawUnit& unit,std::span<const std::array<std::byte,72>> parts) {
    const Reader r{memory};
    const auto palette=read_model_command_banks(r,unit,nullptr);
    if(!palette.resident || !std::ranges::equal(palette.parts,std::as_bytes(parts)))
        throw FormatError("shadow scene live model parts differ from preloaded resources");
    if(unit.words[7])return rigid_palette_rows(r,unit.words[7]);
    std::vector<PaletteMatrix> rows;
    const auto selected=copy_selected_palette(unit,palette,rows);
    if(selected.fault)throw FormatError(selected.fault);
    return rows;
}

SourceLiveProjectedModelPaletteTu15 source_live_projected_model_palette_tu15(
    SourceRuntimeMemory& memory,const SourceCullDrawUnit& unit,
    const std::function<std::span<const PaletteMatrix>(std::uint32_t,std::uint32_t)>& prepare) {
    static const bool reference=[] {
        const auto* value=std::getenv("HALO2_REFERENCE_PROJECTED_MODEL_GEOMETRY");
        return value && *value;
    }();
    const Reader r{memory};
    SourceLiveProjectedModelPaletteTu15 result;
    SourceModelCommandGeometry owned;
    SelectedPalette selected;
    {
        const auto palette=read_model_command_banks(r,unit,reference?&owned:nullptr);
        result.resident=palette.resident;
        if(!result.resident)return result;
        if(!reference && !unit.words[7])selected=copy_selected_palette(unit,palette,result.rows);
    }
    // The original path validated the full resource before resolving the
    // object, then selected c50 after the presentation callback. The saved
    // matrix slice stays independent of any World mutation by that callback.
    result.object=r.word(unit.words[4]);
    const auto presented=prepare(result.object,unit.words[1]);
    if(reference)result.rows=owned_palette_rows(r,unit,owned,presented);
    else if(unit.words[7])result.rows=rigid_palette_rows(r,unit.words[7]);
    else {
        if(selected.fault)throw FormatError(selected.fault);
        if(!presented.empty())assign_presented_palette_rows(r,unit,selected,presented,result.rows);
    }
    return result;
}
}
