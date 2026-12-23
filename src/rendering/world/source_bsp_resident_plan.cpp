#include "halo2/source_bsp_resident_plan.hpp"
#include "halo2/world_material.hpp"
#include <algorithm>
#include <bit>
#include <cstdlib>
#include <limits>
#include <set>

namespace halo2 {
namespace {
SourceBspDrawKey draw_key(const Vertex &v) {
    return {v.material,v.lightmap,v.bsp_cluster,v.source_section,v.source_part};
}
std::uint32_t narrowed(std::size_t value) {
    if(value>std::numeric_limits<std::uint32_t>::max())throw FormatError("BSP draw plan exceeds 32-bit range");
    return std::uint32_t(value);
}
}
SourceBspResidentPlan::SourceBspResidentPlan(std::span<const Vertex> vertices)
    :raw_vertices_(vertices.begin(),vertices.end()) {
    build_resident_geometry();
}
SourceBspResidentPlan::SourceBspResidentPlan(const Cache &cache,Mesh &mesh,std::size_t bsp,
    SourceBspResidentLighting lighting):SourceBspResidentPlan(cache,mesh,bsp,lighting,nullptr) {}
SourceBspResidentPlan::SourceBspResidentPlan(const Cache &cache,Mesh &mesh,std::size_t bsp,
    SourceBspResidentLighting lighting,const SourceTextureCameraBindingTu15 *texture_camera,bool live_texture_camera)
    :bsp_index_(bsp),geometry_(cache.load_source_bsp_admission(bsp)),
     parts_(cache.load_source_transparent_bsp_parts(bsp)),materials_(mesh.materials.size()),
     shader_index_(mesh.materials.size(),~0u),source_shaders_(mesh.materials.size(),0xffffffffu),raw_vertices_(mesh.vertices) {
    if(lighting!=SourceBspResidentLighting::static_lightmap &&
       lighting!=SourceBspResidentLighting::classification3)
        throw FormatError("unsupported explicit BSP resident lighting classification");
    if(texture_camera && live_texture_camera)
        throw FormatError("BSP camera material cannot mix an initial binding and a live producer");
    const auto prepare_camera=[&](Material &material,unsigned implementation) {
        return live_texture_camera?prepare_texture_camera_material(cache,material,implementation):
            texture_camera && prepare_texture_camera_default_material(cache,material,*texture_camera,implementation);
    };
    // Literal resident-bank construction from the unchanged ordinary scene.
    const unsigned roots=unsigned(mesh.materials.size());
    std::set<std::string> resolved_camera_materials;
    std::map<std::uint32_t,unsigned> definitions;
    for(unsigned root=0;root<roots;++root) {
        const auto &original=mesh.materials[root];
        if(original.source_shader_datum==0xffffffffu ||
            (original.water_pass && original.forward_vertex==8))continue;
        const auto shader=original.source_shader_datum;
        source_shaders_[root]=shader;
        auto [definition,inserted]=definitions.try_emplace(shader,narrowed(shaders_.size()));
        if(inserted)shaders_.push_back(cache.load_source_shader_lod_definition(shader));
        shader_index_[root]=definition->second;
        const auto raw=cache.load_material(shader);
        if(raw.lods.size()!=shaders_[definition->second].thresholds.size())
            throw FormatError("BSP shader template differs from source LOD bank");
        const bool per_vertex=original.per_vertex_lighting ||
            (original.environment_pass && original.environment_pass->per_vertex_lighting);
        if(lighting==SourceBspResidentLighting::classification3 &&
           !raw.lods.empty() && (raw.lods[0].available_layers&(1u<<3))) {
            auto material=raw;material.selected_shader_lod=0;
            if(!prepare_authored_lighting_material(cache,material) &&
               !prepare_camera(material,3))
                throw FormatError("BSP classification3 root requires unresolved source pass: "+raw.name);
            if((texture_camera || live_texture_camera) && raw.template_name=="shaders\\shader_templates\\texture_camera\\texture_camera")
                resolved_camera_materials.insert(raw.name);
            mesh.materials[root]=std::move(material);
        } else if((texture_camera || live_texture_camera) && !original.world_pass) {
            auto material=raw;material.selected_shader_lod=0;
            if(prepare_camera(material,per_vertex?1:0)) {
                resolved_camera_materials.insert(raw.name);mesh.materials[root]=std::move(material);
            }
        }
        auto &slots=materials_[root];slots.push_back(root);
        for(unsigned lod=1;lod<raw.lods.size();++lod) {
            auto material=raw;material.selected_shader_lod=lod;
            bool prepared=lighting==SourceBspResidentLighting::classification3
                ?prepare_authored_lighting_material(cache,material)
                :prepare_world_material(cache,material,per_vertex);
            if(!prepared && (texture_camera || live_texture_camera))prepared=prepare_camera(material,
                lighting==SourceBspResidentLighting::classification3?3:per_vertex?1:0);
            if(!prepared)
                throw FormatError("BSP shader LOD requires unresolved source pass: "+raw.name+" LOD"+std::to_string(lod));
            slots.push_back(unsigned(mesh.materials.size()));mesh.materials.push_back(std::move(material));
        }
    }
    // Remove only this exact old loader diagnostic after every same-name root
    // has a complete source binding. Other warnings and failed owners survive.
    std::erase_if(mesh.material_warnings,[&](const auto &warning) {
        for(const auto &name:resolved_camera_materials)if(warning==name+": material uses an unsupported rendering pass")
            return std::all_of(mesh.materials.begin(),mesh.materials.end(),[&](const auto &material) {
                return material.name!=name || (material.world_pass && material.forward_pass && material.rendering_gaps.empty());
            });
        return false;
    });
    std::set<std::array<std::uint32_t,2>> resident_lightmaps;
    for(const auto &v:mesh.vertices) {
        if(v.bsp_cluster==-1)continue;
        if(v.source_part==0xffffffffu || v.source_section==0xffffffffu)
            throw FormatError("BSP shader selection requires authored part identity");
        if(v.lightmap)for(const auto slot:materials_.at(v.material))resident_lightmaps.insert({slot,v.lightmap});
    }
    mesh.resident_material_lightmaps.assign(resident_lightmaps.begin(),resident_lightmaps.end());
    build_resident_geometry();
    index_sections();
}
void SourceBspResidentPlan::index_sections() {
    // Resolve the authored part-to-draw relation once. Camera coverage,
    // broken surfaces and shader choices stay live on every selection.
    std::map<std::pair<int,unsigned>,unsigned> first;
    next_part_.assign(resident_parts_.size(),~0u);
    for(unsigned id=0;id<resident_parts_.size();++id) {
        const auto &key=resident_parts_[id].original;
        if(key.geometry==-1)continue;
        const auto [it,inserted]=first.try_emplace(std::pair{key.geometry,key.part},id);
        if(!inserted) {
            if(resident_parts_[it->second].original.material!=key.material)
                throw FormatError("BSP authored part changed its material binding");
            next_part_[id]=it->second;
            it->second=id;
        }
    }
    const auto index=[&](int owner,const SourceTransparentPartSection& bank,SectionIndex& slots) {
        for(unsigned n=0;n<bank.parts.size();++n) {
            const auto it=first.find({owner,bank.parts[n].ordinal});
            if(it!=first.end())slots.push_back({n,it->second});
        }
    };
    cluster_parts_.resize(parts_.clusters.size());
    for(unsigned n=0;n<cluster_parts_.size();++n)index(int(n),parts_.clusters[n],cluster_parts_[n]);
    instance_parts_.resize(geometry_.instances.size());
    for(unsigned n=0;n<instance_parts_.size();++n) {
        const auto definition=geometry_.instances[n].definition;
        // Invalid definitions are still rejected at their original point
        // of admission, including when the object starts out hidden.
        if(definition>=0 && unsigned(definition)<parts_.instance_definitions.size())
            index(-2-int(n),parts_.instance_definitions[unsigned(definition)],instance_parts_[n]);
    }
}
void SourceBspResidentPlan::build_resident_geometry() {
    std::map<SourceBspDrawKey,unsigned> identities;
    for(const auto &v:raw_vertices_) {
        const auto [it,inserted]=identities.try_emplace(draw_key(v),unsigned(resident_parts_.size()));
        if(inserted)resident_parts_.push_back({it->first,0,0,v.source_stipple_level});
        auto &part=resident_parts_[it->second];
        if(part.uniform_stipple && *part.uniform_stipple!=v.source_stipple_level)part.uniform_stipple.reset();
        ++part.count;raw_part_.push_back(it->second);
    }
    std::vector<std::uint32_t> cursor;
    std::size_t first{};
    for(auto &part:resident_parts_) {
        part.first=narrowed(first);cursor.push_back(part.first);first+=part.count;
    }
    packed_vertices_.resize(first);
    for(unsigned i=0;i<raw_vertices_.size();++i)packed_vertices_[cursor[raw_part_[i]]++]=raw_vertices_[i];
}
std::vector<SourceBspPartBinding> SourceBspResidentPlan::unchanged_bindings() const {
    std::vector<SourceBspPartBinding> bindings;
    bindings.reserve(resident_parts_.size());
    for(const auto &part:resident_parts_)bindings.push_back({part.original.material,{}});
    return bindings;
}
SourceBspResidentViewPlan SourceBspResidentPlan::select(const SourceBspShaderView &view) const {
    return select(view,{});
}
SourceBspResidentViewPlan SourceBspResidentPlan::select(const SourceBspShaderView &view,
    SourceBspShaderLodAuxiliary auxiliary) const {
    SourceBspResidentViewPlan result;
    select_into(result,view,auxiliary,nullptr);
    return result;
}
void SourceBspResidentPlan::select_into(SourceBspResidentViewPlan& result,
    const SourceBspShaderView& view,ViewHistory& history) const {
    select_into(result,view,{},&history);
}
bool SourceBspResidentPlan::same_surfaces(const ViewHistory& history,std::span<const std::byte> bits) const {
    return catalogue_ && history.catalogue_==catalogue_ && history.surfaces_valid_ &&
        std::ranges::equal(history.surfaces_,bits);
}
void SourceBspResidentPlan::select_into(SourceBspResidentViewPlan& result,
    const SourceBspShaderView& view,SourceBspShaderLodAuxiliary auxiliary,ViewHistory* history) const {
    if(!catalogue_)history=nullptr;
    const bool same_owner=history && history->catalogue_==catalogue_;
    if(history && !same_owner) {
        history->surfaces_valid_=false;
        history->catalogue_.reset();
    }
    std::vector<unsigned> hidden_now;
    auto& hidden=history?history->hidden_:hidden_now;
    if(!history || !history->surfaces_valid_ ||
        !std::ranges::equal(history->surfaces_,view.breakable_visibility)) {
        // The breakable mask also hides parts outside the visible queue.
        // Do not publish a partial index if an authored reference is bad.
        if(history)history->surfaces_valid_=false;
        const auto broken=source_bsp_broken_parts(parts_,view.breakable_visibility,bsp_index_);
        hidden.clear();
        if(!broken.empty())for(unsigned id=0;id<resident_parts_.size();++id) {
            const auto& key=resident_parts_[id].original;
            if(broken.contains({key.geometry,key.part}))hidden.push_back(id);
        }
        if(history) {
            history->surfaces_.assign(view.breakable_visibility.begin(),view.breakable_visibility.end());
            history->surfaces_valid_=true;
            ++history->surface_scans;
        }
    }
    const auto [camera,shader_view]=view.shader_lod_inputs(auxiliary.present,auxiliary.byte5);
    const auto multiplier=view.detail_multiplier.value_or(source_shader_lod_player_multiplier(view.local_players));
    if(history) {
        const auto scales=std::bit_cast<std::array<std::uint32_t,7>>(shader_view.multipliers);
        const auto detail=std::bit_cast<std::uint32_t>(multiplier);
        if(!same_owner || scales!=history->scales_ || detail!=history->detail_ ||
            view.view_modifier!=history->modifier_) {
            history->choices_.assign(resident_parts_.size(),{});
            history->scales_=scales;
            history->detail_=detail;
            history->modifier_=view.view_modifier;
            history->catalogue_=catalogue_;
        }
    }
    result.bindings.clear();
    result.bindings.reserve(resident_parts_.size());
    for(const auto& part:resident_parts_)result.bindings.push_back({part.original.material,{}});
    result.decisions.assign(resident_parts_.size(),{});
    result.selected_parts.clear();
    result.selected_parts.reserve(resident_parts_.size());
    for(const auto id:hidden) {
        result.bindings[id]={};
        result.decisions[id]={SourceBspPartDecision::suppressed,SourceBspPartSuppression::broken_surface,{}};
    }
    const auto publish=[&](unsigned id,SourceBspPartBinding binding,SourceBspPartDecisionRecord record) {
        if(result.decisions[id].state!=SourceBspPartDecision::untouched)return;
        for(;id!=~0u;id=next_part_[id]) {
            result.bindings[id]=binding;
            result.decisions[id]=record;
        }
    };
    const auto section=[&](int owner,unsigned section_id,const SourceTransparentPartSection &bank,
                           const SectionIndex& slots_by_part,std::uint8_t coverage,std::uint8_t alpha) {
        for(const auto [source,first]:slots_by_part) {
            const auto &part=bank.parts[source];
            if(result.decisions[first].suppression==SourceBspPartSuppression::broken_surface)continue;
            if(!alpha) {
                publish(first,{},{SourceBspPartDecision::suppressed,SourceBspPartSuppression::zero_alpha,{}});
                continue;
            }
            const auto root=resident_parts_[first].original.material;
            if(root>=materials_.size())throw FormatError("BSP shader root outside resident bank");
            const auto &slots=materials_[root];if(slots.empty())continue;
            if(part.shader!=source_shaders_[root])throw FormatError("BSP authored part differs from its native shader root");
            if(shader_index_[root]>=shaders_.size())throw FormatError("BSP part shader differs from resident root");
            auto* prior=history?&history->choices_[first]:nullptr;
            if(history)++history->lookups;
            SourceShaderLodChoice choice;
            if(prior && prior->part==source && prior->coverage==coverage) {
                choice={prior->lod,prior->accepted};
                ++history->hits;
            } else {
                const auto &shader=shaders_[shader_index_[root]];
                const auto part_geometry=source_transparent_cluster_geometry(part);
                const auto metric=source_shader_part_metric(coverage,part_geometry.lod_scale,multiplier);
                choice=source_shader_lod_choice(shader.thresholds,shader.bias,metric,shader_view,view.view_modifier);
                if(prior)*prior={source,choice.index,coverage,choice.accepted};
            }
            if(!choice.accepted || choice.index<0) {
                publish(first,{},{SourceBspPartDecision::suppressed,SourceBspPartSuppression::rejected_lod,{}});
                continue;
            }
            const auto lod=unsigned(choice.index);
            if(lod>=slots.size())throw FormatError("BSP source shader LOD outside resident bank");
            SourceBspShaderPart accepted{owner,section_id,part.ordinal,lod,slots[lod],coverage,alpha};
            publish(first,{slots[lod],source_shader_instance_stipple_level(alpha)},
                {SourceBspPartDecision::accepted,SourceBspPartSuppression::none,accepted});
            // Preserve the original result push even if a duplicate admission
            // key keeps the earlier emplaced vertex binding.
            result.selected_parts.push_back(accepted);
        }
    };
    for(const auto &record:view.admission.clusters) {
        if(record.id>=geometry_.clusters.size() || record.id>=parts_.clusters.size())
            throw FormatError("BSP shader cluster outside authored bank");
        const auto coverage=source_shader_coverage_byte(source_shader_cluster_coverage(geometry_.clusters[record.id].bounds,camera));
        section(int(record.id),record.id,parts_.clusters[record.id],cluster_parts_[record.id],coverage,255);
    }
    for(const auto &record:view.admission.instances) {
        if(record.id>=geometry_.instances.size())throw FormatError("BSP shader instance outside authored bank");
        const auto &instance=geometry_.instances[record.id];
        if(instance.definition<0 || unsigned(instance.definition)>=parts_.instance_definitions.size())
            throw FormatError("BSP shader instance definition outside authored bank");
        const auto actual_coverage=source_shader_instance_coverage(instance.center,instance.radius,camera);
        section(-2-int(record.id),unsigned(instance.definition),parts_.instance_definitions[unsigned(instance.definition)],instance_parts_[record.id],
            source_shader_coverage_byte(actual_coverage),source_shader_instance_alpha(actual_coverage));
    }
}
std::vector<Vertex> SourceBspResidentPlan::expand(std::span<const SourceBspPartBinding> bindings) const {
    if(bindings.size()!=resident_parts_.size())throw FormatError("BSP view bindings differ from resident catalogue");
    std::vector<Vertex> result;result.reserve(raw_vertices_.size());
    for(unsigned i=0;i<raw_vertices_.size();++i) {
        const auto &binding=bindings[raw_part_[i]];if(!binding.material)continue;
        auto v=raw_vertices_[i];v.material=*binding.material;
        if(binding.stipple)v.source_stipple_level=*binding.stipple;result.push_back(v);
    }
    return result;
}
std::vector<Vertex> SourceBspResidentPlan::expand_parts(std::span<const SourceBspPartBinding> bindings,
    std::span<const std::uint8_t> accept) const {
    if(bindings.size()!=resident_parts_.size() || accept.size()!=resident_parts_.size())
        throw FormatError("BSP view bindings differ from resident catalogue");
    std::size_t count{};
    for(unsigned part=0;part<resident_parts_.size();++part)
        if(accept[part] && bindings[part].material)count+=resident_parts_[part].count;
    std::vector<Vertex> result;result.reserve(count);
    for(unsigned i=0;i<raw_vertices_.size();++i) {
        const auto part=raw_part_[i];if(!accept[part])continue;
        const auto &binding=bindings[part];if(!binding.material)continue;
        auto v=raw_vertices_[i];v.material=*binding.material;
        if(binding.stipple)v.source_stipple_level=*binding.stipple;result.push_back(v);
    }
    return result;
}
SourceBspMergedDrawPlan SourceBspResidentPlan::merge(std::span<const SourceBspPartBinding> bindings,
    std::span<const Vertex> objects,unsigned material_count,unsigned lightmap_count,
    std::uint32_t dynamic_first,std::uint32_t logical_first) const {
    SourceBspMergedDrawPlan result;
    merge_into(result,bindings,objects,material_count,lightmap_count,dynamic_first,logical_first);
    return result;
}
void SourceBspResidentPlan::merge_into(SourceBspMergedDrawPlan &result,
    std::span<const SourceBspPartBinding> bindings,std::span<const Vertex> objects,
    unsigned material_count,unsigned lightmap_count,
    std::uint32_t dynamic_first,std::uint32_t logical_first,bool borrow_objects) const {
    const auto *reference=std::getenv("HALO2_REFERENCE_MAP_BSP_GROUPING");
    if(reference && *reference) {
        result.borrowed_runs.clear();
        result.draws.clear();result.descriptors.clear();result.dynamic_vertices.clear();result.logical_vertices=0;result.borrowed_object_vertices=0;
        if(bindings.size()!=resident_parts_.size())throw FormatError("BSP view bindings differ from resident catalogue");
        struct Run {std::size_t first{},count{};};
        struct Entry {std::vector<unsigned> parts;std::vector<Run> object_runs;std::size_t object_count{};};
        std::map<SourceBspDrawKey,Entry> entries;
        const auto validate=[&](const SourceBspDrawKey &key) {
            if(key.material>=material_count || key.lightmap>=lightmap_count)
                throw FormatError("invalid dynamic material/lightmap index");
        };
        for(unsigned i=0;i<resident_parts_.size();++i)if(bindings[i].material) {
            auto key=resident_parts_[i].original;key.material=*bindings[i].material;validate(key);entries[key].parts.push_back(i);
        }
        for(std::size_t i=0;i<objects.size();) {
            const auto key=draw_key(objects[i]);validate(key);auto end=i+1;
            while(end<objects.size() && draw_key(objects[end])==key)++end;
            auto &entry=entries[key];entry.object_runs.push_back({i,end-i});entry.object_count+=end-i;i=end;
        }
        const auto resident_entry=[&](const Entry &entry) {
            if(entry.parts.size()!=1 || !entry.object_runs.empty())return false;
            const auto p=entry.parts.front();
            return resident_parts_[p].original.geometry!=-1 &&
                (!bindings[p].stipple || (resident_parts_[p].uniform_stipple &&
                    *bindings[p].stipple==*resident_parts_[p].uniform_stipple));
        };
        const auto borrowed_entry=[&](const Entry &entry) {
            return borrow_objects && entry.parts.empty() && !entry.object_runs.empty();
        };
        std::size_t dynamic_count{};
        for(const auto &[key,entry]:entries)if(!resident_entry(entry) && !borrowed_entry(entry)) {
            dynamic_count+=entry.object_count;for(const auto p:entry.parts)dynamic_count+=resident_parts_[p].count;
        }
        narrowed(std::size_t(dynamic_first)+dynamic_count);
        result.dynamic_vertices.reserve(dynamic_count);result.draws.reserve(entries.size());result.descriptors.reserve(entries.size());
        std::size_t logical=logical_first;
        for(const auto &[key,entry]:entries) {
            std::size_t count=entry.object_count;for(const auto p:entry.parts)count+=resident_parts_[p].count;
            SourceBspDrawToken token{key,SourceBspVertexStorage::dynamic,0,narrowed(count),narrowed(logical)};logical+=count;
            result.descriptors.push_back({key.material,key.lightmap});
            const auto p=entry.parts.empty()?0u:entry.parts.front();
            // Raw material is not a world vertex attribute. A stipple override is;
            // only an unchanged exact stream may address its resident range.
            if(resident_entry(entry)) {
                token.storage=SourceBspVertexStorage::resident;token.first=resident_parts_[p].first;
            } else if(borrowed_entry(entry)) {
                if(entry.object_runs.size()==1) {
                    token.storage=SourceBspVertexStorage::objects;token.first=narrowed(entry.object_runs.front().first);
                } else {
                    token.storage=SourceBspVertexStorage::object_runs;
                    token.first=narrowed(result.borrowed_runs.size());token.run_count=narrowed(entry.object_runs.size());
                    for(const auto &run:entry.object_runs)result.borrowed_runs.push_back({narrowed(run.first),narrowed(run.count)});
                }
                result.borrowed_object_vertices+=token.count;
            } else {
                token.first=narrowed(std::size_t(dynamic_first)+result.dynamic_vertices.size());
                const auto append=[&](const Vertex &raw,const SourceBspPartBinding &binding) {
                    auto v=raw;v.material=*binding.material;if(binding.stipple)v.source_stipple_level=*binding.stipple;
                    result.dynamic_vertices.push_back(v);
                };
                if(entry.parts.size()==1) {
                    const auto &part=resident_parts_[p];
                    for(const auto &raw:std::span{packed_vertices_}.subspan(part.first,part.count))append(raw,bindings[p]);
                } else if(!entry.parts.empty()) {
                    // Explicit colliding-binding control: preserve raw global
                    // input order when several catalogue keys collapse together.
                    for(unsigned i=0;i<raw_vertices_.size();++i) {
                        const auto part=raw_part_[i];if(!bindings[part].material)continue;
                        auto actual=resident_parts_[part].original;actual.material=*bindings[part].material;
                        if(actual==key)append(raw_vertices_[i],bindings[part]);
                    }
                }
                // The ordinary caller appends dynamic objects after the BSP base.
                // A key collision stays one draw, with BSP vertices first.
                for(const auto &run:entry.object_runs) {
                    const auto span=objects.subspan(run.first,run.count);
                    result.dynamic_vertices.insert(result.dynamic_vertices.end(),span.begin(),span.end());
                }
            }
            result.draws.push_back(token);
        }
        narrowed(logical);result.logical_vertices=narrowed(logical-std::size_t(logical_first));
        return;
    }
    result.borrowed_runs.clear();
    result.draws.clear();result.descriptors.clear();result.dynamic_vertices.clear();result.logical_vertices=0;result.borrowed_object_vertices=0;
    if(bindings.size()!=resident_parts_.size())throw FormatError("BSP view bindings differ from resident catalogue");
    const auto validate=[&](const SourceBspDrawKey &key) {
        if(key.material>=material_count || key.lightmap>=lightmap_count)
            throw FormatError("invalid dynamic material/lightmap index");
    };
    const auto resident_part=[&](unsigned p) {
        return resident_parts_[p].original.geometry!=-1 &&
            (!bindings[p].stipple || bindings[p].stipple==resident_parts_[p].uniform_stipple);
    };
    const auto append_vertex=[&](const Vertex& raw,unsigned p) {
        auto v=raw;v.material=*bindings[p].material;
        if(bindings[p].stipple)v.source_stipple_level=*bindings[p].stipple;
        result.dynamic_vertices.push_back(v);
    };
    const auto append_part=[&](unsigned p) {
        const auto& part=resident_parts_[p];
        for(const auto& raw:std::span{packed_vertices_}.subspan(part.first,part.count))append_vertex(raw,p);
    };
    // The depth owner requests a BSP-only plan. With distinct final keys
    // there is no run merge: sort the tokens in place, keeping the catalogue
    // ordinal in first until the final vertex ranges are assigned.
    const auto* fresh=std::getenv("HALO2_REFERENCE_FRESH_BSP_PLANS");
    if(objects.empty() && !(fresh && *fresh)) {
        result.draws.reserve(resident_parts_.size());
        std::size_t dynamic_count{};
        for(unsigned p=0;p<resident_parts_.size();++p)if(bindings[p].material) {
            const auto& part=resident_parts_[p];
            auto key=part.original;key.material=*bindings[p].material;validate(key);
            const auto storage=resident_part(p)?SourceBspVertexStorage::resident:SourceBspVertexStorage::dynamic;
            if(storage==SourceBspVertexStorage::dynamic)dynamic_count+=part.count;
            result.draws.push_back({key,storage,p,part.count});
        }
        auto& draws=result.draws;
        std::sort(draws.begin(),draws.end(),[](const auto& a,const auto& b){return a.key<b.key;});
        if(std::adjacent_find(draws.begin(),draws.end(),[](const auto& a,const auto& b){return a.key==b.key;})==draws.end()) {
            narrowed(std::size_t(dynamic_first)+dynamic_count);
            result.dynamic_vertices.reserve(dynamic_count);
            result.descriptors.reserve(draws.size());
            std::size_t logical=logical_first;
            for(auto& draw:draws) {
                const auto p=draw.first;
                draw.logical_first=narrowed(logical);logical+=draw.count;
                result.descriptors.push_back({draw.key.material,draw.key.lightmap});
                if(draw.storage==SourceBspVertexStorage::resident)draw.first=resident_parts_[p].first;
                else {
                    draw.first=narrowed(std::size_t(dynamic_first)+result.dynamic_vertices.size());
                    append_part(p);
                }
            }
            narrowed(logical);result.logical_vertices=narrowed(logical-std::size_t(logical_first));
            return;
        }
        // Rebound parts with the same key must use raw global encounter order.
        draws.clear();
    }
    struct Run {std::size_t first{},count{};};
    struct InputRun {SourceBspDrawKey key;unsigned part{};Run object;bool resident{};};
    struct Entry {std::span<const InputRun> parts,object_runs;std::size_t object_count{};};
    std::vector<InputRun> inputs;inputs.reserve(resident_parts_.size());
    std::vector<std::pair<SourceBspDrawKey,Entry>> entries;
    for(unsigned i=0;i<resident_parts_.size();++i)if(bindings[i].material) {
        auto key=resident_parts_[i].original;key.material=*bindings[i].material;validate(key);
        inputs.push_back({key,i,{},true});
    }
    for(std::size_t i=0;i<objects.size();) {
        const auto key=draw_key(objects[i]);validate(key);auto end=i+1;
        while(end<objects.size() && draw_key(objects[end])==key)++end;
        inputs.push_back({key,0,{i,end-i},false});i=end;
    }
    // Stable grouping preserves resident catalogue order and the original
    // encounter order of every object run. Colliding BSP bindings still use
    // the raw global scatter path below.
    std::stable_sort(inputs.begin(),inputs.end(),[](const auto &a,const auto &b){return a.key<b.key;});
    entries.reserve(inputs.size());
    for(std::size_t first=0;first<inputs.size();) {
        auto last=first+1;while(last<inputs.size() && inputs[last].key==inputs[first].key)++last;
        auto split=first;while(split<last && inputs[split].resident)++split;
        std::size_t objects{};for(auto i=split;i<last;++i)objects+=inputs[i].object.count;
        entries.push_back({inputs[first].key,{std::span{inputs}.subspan(first,split-first),
            std::span{inputs}.subspan(split,last-split),objects}});
        first=last;
    }
    const auto resident_entry=[&](const Entry &entry) {
        return entry.parts.size()==1 && entry.object_runs.empty() && resident_part(entry.parts.front().part);
    };
    const auto borrowed_entry=[&](const Entry &entry) {
        return borrow_objects && entry.parts.empty() && !entry.object_runs.empty();
    };
    std::size_t dynamic_count{};
    for(const auto &[key,entry]:entries)if(!resident_entry(entry) && !borrowed_entry(entry)) {
        dynamic_count+=entry.object_count;for(const auto &part:entry.parts)dynamic_count+=resident_parts_[part.part].count;
    }
    narrowed(std::size_t(dynamic_first)+dynamic_count);
    result.dynamic_vertices.reserve(dynamic_count);result.draws.reserve(entries.size());result.descriptors.reserve(entries.size());
    std::size_t logical=logical_first;
    for(const auto &[key,entry]:entries) {
        std::size_t count=entry.object_count;for(const auto &part:entry.parts)count+=resident_parts_[part.part].count;
        SourceBspDrawToken token{key,SourceBspVertexStorage::dynamic,0,narrowed(count),narrowed(logical)};logical+=count;
        result.descriptors.push_back({key.material,key.lightmap});
        const auto p=entry.parts.empty()?0u:entry.parts.front().part;
        // Raw material is not a world vertex attribute. A stipple override is;
        // only an unchanged exact stream may address its resident range.
        if(resident_entry(entry)) {
            token.storage=SourceBspVertexStorage::resident;token.first=resident_parts_[p].first;
        } else if(borrowed_entry(entry)) {
            if(entry.object_runs.size()==1) {
                token.storage=SourceBspVertexStorage::objects;token.first=narrowed(entry.object_runs.front().object.first);
            } else {
                token.storage=SourceBspVertexStorage::object_runs;
                token.first=narrowed(result.borrowed_runs.size());token.run_count=narrowed(entry.object_runs.size());
                for(const auto &input:entry.object_runs)result.borrowed_runs.push_back({narrowed(input.object.first),narrowed(input.object.count)});
            }
            result.borrowed_object_vertices+=token.count;
        } else {
            token.first=narrowed(std::size_t(dynamic_first)+result.dynamic_vertices.size());
            if(entry.parts.size()==1) {
                append_part(p);
            } else if(!entry.parts.empty()) {
                // Explicit colliding-binding control: preserve raw global
                // input order when several catalogue keys collapse together.
                for(unsigned i=0;i<raw_vertices_.size();++i) {
                    const auto part=raw_part_[i];if(!bindings[part].material)continue;
                    auto actual=resident_parts_[part].original;actual.material=*bindings[part].material;
                    if(actual==key)append_vertex(raw_vertices_[i],part);
                }
            }
            // The ordinary caller appends dynamic objects after the BSP base.
            // A key collision stays one draw, with BSP vertices first.
            for(const auto &input:entry.object_runs) {
                const auto span=objects.subspan(input.object.first,input.object.count);
                result.dynamic_vertices.insert(result.dynamic_vertices.end(),span.begin(),span.end());
            }
        }
        result.draws.push_back(token);
    }
    narrowed(logical);result.logical_vertices=narrowed(logical-std::size_t(logical_first));
}
}
