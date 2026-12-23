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
#include <cerrno>
#include <cfenv>
#include <cstdio>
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
void record_model_draw(bool unchanged,bool deferred,bool reposed,std::size_t vertices) {
    static const bool report=std::getenv("HALO2_RENDER_NODE_INPUT_STATS")!=nullptr;
    if(!report)return;
    struct Stats {
        unsigned long long selections{},unchanged{},reposed{},vertices{},deferred{};
        ~Stats(){std::fprintf(stderr,"Retained model draws selections=%llu unchanged=%llu reposed=%llu vertices=%llu deferred=%llu\n",
            selections,unchanged,reposed,vertices,deferred);}
    };
    thread_local Stats stats;
    ++stats.selections;
    stats.deferred+=deferred;
    stats.unchanged+=unchanged;
    if(reposed){++stats.reposed;stats.vertices+=vertices;}
}
}
std::shared_ptr<const ModelBaseVertices> RetainedModelDraws::select(ModelFramePoseCache& frame,
    std::uint32_t owner,std::uint32_t definition,std::uint32_t render_model,
    std::span<const SourceLiveModelBaseDrawTu15> input,std::span<const RenderModel,6> lods,
    const SourceDynamicModelShaders& programs,std::span<const Transform> nodes,const SourceModelShaderView& view,
    unsigned material_base,bool* plan_reused) {
    return admit(frame,owner,definition,render_model,input,lods,programs,nodes,view,material_base,plan_reused,nullptr);
}

struct RetainedModelDraws::Packet::Skin {
    const ModelFramePoseCache* frame;
    std::uint64_t generation;
    std::shared_ptr<const RenderModel> model;
    std::vector<Transform> nodes;
    ModelPoseEffects::Effects arithmetic;
    std::fenv_t environment;

    // The delayed CPU skin must use the display's original rounding/DAZ/FTZ
    // settings even if another job changed them. This x64 path uses SSE only.
    // Leave later errno changes and sticky flags in the caller's environment.
    struct Context {
        const ModelPoseEffects::Effects& launch;
        int error=errno;
        std::fenv_t saved{};
        Context(const ModelPoseEffects::Effects& before,const std::fenv_t& environment):launch(before) {
            if(std::fegetenv(&saved)!=0 || std::fesetenv(&environment)!=0)
                throw FormatError("Cannot install retained CPU skin arithmetic");
            errno=before.error;
        }
        ~Context() {
            const auto result=errno;
#if defined(__x86_64__) && !defined(_MSC_VER)
            const auto added=_mm_getcsr() & ~launch.mxcsr & 0x3fu;
#endif
            if(std::fesetenv(&saved)!=0)std::terminate();
#if defined(__x86_64__) && !defined(_MSC_VER)
            if(added)_mm_setcsr(_mm_getcsr()|added);
#endif
            errno=error==launch.error?result:error;
        }
    };
};

RetainedModelDraws::Packet RetainedModelDraws::seal(ModelFramePoseCache& frame,
    std::uint32_t owner,std::uint32_t definition,std::uint32_t render_model,
    std::span<const SourceLiveModelBaseDrawTu15> input,std::span<const RenderModel,6> lods,
    const SourceDynamicModelShaders& programs,std::span<const Transform> nodes,const SourceModelShaderView& view,
    unsigned material_base,const std::shared_ptr<const std::array<RenderModel,6>>& pinned_lods) {
    Packet result;
    result.ready_=admit(frame,owner,definition,render_model,input,lods,programs,nodes,view,
                        material_base,nullptr,&result,pinned_lods);
    return result;
}

