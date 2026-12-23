#include "gameplay/objects/source_object_geometry.hpp"
#include "gameplay/objects/view_section_bindings.hpp"
#include "gameplay/objects/source_scene_vertex_stream.hpp"
#include "rendering/models/model_world_pose_cache.hpp"
#include "rendering/models/model_skin_cpu_materialization.hpp"
#include "rendering/models/model_pose_effects.hpp"
#include "rendering/models/retained_prt_lighting.hpp"
#include "halo2/native_parallel.hpp"
#include "halo2/world_material.hpp"
#include "halo2/object_lighting.hpp"
#include "halo2/math.hpp"
#include "halo2/content.hpp"
#include "halo2/source_model_regions.hpp"
#include <algorithm>
#include <cmath>
#include <map>
#include <tuple>
#include <cstdlib>
#include <cstring>
#include <atomic>
#include <cstdio>

namespace halo2 {
namespace {
struct LodSkinStats {
    std::uint64_t banks{},vertices{},consumed{},consumed_vertices{};
    ~LodSkinStats() {
        if(banks)std::fprintf(stderr,"Deferred CPU LOD stats: banks=%llu vertices=%llu consumed=%llu consumed_vertices=%llu\n",
            (unsigned long long)banks,(unsigned long long)vertices,(unsigned long long)consumed,
            (unsigned long long)consumed_vertices);
    }
};
LodSkinStats* lod_skin_stats() {
    static const bool enabled=std::getenv("HALO2_LOCAL_PUBLICATION_STATS")!=nullptr;
    if(!enabled)return nullptr;
    thread_local LodSkinStats counts;
    return &counts;
}

bool reference_view_copy()noexcept {
    static const bool enabled=[] {
        const auto *value=std::getenv("HALO2_REFERENCE_OBJECT_VIEW_COPY");
        return value && *value;
    }();
    return enabled;
}
struct ObjectViewStats {
    std::atomic<std::size_t> selected{},reused{},ordinals{},mapped{};
    ~ObjectViewStats() {
        std::fprintf(stderr,"Object view stats: selected=%zu reused=%zu retained_ordinals=%zu resident_materials=%zu\n",
            selected.load(),reused.load(),ordinals.load(),mapped.load());
    }
};
ObjectViewStats *object_view_stats() {
    static auto *stats=[]() -> ObjectViewStats* {
        const auto *value=std::getenv("HALO2_OBJECT_VIEW_STATS");
        if(!value || !*value)return nullptr;
        static ObjectViewStats counts;
        return &counts;
    }();
    return stats;
}
}
void SourceObjectGeometry::load(const Cache&cache,const ScenarioObject&object,
    const SourceInitialModelDefinition&initial,const SourceInitialModelSelection&selection,
    std::uint32_t render_model,bool prepare_region_variants){
    load_impl(cache,object,initial,&selection,render_model,prepare_region_variants);
}
void SourceObjectGeometry::load_union(const Cache &cache,const ScenarioObject &object,
    const SourceInitialModelDefinition &initial,std::uint32_t render_model) {
    load_impl(cache,object,initial,nullptr,render_model,true);
}
void SourceObjectGeometry::load_impl(const Cache&cache,const ScenarioObject&object,
    const SourceInitialModelDefinition&initial,const SourceInitialModelSelection *selection,
    std::uint32_t render_model,bool prepare_region_variants){
    publish_pending();
    active_permutations.reset();retained_prt.reset();
    pose_publications.fill({});invalidate_views();
    if(selection && !selection->resolved())throw FormatError("object geometry requires resolved source region bytes");
    lod_definition=cache.load_source_geometry_lod_definition(object.definition);
    prt=cache.load_source_prt_definition(render_model);
    if(prepare_region_variants)region_definition=initial;else region_definition.reset();
    //Keep the legacy diagnostic's sourceLOD5 slots first. Every other level
    //is decoded explicitly; an empty original collector stays empty.
    for(unsigned lod:{5u,0u,1u,2u,3u,4u}){
        auto&g=lods[lod];active_sections[lod]=selection?source_initial_model_sections(initial,*selection,lod):std::vector<unsigned>{};
        g.sections=active_sections[lod];
        if(prepare_region_variants){
            // Resource union only. Active submission below retains original
            // region order and duplicate collector entries after every change.
            if(selection)g.sections=source_model_region_resource_sections(initial,*selection,lod);
            else for(const auto &region:initial.render_sections)for(const auto &permutation:region) {
                const auto section=permutation[lod];
                if(section>=0 && std::find(g.sections.begin(),g.sections.end(),unsigned(section))==g.sections.end())
                    g.sections.push_back(unsigned(section));
            }
            g.model=cache.load_model_sections(object.definition,lod==5,object.variant,lod,g.sections);
        }else g.model=cache.load_model(object.definition,lod==5,object.variant,*selection,lod);
        g.authored_parts=cache.load_source_transparent_model_parts(render_model,g.sections);
        if(g.model.vertex_origins.size()!=g.model.mesh.vertices.size())
            throw FormatError("resident object geometry lacks source vertex identities: "+g.model.name);
        for(const auto&origin:g.model.vertex_origins)
            if(std::find(g.sections.begin(),g.sections.end(),origin.section)==g.sections.end())
                throw FormatError("resident object geometry differs from source collector: "+g.model.name);
        if(prt && !g.model.mesh.vertices.empty() && !cache.apply_source_prt_vertices(g.model,render_model,lod))
            throw FormatError("resident PRT geometry has no exact source LOD stream: "+g.model.name);
        if(lod!=5){
            if(g.model.bones.size()!=lods[5].model.bones.size() ||
                g.model.checksum!=lods[5].model.checksum || g.model.animation!=lods[5].model.animation)
                throw FormatError("resident object LOD changed its source hierarchy: "+g.model.name);
            //OnlyLOD5 owns the authored material table. Lower levels retain
            //source material indices in vertices and use those same entries.
            g.model.mesh.materials.clear();
        }
    }
}
void SourceObjectGeometry::regions(const SourceInitialModelSelection &selection){
    if(!region_definition)throw FormatError("object geometry has no prepared region transition bank");
    // A section list depends only on this resident definition, a resolved
    // permutation bank and the LOD. The scene still checks the live variant.
    if(selection.resolved() && active_permutations && *active_permutations==selection.permutations)return;
    active_permutations.reset();
    bool changed=false;
    for(unsigned lod=0;lod<6;++lod){auto sections=source_initial_model_sections(*region_definition,selection,lod);
        for(auto section:sections)if(std::find(lods[lod].sections.begin(),lods[lod].sections.end(),section)==lods[lod].sections.end())
            throw FormatError("active model region selected an unprepared resident section");
        changed|=sections!=active_sections[lod];active_sections[lod]=std::move(sections);
    }
    if(changed)invalidate_views();
    active_permutations=selection.permutations;
}
std::vector<SourceObjectGeometry::PartRun> SourceObjectGeometry::active_runs(unsigned lod)const{
    if(!region_definition)return part_runs.at(lod);
    std::vector<PartRun> result;
    for(auto section:active_sections.at(lod))for(const auto &run:part_runs.at(lod))
        if(parts.at(lod).at(run.part).section==section)result.push_back(run);
    return result;
}
SourceObjectGeometry::ViewDraw SourceObjectGeometry::active_draw(unsigned lod)const{
    ViewDraw result;const auto &g=lods.at(lod);publish_pending(lod);
    for(const auto &run:active_runs(lod)){
        const auto vertices=std::span(g.vertices).subspan(run.first,run.count);
        result.vertices.insert(result.vertices.end(),vertices.begin(),vertices.end());
        for(std::size_t n=run.first;n<run.first+run.count;++n)result.ordinals.push_back(std::uint32_t(n));
        result.ordinary_lighting|=parts[lod].at(run.part).ordinary.at(0);
    }
    return result;
}
SourceObjectGeometry::Stats SourceObjectGeometry::prepare(const Cache&cache,const ObjectColors&colors,
    std::span<const Transform>world_nodes,const SourcePrtLighting&sh,Mesh&mesh,
    std::optional<float> camouflage,std::optional<Vec3> retained_incident){
    publish_pending();
    retained_prt.reset();
    pose_publications.fill({});invalidate_views();
    Stats counts;std::array<std::vector<SourcePrtSectionBank>,6>banks;
    for(unsigned lod=0;lod<6;++lod)if(prt && !lods[lod].sections.empty()){
        banks[lod]=source_prt_section_banks(cache,lods[lod].model,*prt,lod,lods[lod].sections,world_nodes,sh,retained_incident);
        counts.union_section_banks+=unsigned(banks[lod].size());
    }
    counts.section_banks=unsigned(banks[5].size());
    std::shared_ptr<const VertexProgramBank>first_bank;
    for(unsigned lod:{5u,0u,1u,2u,3u,4u})if(!banks[lod].empty()){first_bank=banks[lod].front().bank;break;}
    const auto&source=lods[5].model.mesh.materials;
    shader_definitions.clear();shader_definitions.reserve(source.size());
    for(auto material:source){
        if(material.source_shader_datum==0xffffffffu)
            shader_definitions.push_back({});
        else {
            shader_definitions.push_back(cache.load_source_shader_lod_definition(material.source_shader_datum));
            if(shader_definitions.back().thresholds.size()!=material.lods.size())
                throw FormatError("object shader LOD bank differs from authored template: "+material.name);
        }
        if(!material.lods.empty()){
            if(prepare_dynamic_material(cache,material,{},true,camouflage))++counts.dynamic_materials;
            else{
                if(!prt || !first_bank || !prepare_prt_material(cache,material,first_bank))
                    throw FormatError("object authored shader requires unresolved source inputs: "+material.name);
                ++counts.prt_materials;
            }
        }
    }
    first_material=unsigned(mesh.materials.size());
    std::map<std::pair<unsigned,unsigned>,unsigned>ordinary;
    for(unsigned lod:{5u,0u,1u,2u,3u,4u}){
        auto&g=lods[lod];std::map<std::tuple<unsigned,unsigned,unsigned>,unsigned>projected_slots;
        std::map<std::pair<unsigned,unsigned>,unsigned>part_indices;
        for(unsigned i=0;i<g.model.mesh.vertices.size();++i){
            const auto source_material=g.model.mesh.vertices[i].material;
            if(source_material>=source.size() || source[source_material].lods.empty())
                throw FormatError("resident object face has no authored shader: "+g.model.name);
            const auto &origin=g.model.vertex_origins[i];const unsigned section=origin.section;
            auto [part_index,new_part]=part_indices.try_emplace(std::pair{section,unsigned(origin.part)},unsigned(parts[lod].size()));
            if(new_part) {
                const auto section_bank=std::find_if(g.authored_parts.sections.begin(),g.authored_parts.sections.end(),
                    [&](const auto&s){return s.section==section;});
                if(section_bank==g.authored_parts.sections.end() || origin.part>=section_bank->parts.size())
                    throw FormatError("resident object face has no literal source part: "+g.model.name);
                const auto &authored=section_bank->parts[origin.part];
                if(authored.material!=int(source_material) || authored.shader!=source[source_material].source_shader_datum)
                    throw FormatError("resident object part shader differs from expanded face: "+g.model.name);
                Part part{section,origin.part,source_material,authored.lod_scale>0?authored.lod_scale:1,{}, {}};
                for(unsigned shader_lod=0;shader_lod<source[source_material].lods.size();++shader_lod) {
                    const bool is_prt=bool(source[source_material].lods[shader_lod].available_layers&(1u<<5));
                    unsigned target{};
                    if(is_prt) {
                        auto[at,inserted]=projected_slots.try_emplace(std::tuple{section,source_material,shader_lod});
                        if(inserted) {
                            const auto bank=std::find_if(banks[lod].begin(),banks[lod].end(),[&](const auto&b){return b.section==section;});
                            if(bank==banks[lod].end())throw FormatError("resident PRT face has no exact section/LOD bank: "+g.model.name);
                            auto material=source[source_material];material.selected_shader_lod=shader_lod;
                            if(!prepare_prt_material(cache,material,bank->bank))
                                throw FormatError("resident PRT shader LOD requires unresolved source pass: "+material.name);
                            apply_object_colors(material,colors);at->second=unsigned(mesh.materials.size());
                            mesh.materials.push_back(std::move(material));slots.push_back({at->second,section,lod,true,shader_lod});
                            ++counts.union_prt_materials;if(lod==5 && shader_lod==0)++counts.resident_prt_materials;
                        }
                        target=at->second;
                    } else {
                        union_ordinary_lighting=true;
                        auto[at,inserted]=ordinary.try_emplace(std::pair{source_material,shader_lod});
                        if(inserted) {
                            auto material=source[source_material];material.selected_shader_lod=shader_lod;
                            if(!prepare_dynamic_material(cache,material,{},true,camouflage))
                                throw FormatError("resident dynamic shader LOD requires unresolved source pass: "+material.name);
                            apply_object_colors(material,colors);at->second=unsigned(mesh.materials.size());
                            mesh.materials.push_back(std::move(material));slots.push_back({at->second,section,lod,false,shader_lod});
                            ++counts.union_dynamic_materials;if(lod==5 && shader_lod==0)++counts.resident_dynamic_materials;
                        }
                        target=at->second;
                    }
                    part.materials.push_back(target);part.ordinary.push_back(!is_prt);
                }
                parts[lod].push_back(std::move(part));
            }
            const auto &part=parts[lod].at(part_index->second);
            if(part.source_material!=source_material)throw FormatError("source object part changed shader within expanded vertices");
            vertex_parts[lod].push_back(part_index->second);
            g.vertex_materials.push_back(part.materials.at(0));
            g.ordinary_lighting=g.ordinary_lighting || part.ordinary.at(0);
        }
        // Retain the exact expanded encounter order, including disjoint runs
        // of the same part. pose_world validates that this topology is stable.
        auto &runs=part_runs[lod];runs.clear();
        for(std::size_t i=0;i<vertex_parts[lod].size();) {
            const auto part=vertex_parts[lod][i];auto end=i+1;
            while(end<vertex_parts[lod].size() && vertex_parts[lod][end]==part)++end;
            runs.push_back({i,end-i,part});i=end;
        }
    }material_count=unsigned(mesh.materials.size())-first_material;
    for(auto&g:lods){if(g.vertices.size()!=g.vertex_materials.size())throw FormatError("resident geometry pose missing");
        for(unsigned i=0;i<g.vertices.size();++i)g.vertices[i].material=g.vertex_materials[i];}
    return counts;
}
void SourceObjectGeometry::pose_world(const std::function<std::vector<Vertex>(const RenderModel&)>&pose){
    pending_poses.fill({});
    pose_publications.fill({});invalidate_views();
    for(auto&g:lods){g.vertices=pose(g.model);g.palette.clear();g.deferred=false;
        if(g.vertices.size()!=g.model.mesh.vertices.size())throw FormatError("resident WORLD pose changed source vertex order");
        if(!g.vertex_materials.empty())
            for(unsigned i=0;i<g.vertices.size();++i)g.vertices[i].material=g.vertex_materials.at(i);
    }
}
void SourceObjectGeometry::pose_world_lod(unsigned lod,const std::function<ModelSkinWorldPose(const RenderModel&)>&pose){
    pose_publications.at(lod)={};pending_poses[lod]={};
    invalidate_pose(lod);
    auto&g=lods.at(lod);auto posed=pose(g.model);
    if(posed.vertices.size()!=g.model.mesh.vertices.size())throw FormatError("resident WORLD pose changed source vertex order");
    g.vertices=std::move(posed.vertices);g.palette=std::move(posed.palette);g.deferred=posed.gpu;
    if(!g.vertex_materials.empty())
        for(unsigned i=0;i<g.vertices.size();++i)g.vertices[i].material=g.vertex_materials.at(i);
}
void SourceObjectGeometry::pose_world_lod_view(unsigned lod,const std::function<ModelSkinWorldPoseView(const RenderModel&)>&pose){
    pose_publications.at(lod)={};pending_poses[lod]={};
    invalidate_pose(lod);
    auto&g=lods.at(lod);const auto posed=pose(g.model);
    if(posed.vertices.size()!=g.model.mesh.vertices.size())throw FormatError("resident WORLD pose changed source vertex order");
    g.vertices.assign(posed.vertices.begin(),posed.vertices.end());
    g.palette.assign(posed.palette.begin(),posed.palette.end());g.deferred=posed.gpu;
    if(!g.vertex_materials.empty())
        for(unsigned i=0;i<g.vertices.size();++i)g.vertices[i].material=g.vertex_materials.at(i);
}
void SourceObjectGeometry::pose_world_lod_cached_view(unsigned lod,
    const std::function<CachedWorldPose(const RenderModel&)>&producer,bool verify) {
    auto &g=lods.at(lod);
    CachedWorldPose result;
    try {result=producer(g.model);}
    catch(...) {pose_publications.at(lod)={};pending_poses[lod]={};invalidate_views();throw;}
    static const bool eager=[]{const auto *e=std::getenv("HALO2_REFERENCE_EAGER_LOD_PUBLICATION");return e && *e;}();
    const PosePublication key{result.owner,result.publication,result.cpu_on_demand};
    auto* selection=skin_selection_stats(result.source);
    if(selection)selection->consider(result.cpu_on_demand);
    std::vector<Vertex> immediate;
    if(result.cpu_on_demand) {
        if(!result.pose.gpu || !key.owner || !key.publication ||
           result.pose.vertices.size()!=g.model.mesh.vertices.size())
            throw FormatError("Delayed WORLD skin lacks its admitted resident bank");
        if(eager || verify) {
            immediate=materialize_resident_skin(g.model,result.pose.palette);
            result.pose={immediate,{},false};
        }
    }
    if(key.owner && key.publication && pose_publications.at(lod)==key) {
        if(verify) {
            publish_pending(lod);
            const auto &pose=result.pose;
            bool same=g.deferred==pose.gpu && g.vertices.size()==pose.vertices.size() &&
                g.palette.size()==pose.palette.size() && (g.palette.empty() ||
                !std::memcmp(g.palette.data(),pose.palette.data(),pose.palette.size_bytes()));
            for(std::size_t n=0;same&&n<g.vertices.size();++n) {
                Vertex expected;std::memcpy(&expected,&pose.vertices[n],sizeof expected);
                if(!g.vertex_materials.empty())expected.material=g.vertex_materials.at(n);
                same=!std::memcmp(&expected,&g.vertices[n],sizeof expected);
            }
            if(!same)throw FormatError("Native cached WORLD publication differs from fresh material-remapped bank");
            static std::atomic<std::uint64_t> verified{};
            const auto count=verified.fetch_add(1,std::memory_order_relaxed)+1;
            if(count==1||count%4096==0)
                std::fprintf(stderr,"Native machine pose publication: verified=%llu complete banks\n",
                    static_cast<unsigned long long>(count));
        } else if(pending_poses[lod].active) {
            // Same publication: the recorded pose still names this storage.
            pending_poses[lod].pose=result.pose;
        }
        return;
    }
    // HALO2_REFERENCE_EAGER_LOD_PUBLICATION=1 copies every bank here, as before.
    if(eager || verify) {
        pose_world_lod_view(lod,[&](const RenderModel&){return result.pose;});
        pose_publications.at(lod)=key;
        return;
    }
    pose_publications.at(lod)={};pending_poses[lod]={};
    invalidate_pose(lod);
    if(result.pose.vertices.size()!=g.model.mesh.vertices.size())
        throw FormatError("resident WORLD pose changed source vertex order");
    pending_poses[lod]={result.pose,true,result.source};
    pose_publications.at(lod)=key;
    if(key.cpu_on_demand && selection)selection->defer(result.pose.vertices.size());
    if(key.cpu_on_demand)if(auto* counts=lod_skin_stats()) {
        ++counts->banks;counts->vertices+=result.pose.vertices.size();
    }
}
void SourceObjectGeometry::publish_pending(unsigned lod)const {
    auto &pending=pending_poses.at(lod);
    if(!pending.active)return;
    // Logically const. Reconstruct the CPU pose only if this LOD is read,
    // then use the same material remap as pose_world_lod_view.
    auto &g=const_cast<Lod&>(lods[lod]);
    const auto pose=pending.pose;
    if(pose_publications.at(lod).cpu_on_demand) {
        g.vertices=materialize_resident_skin(g.model,pose.palette);
        g.palette.clear();g.deferred=false;
        if(auto* stats=skin_selection_stats(pending.source))stats->consume(g.vertices.size());
        if(auto* counts=lod_skin_stats()) {
            ++counts->consumed;counts->consumed_vertices+=g.vertices.size();
        }
    } else {
        g.vertices.assign(pose.vertices.begin(),pose.vertices.end());
        g.palette.assign(pose.palette.begin(),pose.palette.end());g.deferred=pose.gpu;
    }
    if(!g.vertex_materials.empty())
        for(unsigned i=0;i<g.vertices.size();++i)g.vertices[i].material=g.vertex_materials.at(i);
    pending={};
}
std::shared_ptr<ModelSkinGeometry> SourceObjectGeometry::view_skin(unsigned view_index,std::uint32_t owner,
    std::uint32_t definition,std::uint32_t render_model)const{
    const auto &retained=view_selection.at(view_index);const auto &draw=views.at(view_index);
    if(!retained.valid)return nullptr;
    const auto &g=lods.at(retained.lod);publish_pending(retained.lod);
    if(!g.deferred || draw.vertices.empty())return nullptr;
    if(draw.ordinals.size()!=draw.vertices.size())throw FormatError("deferred object view lacks its source ordinals");
    auto gpu=std::make_shared<ModelSkinGeometry>();
    gpu->owner=owner;gpu->definition=definition;gpu->render_model=render_model;gpu->lod=retained.lod;
    gpu->vertices=draw.vertices;gpu->source_vertices=draw.ordinals;gpu->palette=g.palette;
    gpu->bindings.reserve(draw.ordinals.size());
    for(const auto ordinal:draw.ordinals)gpu->bindings.push_back(g.model.skin.at(ordinal));
    // model_skin_world_pose admitted the whole local bank with this palette;
    // select() only filtered records and assigned materials.
    gpu->arithmetic_admitted=true;
    return gpu;
}
void SourceObjectGeometry::pose_world_nodes(std::span<const Transform> nodes){
    std::array<std::vector<Vertex>,6> posed;
    std::array<std::exception_ptr,6> errors;
    native_parallel_for(lods.size(),[&](std::size_t lod) {
        try{posed[lod]=skin_model_world_nodes(lods[lod].model,nodes);}
        catch(...){errors[lod]=std::current_exception();}
    });
    // Publish exactly as pose_world: a failing LOD leaves earlier LODs posed.
    unsigned next=0;
    pose_world([&](const RenderModel&) {
        const auto lod=next++;
        if(errors[lod])std::rethrow_exception(errors[lod]);
        return std::move(posed[lod]);
    });
}
std::vector<SourcePrtMaterialBank> SourceObjectGeometry::owner_banks(const Cache&cache,
    std::span<const Transform>world_nodes,const SourcePrtLighting&sh,unsigned lod,std::optional<Vec3> retained_incident)const {
    const auto &g=lods.at(lod);std::vector<SourcePrtMaterialBank> result;
    if(!prt || active_sections[lod].empty())return result;
    const auto banks=source_prt_section_banks(cache,g.model,*prt,lod,active_sections[lod],world_nodes,sh,retained_incident);
    for(const auto &slot:slots)if(slot.prt && slot.lod==lod) {
        const auto bank=std::find_if(banks.begin(),banks.end(),[&](const auto &b){return b.section==slot.section;});
        if(bank!=banks.end())result.push_back({slot.material,bank->bank,slot.section});
    }
    return result;
}
// Each geometry owns the resident six-LOD section union, inverse binds and
// coefficient definition. Forked scenes share only immutable publications.
struct SourceObjectGeometry::PrtPublication {
    const Cache* source{};
    std::shared_ptr<const SourcePrtLighting> lighting;
    std::vector<Transform> nodes;
    struct Coefficients {unsigned section;VertexProgramBank value;};
    std::array<std::vector<Coefficients>,6> banks;
    RetainedPrtLighting parts;
    ModelPoseEffects effects;
};
bool SourceObjectGeometry::update_banks(const Cache&cache,std::span<const Transform>world_nodes,
    const std::shared_ptr<const SourcePrtLighting>&sh,Mesh&mesh){
    if(!prt)return false;
    if(!sh)throw FormatError("Resident PRT geometry lost its lighting input");
    static const bool reference=std::getenv("HALO2_REFERENCE_OBJECT_PRT_BANKS")!=nullptr;
    static const bool reference_parts=std::getenv("HALO2_REFERENCE_OBJECT_PRT_LIGHTING")!=nullptr;
    static const bool report=std::getenv("HALO2_LOCAL_PUBLICATION_STATS")!=nullptr;
    struct Stats {
        std::uint64_t builds{},hits{};
        ~Stats(){std::fprintf(stderr,"Object PRT banks: builds=%llu hits=%llu\n",
            (unsigned long long)builds,(unsigned long long)hits);}
    };
    const auto before=ModelPoseEffects::capture();
    const bool compatible=!reference && retained_prt && retained_prt->source==&cache && retained_prt->lighting==sh;
    const bool reuse=compatible && retained_prt->nodes.size()==world_nodes.size() &&
        (world_nodes.empty() || !std::memcmp(retained_prt->nodes.data(),world_nodes.data(),world_nodes.size_bytes())) &&
        retained_prt->effects.covered_by(before);
    std::shared_ptr<PrtPublication> next;
    std::optional<PrtLightingBatch> batch;
    if(!reuse && !reference && before.available && before.normal) {
        next=std::make_shared<PrtPublication>();
        next->source=&cache;next->lighting=sh;
        next->nodes.assign(world_nodes.begin(),world_nodes.end());
        // A changed pose can leave most sampled nodes untouched. Each
        // sample and projection checks its own operands and FP effects.
        if(!reference_parts && (before.mxcsr&0x1f80u)==0x1f80u && (before.control&0x3fu)==0x3fu)
            batch.emplace(*prt,*sh,next->parts,compatible?&retained_prt->parts:nullptr);
    }
    // Always validate and publish the current slot bindings, even on a hit.
    // Another owner or a restored presentation can have replaced them.
    for(unsigned lod=0;lod<6;++lod){const auto&g=lods[lod];
        if(g.sections.empty())continue;
        // Checkpoint restore uses pointer identity to detect changes in an
        // external material. Keep only values and allocate one fresh owner
        // per section, shared by all of that section's material slots.
        std::vector<SourcePrtSectionBank> banks;
        if(reuse) {
            banks.reserve(retained_prt->banks[lod].size());
            for(const auto& record:retained_prt->banks[lod])
                banks.push_back({record.section,std::make_shared<const VertexProgramBank>(record.value)});
        } else {
            banks=batch?batch->sections(cache,g.model,lod,g.sections,world_nodes):
                source_prt_section_banks(cache,g.model,*prt,lod,g.sections,world_nodes,*sh);
            if(next) {
                next->banks[lod].reserve(banks.size());
                for(const auto& bank:banks)next->banks[lod].push_back({bank.section,*bank.bank});
            }
        }
        for(const auto&slot:slots)if(slot.prt && slot.lod==lod){
            const auto bank=std::find_if(banks.begin(),banks.end(),[&](const auto&b){return b.section==slot.section;});
            if(bank==banks.end())throw FormatError("current resident PRT section/LOD bank missing");
            auto&material=mesh.materials.at(slot.material);
            if(!material.environment_pass || material.environment_pass->forward_vertex!=9)
                throw FormatError("resident PRT material slot was replaced");
            material.environment_pass->vertex_bank=bank->bank;
        }
    }
    if(next) {
        next->effects.record(before);
        retained_prt=std::move(next);
    }
    if(report) {
        thread_local Stats stats;
        if(reuse)++stats.hits;else ++stats.builds;
    }
    return reuse;
}
SourceObjectGeometry::ViewDraw SourceObjectGeometry::selected_section(unsigned lod,unsigned section,
    const SourceModelShaderCollector& collector,const SourceModelShaderView& view)const {
    const auto &g=lods.at(lod);publish_pending(lod);
    return selected_section_vertices(lod,section,collector,view,g.vertices);
}
SourceObjectGeometry::ViewDraw SourceObjectGeometry::selected_section_world(unsigned lod,unsigned section,
    const SourceModelShaderCollector& collector,const SourceModelShaderView& view,
    std::span<const Transform> nodes,ModelWorldPoseCache *view_pose)const {
    const auto& model=lods.at(lod).model;
    // A retained main-view section owns its output. Only the immutable WORLD
    // skin may be shared across draws; shader selection still runs per draw.
    if(view_pose) {
        static const bool reference=[] {
            const auto *e=std::getenv("HALO2_REFERENCE_OBJECT_VIEW_SKINS");return e && *e;
        }();
        if(!reference) {
            const auto pose=view_pose->update_preserving_effects(model,nodes);
            return selected_section_vertices(lod,section,collector,view,pose.vertices);
        }
    }
    const auto vertices=skin_model_world_nodes(model,nodes);
    return selected_section_vertices(lod,section,collector,view,vertices);
}
SourceObjectGeometry::ViewDraw SourceObjectGeometry::selected_section_pose(unsigned lod,unsigned section,
    const SourceModelShaderCollector& collector,const SourceModelShaderView& view,
    std::span<const Vertex> vertices)const {
    if(vertices.size()!=lods.at(lod).model.mesh.vertices.size())
        throw FormatError("frame-owned WORLD pose changed source vertex order");
    return selected_section_vertices(lod,section,collector,view,vertices);
}
SourceObjectGeometry::ViewDraw SourceObjectGeometry::selected_section_vertices(unsigned lod,unsigned section,
    const SourceModelShaderCollector& collector,const SourceModelShaderView& view,
    std::span<const Vertex> vertices)const {
    return section_plan(lod,section,collector,view,vertices.size()).gather(vertices);
}
std::shared_ptr<const SourceObjectGeometry::ViewDraw> SourceObjectGeometry::retain_section_world(
    unsigned lod,unsigned section,const SourceModelShaderCollector& collector,const SourceModelShaderView& view,
    std::span<const Transform> nodes,ModelWorldPoseCache& pose,SelectedObjectSections& selections,std::uint8_t alpha)const {
    static const bool reference=[] {
        const auto* e=std::getenv("HALO2_REFERENCE_OBJECT_VIEW_SKINS");return e && *e;
    }();
    if(reference) {
        auto result=std::make_shared<ViewDraw>(selected_section_world(lod,section,collector,view,nodes));
        const auto stipple=source_shader_instance_stipple_level(alpha);
        for(auto& vertex:result->vertices)vertex.source_stipple_level=stipple;
        return result;
    }
    const auto vertices=pose.update_preserving_effects(lods.at(lod).model,nodes).vertices;
    auto plan=section_plan(lod,section,collector,view,vertices.size());
    plan.stipple=source_shader_instance_stipple_level(alpha);
    return selections.select(&pose,lod,section,vertices,std::move(plan));
}
ObjectSectionPlan SourceObjectGeometry::section_plan(unsigned lod,unsigned section,
    const SourceModelShaderCollector& collector,const SourceModelShaderView& view,std::size_t size)const {
    const auto& geometry=lods.at(lod);ObjectSectionPlan result;
    if(size!=geometry.model.mesh.vertices.size())
        throw FormatError("source-selected model WORLD pose changed its complete vertex order");
    if(std::find(geometry.sections.begin(),geometry.sections.end(),section)==geometry.sections.end())
        throw FormatError("completed source model selected an unprepared section/LOD");
    const bool reference=reference_view_section_bindings();
    for(const auto& run:part_runs.at(lod)) {
        const auto& part=parts.at(lod).at(run.part);if(part.section!=section)continue;
        const auto choice=source_model_shader_part(collector,part.lod_scale,shader_definitions.at(part.source_material),view).choice;
        if(!choice.accepted || choice.index<0)continue;
        const auto selected=unsigned(choice.index),material=part.materials.at(selected);
        result.runs.push_back({run.first,run.count,material});
        const bool ordinary=part.ordinary.at(selected);
        result.ordinary|=ordinary;
        result.prt|=view_section_uses_prt(ordinary,material,slots,reference);
    }
    return result;
}
std::vector<SourcePrtMaterialBank> SourceObjectGeometry::selected_prt_banks(unsigned lod,unsigned section,
    std::shared_ptr<const VertexProgramBank> bank)const {
    std::vector<SourcePrtMaterialBank> result;
    for(const auto& slot:slots)if(slot.prt && slot.lod==lod && slot.section==section)
        result.push_back({slot.material,bank,section});
    if(!result.empty() && !bank)throw FormatError("completed PRT source draw has no original coefficient bank");
    return result;
}
SourceObjectViewSelection SourceObjectGeometry::select(std::size_t object,std::uint32_t handle,Vec3 center,
    float radius,const SourceObjectViewLod&view){
    return select(object,handle,center,radius,view,previous_lod);
}
void SourceObjectGeometry::invalidate_pose(unsigned lod)noexcept {
    if(reference_view_copy())return invalidate_views();
    for(auto &selection:view_selection)if(selection.lod==lod)selection.valid=false;
}
std::uint64_t SourceObjectGeometry::view_vertex_revision(unsigned index) {
    auto &selection=view_selection.at(index);
    if(!selection.valid)return 0;
    if(!selection.vertex_revision)selection.vertex_revision=source_vertex_revision();
    return selection.vertex_revision;
}
SourceObjectGeometry::ViewDraw SourceObjectGeometry::take_view(unsigned index,CpuDrawReceipt *receipt) {
    auto &draw=views.at(index);
    auto &selection=view_selection[index];
    if(receipt) {
        receipt->publication=0;
        if(index==0 && selection.valid && selection.shader && selection.ordinals_valid &&
           !draw.vertices.empty() && draw.vertices.size()==draw.ordinals.size()) {
            const auto lod=selection.lod;
            const auto &pose=pose_publications[lod];
            const auto &pending=pending_poses[lod];
            if(pose.owner && pose.publication && !pose.cpu_on_demand &&
               !(pending.active?pending.pose.gpu:lods[lod].deferred)) {
                // Preserve section order and duplicates even when the next
                // object selects another permutation of this same definition.
                receipt->sections=active_sections[lod];
                receipt->selection=std::move(selection);
                receipt->model=&lods[lod].model;
                receipt->pose_owner=pose.owner;
                receipt->material_base=first_material;
                receipt->records=draw.vertices.data();
                receipt->indices=draw.ordinals.data();
                receipt->count=draw.vertices.size();
                receipt->ordinary=draw.ordinary_lighting;
                receipt->publication=pose.publication;
            }
        }
    }
    selection={};
    return std::exchange(draw,{});
}
SourceObjectGeometry::LodChoice SourceObjectGeometry::lod_choice(std::size_t object,std::uint32_t handle,Vec3 center,
    float radius,const SourceObjectViewLod&view,const std::array<std::int8_t,4>&owner_previous_lod)const{
    if(view.view_index>=owner_previous_lod.size() || !view.input)
        throw FormatError("source object view requires a valid player bank and explicit distance producer");
    LodChoice out;out.input=view.input(object,handle,center,radius);
    const auto &input=out.input;
    if(!std::isfinite(input.draw_metric) || input.draw_metric<0 || !std::isfinite(radius) || radius<0)
        throw FormatError("source object view distance/sphere is invalid");
    float metric=input.draw_metric;
    if(view.source_4ba019)metric*=.3f;
    if(input.control_flags&4u)metric*=1.7f;
    out.choice=source_geometry_lod_choice(lod_definition,metric,owner_previous_lod[view.view_index]);
    out.lod=unsigned(source_geometry_lod_cap(out.choice,view.detail_policy.value_or(source_geometry_lod_policy(view.local_players)),input.object_flags,bool(prt)));
    return out;
}
unsigned SourceObjectGeometry::choose_lod(std::size_t object,std::uint32_t handle,Vec3 center,float radius,
    const SourceObjectViewLod&view,const std::array<std::int8_t,4>&owner_previous_lod)const{
    return lod_choice(object,handle,center,radius,view,owner_previous_lod).lod;
}
SourceObjectViewSelection SourceObjectGeometry::select(std::size_t object,std::uint32_t handle,Vec3 center,
    float radius,const SourceObjectViewLod&view,std::array<std::int8_t,4>&owner_previous_lod,
    PreviousCpuDraw *previous_draw){
    const auto [input,choice,lod]=lod_choice(object,handle,center,radius,view,owner_previous_lod);
    auto &draw=views[view.view_index];
    auto &retained=view_selection[view.view_index];
    const auto &geometry=lods[lod];
    const auto &pending=pending_poses[lod];
    const auto *reference=std::getenv("HALO2_REFERENCE_VERTEX_OBJECT_SELECTION");
    const auto *verify=std::getenv("HALO2_VERIFY_OBJECT_VIEW_REUSE");
    // The shader path replaces every selected material. Read the cached
    // WORLD pose directly and leave the full remapped copy pending for
    // readers that actually need it (including checkpoints). No span
    // escapes this selection. Keep the checked publication for bad maps.
    if(pending.active && (!view.shader || (reference && *reference) || (verify && *verify) ||
       pending.pose.gpu || (!geometry.vertex_materials.empty() &&
       geometry.vertex_materials.size()<pending.pose.vertices.size())))publish_pending(lod);
    const auto vertices=pending.active?pending.pose.vertices:std::span<const Vertex>(geometry.vertices);
    std::vector<unsigned> selected;
    if(view.shader && !vertices.empty()) {
        const auto collector=source_model_shader_collector(center,radius,*view.shader);
        selected.reserve(parts[lod].size());
        for(const auto &part:parts[lod]) {
            const auto shader=source_model_shader_part(collector,part.lod_scale,shader_definitions.at(part.source_material),*view.shader);
            if(!shader.choice.accepted || shader.choice.index<0)selected.push_back(0xffffffffu);
            else {
                const auto index=unsigned(shader.choice.index);
                if(index>=part.materials.size())throw FormatError("selected object shader LOD outside resident part bank");
                selected.push_back(index);
            }
        }
    }
    const auto *rebuild=std::getenv("HALO2_REFERENCE_REBUILD_OBJECT_VIEWS");
    if(previous_draw && view.local_players==1 && view.view_index==0 && view.shader &&
       !reference_view_copy() && !(reference && *reference) && !(rebuild && *rebuild) &&
       !retained.valid && !retained.ordinals_valid && draw.vertices.empty() && draw.ordinals.empty()) {
        // choose_lod and select invoke the input independently. Validate the
        // actual selected bank here, after both calls and all shader choices.
        auto &old=*previous_draw;
        auto &key=old.receipt;
        const auto &pose=pose_publications[lod];
        if(key.publication && key.publication==pose.publication && key.pose_owner==pose.owner &&
           !pose.cpu_on_demand && !(pending.active?pending.pose.gpu:geometry.deferred) &&
           key.model==&geometry.model && key.material_base==first_material &&
           key.selection.lod==lod && key.selection.parts==selected && key.sections==active_sections[lod] &&
           key.count==old.vertices.size() && key.count==old.ordinals.size() &&
           key.records==old.vertices.data() && key.indices==old.ordinals.data() &&
           key.ordinary==old.ordinary_lighting) {
            key.publication=0;
            draw.vertices=std::move(old.vertices);
            draw.ordinals=std::move(old.ordinals);
            draw.ordinary_lighting=old.ordinary_lighting;
            retained=std::move(key.selection);
            old.reused=true;
        }
    }
    // Selection, history and lighting still run for every current owner/view.
    // A draw depends only on this immutable posed LOD and its exact part
    // bindings. Reposing one LOD invalidates its vertices, but the source
    // ordinals survive until the part selection or active sections change.
    const bool same_parts=!(reference && *reference) && !(rebuild && *rebuild) &&
        (retained.valid || retained.ordinals_valid) && retained.lod==lod &&
        retained.shader==bool(view.shader) && retained.parts==selected;
    const bool reuse=same_parts && retained.valid;
    const bool fast=!reference_view_copy() && !(verify && *verify) && !(rebuild && *rebuild);
    const bool keep_ordinals=fast && same_parts && retained.ordinals_valid && view.shader;
    auto *stats=object_view_stats();
    if(!reuse || (verify && *verify)) {
        ViewDraw previous;
        if(reuse)previous=draw;
        retained.valid=retained.ordinals_valid=false;
        draw.vertices.clear();if(!keep_ordinals)draw.ordinals.clear();draw.ordinary_lighting=false;
        if(!view.shader) {draw=active_draw(lod);}
        else if(!vertices.empty()) {
            draw.vertices.reserve(vertices.size());
            draw.ordinals.reserve(vertices.size());
            if(reference && *reference) {
                for(const auto &run:active_runs(lod))for(std::size_t i=run.first;i<run.first+run.count;++i) {
                    const auto part_index=vertex_parts[lod].at(i),shader_lod=selected.at(part_index);
                    if(shader_lod==0xffffffffu)continue;
                    const auto &part=parts[lod].at(part_index);
                    auto vertex=vertices[i];vertex.material=part.materials.at(shader_lod);
                    draw.vertices.push_back(vertex);draw.ordinary_lighting=draw.ordinary_lighting || part.ordinary.at(shader_lod);
                    draw.ordinals.push_back(std::uint32_t(i));
                }
            } else for(const auto &run:active_runs(lod)) {
                const auto shader_lod=selected.at(run.part);if(shader_lod==0xffffffffu)continue;
                const auto &part=parts[lod].at(run.part);const auto material=part.materials.at(shader_lod);
                const auto first=draw.vertices.size();const auto source=vertices.subspan(run.first,run.count);
                draw.vertices.insert(draw.vertices.end(),source.begin(),source.end());
                // Publication remapped every resident vertex to its part's
                // first shader slot. A pending pose is still unremapped.
                if(!fast || pending.active || shader_lod!=0 || geometry.vertex_materials.empty()) {
                    for(std::size_t i=first;i<draw.vertices.size();++i)draw.vertices[i].material=material;
                } else if(stats)stats->mapped.fetch_add(run.count,std::memory_order_relaxed);
                if(!keep_ordinals)
                    for(std::size_t i=run.first;i<run.first+run.count;++i)draw.ordinals.push_back(std::uint32_t(i));
                draw.ordinary_lighting=draw.ordinary_lighting || part.ordinary.at(shader_lod);
            }
        }
        if(keep_ordinals && draw.ordinals.size()!=draw.vertices.size())
            throw FormatError("updated object pose changed the selected ordinal count");
        if(reuse && (previous.ordinary_lighting!=draw.ordinary_lighting || previous.ordinals!=draw.ordinals ||
            previous.vertices.size()!=draw.vertices.size() ||
            (!draw.vertices.empty() && std::memcmp(previous.vertices.data(),draw.vertices.data(),draw.vertices.size()*sizeof(Vertex)))))
            throw FormatError("retained object view differs from rebuilt complete source vertices");
        retained={true,bool(view.shader),lod,std::move(selected),true};
    }
    if(stats) {
        stats->selected.fetch_add(draw.vertices.size(),std::memory_order_relaxed);
        if(reuse)stats->reused.fetch_add(draw.vertices.size(),std::memory_order_relaxed);
        else if(keep_ordinals)stats->ordinals.fetch_add(draw.vertices.size(),std::memory_order_relaxed);
    }
    if(!draw.vertices.empty())owner_previous_lod[view.view_index]=std::int8_t(lod);
    return {object,lod,choice.transition,draw.vertices.size(),input.draw_metric,handle};
}
void SourceObjectGeometry::reset_history() noexcept {invalidate_views();previous_lod.fill(-1);for(auto&v:views){v.vertices.clear();v.ordinary_lighting=v.prt_lighting=false;}}
bool SourceObjectGeometry::ordinary_lighting()const{
    return union_ordinary_lighting;
}
void SourceObjectGeometry::validate_material_rebase(unsigned before,unsigned after)const {
    publish_pending();
    if(!material_count)return;
    const auto validate=[&](unsigned value){
        if(value<before || std::uint64_t(value-before)+after>0xffffffffull)
            throw FormatError("Object material rebase lost its resident namespace");
    };
    validate(first_material);
    for(const auto&slot:slots)validate(slot.material);
    for(const auto&bank:parts)for(const auto&part:bank)for(auto value:part.materials)validate(value);
    for(const auto&lod:lods){for(auto value:lod.vertex_materials)validate(value);for(const auto&vertex:lod.vertices)validate(vertex.material);}
    for(const auto&view:views)for(const auto&vertex:view.vertices)validate(vertex.material);
}
void SourceObjectGeometry::rebase_materials(unsigned before,unsigned after) {
    publish_pending();
    pose_publications.fill({});
    validate_material_rebase(before,after);if(!material_count)return;
    const auto translate=[&](unsigned value){return value-before+after;};
    first_material=translate(first_material);
    for(auto&slot:slots)slot.material=translate(slot.material);
    for(auto&bank:parts)for(auto&part:bank)for(auto&value:part.materials)value=translate(value);
    for(auto&lod:lods){for(auto&value:lod.vertex_materials)value=translate(value);for(auto&vertex:lod.vertices)vertex.material=translate(vertex.material);}
    for(auto&view:views)for(auto&vertex:view.vertices)vertex.material=translate(vertex.material);
}
}