std::shared_ptr<const ModelBaseVertices> RetainedModelDraws::Packet::finish(ModelFramePoseCache& frame) && {
    if(ready_)return std::move(ready_);
    if(skin_) {
        auto skin=std::move(skin_);
        auto layout=std::move(layout_);
        const auto key=std::pair{owner_,lod_};
        const auto prior=frame.previous_cpu_.find(key);
        const bool current=skin->frame==&frame && skin->generation==frame.generation_ &&
            prior!=frame.previous_cpu_.end() && prior->second.selection.draw==layout &&
            !frame.poses_.contains(key);
        // A later camera may already own this bank. Retired packets can
        // still complete using their immutable model, layout and node copy.
        ModelFramePoseCache detached;
        auto& target=current?frame:detached;
        const Skin::Context controls(skin->arithmetic,skin->environment);
        const auto pose=target.update(owner_,lod_,*skin->model,skin->nodes);
        if(pose.size()!=skin->model->mesh.vertices.size())
            throw FormatError("retained CPU skin lost its complete model vertex bank");
        auto& slot=target.poses_.at(key);
        if(current && slot.publication()==layout->publication) {
            record_model_draw(true,false,false,0);
            return layout;
        }
        auto result=RetainedModelDraws::repose(*layout,slot.publication(),pose);
        record_model_draw(false,true,true,result->vertices.size());
        if(current)slot.selection.draw=result;
        return result;
    }
    if(!layout_ || !pose_)throw FormatError("Missing or consumed unit draw packet");
    auto layout=std::move(layout_);
    auto pose=std::move(pose_);
    auto result=RetainedModelDraws::repose(*layout,publication_,*pose);
    // The draw itself does not depend on the cache. Publish a reusable
    // result only to the exact entry which issued the pending selection.
    if(const auto at=frame.poses_.find({owner_,lod_});at!=frame.poses_.end()) {
        auto& slot=at->second;
        if(slot.selection.draw==layout && slot.publication()==publication_ && slot.owns_cpu(pose))
            slot.selection.draw=result;
    }
    return result;
}

std::shared_ptr<const ModelBaseVertices> RetainedModelDraws::admit(ModelFramePoseCache& frame,
    std::uint32_t owner,std::uint32_t definition,std::uint32_t render_model,
    std::span<const SourceLiveModelBaseDrawTu15> input,std::span<const RenderModel,6> lods,
    const SourceDynamicModelShaders& programs,std::span<const Transform> nodes,const SourceModelShaderView& view,
    unsigned material_base,bool* plan_reused,Packet* packet,
    const std::shared_ptr<const std::array<RenderModel,6>>& pinned_lods) {
    if(plan_reused)*plan_reused=false;
    if(input.empty() || nodes.empty())return {};
    const auto lod=input.front().lod;
    static const bool reference=std::getenv("HALO2_REFERENCE_UNIT_SECTION_PLANS")!=nullptr;
    const auto previous_layout=[&]() -> std::shared_ptr<const RetainedModelDraws> {
        if(!packet || !pinned_lods || reference || pinned_lods->data()!=lods.data() || lod>=6 ||
           nodes.size()!=lods[lod].bones.size() || frame.poses_.contains({owner,lod}))return {};
        const auto prior=frame.previous_cpu_.find({owner,lod});
        if(prior==frame.previous_cpu_.end())return {};
        const auto& cache=prior->second.selection;
        const auto& layout=cache.draw;
        if(cache.model!=&lods[lod] || !layout || layout->vertices.empty() ||
           layout->material_base!=material_base || layout->shaders!=&programs ||
           layout->draws->size()!=input.size())return {};
        // A partial or malformed command keeps the ordinary validation
        // sequence, including any earlier pose updates before rejection.
        for(std::size_t n=0;n<input.size();++n) {
            const auto& draw=input[n];
            if(draw.object!=owner || draw.definition!=definition || draw.lod!=lod ||
               draw.unit.words[1]!=render_model || draw.lighting_class!=2 ||
               draw.override_slot!=255 || !(draw.unit.words[0]&1u) ||
               ((draw.unit.words[3]>>9)&511u)!=(*layout->draws)[n].section)return {};
        }
        for(const auto& node:nodes)
            for(auto word:std::bit_cast<std::array<std::uint32_t,13>>(node))
                if((word&0x7f800000u)==0x7f800000u)return {};
        if(cache.index!=model_section_index(lods[lod]))return {};
        return layout;
    };
    auto prior=previous_layout();
    ModelPoseEffects::Effects arithmetic{};
    std::fenv_t environment{};
    if(prior) {
        arithmetic=ModelPoseEffects::capture();
        if(!arithmetic.normal || !arithmetic.available || (arithmetic.control&0x3fu)!=0x3fu ||
           (arithmetic.mxcsr&0x1f80u)!=0x1f80u || std::fegetenv(&environment)!=0)prior.reset();
    }
    std::shared_ptr<const ModelSectionIndex> index;
    std::span<const Vertex> pose;
    const auto skin=[&] {
        pose=frame.update(owner,lod,lods[lod],nodes);
        if(pose.size()!=lods[lod].mesh.vertices.size())
            throw FormatError("source unit pose provider lost its complete model vertex bank");
    };
    std::vector<Draw> selected;selected.reserve(input.size());
    std::size_t count=0;
    for(const auto& draw:input) {
        if(!admit_model_base(draw,owner,definition,render_model,lod,lods,nodes))return {};
        if(!index) {
            if(!prior)skin();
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
    if(prior) {
        if(*prior->draws==selected) {
            packet->layout_=std::move(prior);
            packet->owner_=owner;
            packet->lod_=lod;
            packet->skin_=std::make_shared<Packet::Skin>(Packet::Skin{
                &frame,frame.generation_,{pinned_lods,&lods[lod]},
                {nodes.begin(),nodes.end()},arithmetic,environment});
            return {};
        }
        // The ordered shader decisions changed this view's layout. Reuse
        // those exact decisions, and complete the skin before admission.
        const Packet::Skin::Context controls(arithmetic,environment);
        skin();
    }
    auto& slot=frame.poses_.at({owner,lod});
    auto& cache=slot.selection;
    auto current=cache.model==&lods[lod] && cache.index==index?cache.draw:nullptr;
    bool refreshed{};
    auto result=gather(current,slot.publication(),programs,std::move(selected),*index,pose,count,material_base,
                       reference?nullptr:&refreshed,packet!=nullptr);
    if(!result) {
        if(!packet || !refreshed || !current || current->vertices.empty())
            throw FormatError("Missing retained model layout for deferred draw");
        packet->layout_=current;
        packet->pose_=slot.pin_cpu();
        packet->publication_=slot.publication();
        packet->owner_=owner;
        packet->lod_=lod;
    }
    if(plan_reused)*plan_reused=refreshed;
    record_model_draw(result && cache.draw==result,!result,refreshed,refreshed?current->vertices.size():0);
    if(!result)return {};
    if(cache.draw!=result)cache={&lods[lod],index,std::move(current)};
    return result->vertices.empty()?nullptr:result;
}

std::shared_ptr<const ModelBaseVertices> RetainedModelDraws::select_section(ModelFramePoseCache& frame,
    std::uint32_t owner,const SourceLiveModelBaseDrawTu15& draw,const RenderModel& model,
    const SourceDynamicModelShaders& programs,std::span<const Transform> nodes,
    const SourceModelShaderView& view,unsigned material_base,bool& reused,bool* plan_reused) {
    static const bool verify=std::getenv("HALO2_VERIFY_VEHICLE_SECTIONS") ||
        std::getenv("HALO2_VERIFY_SECTION_INDEX");
    static const bool full=verify || std::getenv("HALO2_REFERENCE_VEHICLE_SECTION_SKIN");
    // The frame owns the complete pose inputs. The section gather may
    // evaluate just the selected ordinals when all FP effects are covered.
    ModelSkinStream* compact{};
    const auto builds=frame.builds();
    const auto pose=frame.update_cpu({owner,draw.lod},model,nodes,false,full?nullptr:&compact);
    if(pose.size()!=model.mesh.vertices.size())
        throw FormatError("Section selection requires a complete WORLD pose");
    const auto index=model_section_index(model);
    const unsigned section=draw.unit.words[3]>>9&511u;
    const auto ids=index->section(section);
    if(ids.empty())throw FormatError("Live vehicle selected an unprepared original section/LOD");
    std::vector<Draw> selected;
    selected.push_back({section,source_shader_instance_stipple_level(std::uint8_t(draw.unit.words[6]>>16)),
                        programs.select_parts({0,draw.coverage},view)});
    auto &slot=frame.poses_.at({owner,draw.lod});
    auto &cache=slot.sections[section];
    auto current=cache.model==&model && cache.index==index?cache.draw:nullptr;
    static const bool reference=std::getenv("HALO2_REFERENCE_VEHICLE_SECTION_PLANS")!=nullptr;
    bool refreshed{};
    auto result=gather(current,slot.publication(),programs,std::move(selected),*index,pose,ids.size(),
                       material_base,reference?nullptr:&refreshed,false,compact);
    reused=cache.draw==result;
    if(!reused)cache={&model,index,std::move(current)};
    if(plan_reused)*plan_reused=refreshed;
    static const bool report=std::getenv("HALO2_VEHICLE_SECTION_PLAN_STATS")!=nullptr;
    if(report) {
        struct Stats {
            unsigned long long changes{},hits{},vertices{};
            ~Stats(){std::fprintf(stderr,"Vehicle section plans: changes=%llu hits=%llu vertices=%llu\n",changes,hits,vertices);}
        };
        thread_local Stats stats;
        if(!reused)++stats.changes;
        if(refreshed){++stats.hits;stats.vertices+=result->vertices.size();}
    }
    static const bool report_skin=std::getenv("HALO2_VEHICLE_SECTION_SKIN_STATS")!=nullptr;
    if(report_skin) {
        struct Stats {
            unsigned long long requests{},compact{},poses{},corners{},inputs{},draws{},selected{};
            ~Stats(){std::fprintf(stderr,"Vehicle section skins: requests=%llu compact=%llu poses=%llu corners=%llu inputs=%llu draws=%llu selected=%llu\n",
                                  requests,compact,poses,corners,inputs,draws,selected);}
        };
        thread_local Stats stats;
        ++stats.requests;
        if(compact) {
            ++stats.compact;
            if(frame.builds()!=builds){++stats.poses;stats.corners+=pose.size();stats.inputs+=compact->unique_inputs();}
            if(!reused){++stats.draws;stats.selected+=result->vertices.size();}
        }
    }
    if(verify) {
        std::vector<Vertex> vertices;
        std::vector<std::uint32_t> ordinals;
        model_section_select(model,pose,section,vertices,&ordinals);
        programs.select_indexed(vertices,ordinals,{0,draw.coverage},view);
        const auto level=source_shader_instance_stipple_level(std::uint8_t(draw.unit.words[6]>>16));
        for(auto& vertex:vertices) {
            vertex.material+=material_base;
            vertex.source_stipple_level=level;
        }
        if(ordinals!=result->ordinals || vertices.size()!=result->vertices.size() ||
           (!vertices.empty() && std::memcmp(vertices.data(),result->vertices.data(),vertices.size()*sizeof(Vertex))))
            throw FormatError("Retained vehicle section differs from current ordered source vertices");
    }
    return result;
}

std::shared_ptr<const RetainedModelDraws> RetainedModelDraws::repose(
    const RetainedModelDraws& previous,std::uint64_t publication,std::span<const Vertex> pose,
    ModelSkinStream* compact) {
    // Repeated sections with different stipple can occupy one geometry
    // run. Preserve the decision for every ordinal in the accepted output.
    auto result=std::make_shared<RetainedModelDraws>();
    result->draws=previous.draws;
    result->material_base=previous.material_base;
    result->shaders=previous.shaders;
    result->publication=publication;
    result->ordinals=previous.ordinals;
    result->vertices.reserve(result->ordinals.size());
    const bool carry=compact && compact->pending_;
    if(compact)compact->materialize(result->ordinals);
    if(carry) {
        // An unchanged vehicle section retains all fields except the four
        // deformed vectors. Its immutable source records and draw keys are
        // the same, including material slots, stipple and unweighted inputs.
        for(auto id:result->ordinals) {
            auto& vertex=result->vertices.emplace_back(previous.vertices[result->vertices.size()]);
            compact->expand(id,vertex);
        }
    } else for(auto id:result->ordinals) {
        const auto& accepted=previous.vertices[result->vertices.size()];
        auto& vertex=result->vertices.emplace_back(pose[id]);
        if(compact)compact->expand(id,vertex);
        vertex.material=accepted.material;
        vertex.source_stipple_level=accepted.source_stipple_level;
    }
    result->material_runs=previous.material_runs;
    result->material_runs.bank_=result->vertices;
    return result;
}

std::shared_ptr<const ModelBaseVertices> RetainedModelDraws::gather(
    std::shared_ptr<const RetainedModelDraws>& previous,std::uint64_t publication,
    const SourceDynamicModelShaders& programs,std::vector<Draw> selected,const ModelSectionIndex& index,
    std::span<const Vertex> pose,std::size_t count,unsigned material_base,bool* refreshed,bool defer,
    ModelSkinStream* compact) {
    const bool same=previous && previous->shaders==&programs && previous->material_base==material_base &&
        (previous->publication==publication || refreshed) && *previous->draws==selected;
    if(same && previous->publication==publication)return previous;

    if(same && refreshed) {
        *refreshed=true;
        if(defer && !previous->vertices.empty())return {};
        previous=repose(*previous,publication,pose,compact);
        return previous;
    }
    auto result=std::make_shared<RetainedModelDraws>();
    result->material_base=material_base;
    result->vertices.reserve(count);result->ordinals.reserve(count);
    for(const auto& draw:selected) {
        SourceDynamicModelShaders::PartLookup lookup{programs.parts_,draw.slots};
        const auto ids=index.section(draw.section);
        if(compact)compact->materialize(ids);
        for(const auto id:ids) {
            // PartLookup reads only the immutable section and part identity.
            const auto material=lookup(pose[id]);
            if(material==0xffffffffu)continue;
            auto& vertex=result->vertices.emplace_back(pose[id]);
            if(compact)compact->expand(id,vertex);
            vertex.material=material+material_base;vertex.source_stipple_level=draw.stipple;
            result->material_runs.append(vertex.material);
            result->ordinals.push_back(id);
        }
    }
    result->material_runs.publish(result->vertices);
    result->draws=std::make_shared<const std::vector<Draw>>(std::move(selected));
    result->publication=publication;result->shaders=&programs;
    previous=result;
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
bool copy_base_palette(const Reader&,SourceLiveModelBaseDrawTu15&);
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
    return copy(world,state,available,GeometryRetention::complete);
}
std::vector<SourceLiveModelBaseDrawTu15> SourceLiveModelBaseSelectionTu15::copy(
    PhysicsLiveWorldTu15& world,const SourceDrawUnitState& state,
    const std::function<bool(const SourceCullDrawUnit&)>& available,GeometryRetention retention)const {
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
        bool resident;
        if(retention==GeometryRetention::selected_palette)resident=copy_base_palette(r,out);
        else {
            out.geometry=source_live_model_command_geometry_tu15(world,unit);
            out.palette_rows=source_live_model_palette_rows_tu15(world,unit,out.geometry);
            resident=out.geometry.geometry.resident;
        }
        if(resident) {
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
            const auto body=world.render_object_body(pose.owner);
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

bool copy_base_palette(const Reader& r,SourceLiveModelBaseDrawTu15& out) {
    // Validate the entire resource even for an explicit transform. Copy the
    // selected rows before any observer or secondary query can reuse the arena.
    const auto palette=read_model_command_banks(r,out.unit,nullptr);
    if(out.unit.words[7])out.palette_rows=rigid_palette_rows(r,out.unit.words[7]);
    else {
        const auto selected=copy_selected_palette(out.unit,palette,out.palette_rows);
        if(selected.fault)throw FormatError(selected.fault);
    }
    return palette.resident;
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
