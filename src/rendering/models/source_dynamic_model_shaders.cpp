#include "halo2/source_dynamic_model_shaders.hpp"
#include "halo2/source_transparent_parts.hpp"
#include "halo2/object_lighting.hpp"
#include "halo2/appearance.hpp"
#include "halo2/source_cpu_skin_inputs.hpp"
#include "halo2/world_material.hpp"
#include <algorithm>
#include <cstring>
#include <map>

namespace halo2 {
SourceDynamicModelShaders::SourceDynamicModelShaders(const Cache &cache,RenderModel &model,
    std::uint32_t render_model,unsigned implementation,std::optional<float> camouflage,MaterialPreparer prepare) {
    if(implementation!=1 && implementation!=2 && implementation!=3)
        throw FormatError("model shader bank requires a proved lighting implementation");
    // The vector object stays fixed while new slots append; access roots by
    // ordinal each time so no element reference survives a reallocation.
    const auto root_count=model.mesh.materials.size();
    const auto &roots=model.mesh.materials;
    std::vector<unsigned> sections;
    for(const auto &origin:model.vertex_origins)
        if(std::find(sections.begin(),sections.end(),origin.section)==sections.end())sections.push_back(origin.section);
    const auto authored=cache.load_source_transparent_model_parts(render_model,sections);
    std::map<std::uint32_t,std::size_t> definitions;
    std::map<std::pair<unsigned,unsigned>,std::size_t> input_slots,slot_banks;
    std::map<PartIdentity,Part> parts;
    for(const auto &section:authored.sections)for(const auto &part:section.parts) {
        const auto origin=std::find_if(model.vertex_origins.begin(),model.vertex_origins.end(),
            [&](const auto &v){return v.section==section.section && v.part==part.ordinal;});
        if(origin==model.vertex_origins.end())continue;
        const auto source=model.mesh.vertices.at(std::size_t(origin-model.vertex_origins.begin())).material;
        if(source>=root_count || part.material!=int(source) || roots[source].source_shader_datum!=part.shader)
            throw FormatError("dynamic model part differs from its authored shader");
        auto [definition,new_definition]=definitions.try_emplace(part.shader,definitions_.size());
        if(new_definition)definitions_.push_back(cache.load_source_shader_lod_definition(part.shader));
        // A part's literal compiled class may require a pass-specific input
        // operation after CPU posing. Other classes/programs share the
        // original resident slots, preserving all existing input values.
        const auto input_identity=origin->vertex_class|(prepare?(section.section+1u)<<8u:0u);
        auto [input,first_input]=input_slots.try_emplace({source,input_identity});
        if(first_input) {
        std::vector<Material> resident;
        bool transformed=cpu_skin_material_inputs_required(cache,roots[source],origin->vertex_class);
        const auto raw=cache.load_material(part.shader);
        if(raw.lods.size()!=definitions_.at(definition->second).thresholds.size())
            throw FormatError("dynamic model shader differs from its source LOD bank");
        for(unsigned lod=1;lod<raw.lods.size();++lod) {
            auto material=raw;material.selected_shader_lod=lod;
            if(!(prepare ? prepare(material,section.section) : implementation==1 ? prepare_world_material(cache,material,true) :
                 implementation==3 ? prepare_default_object_material(cache,material,camouflage) :
                 prepare_dynamic_material(cache,material,{},true,camouflage)))
                throw FormatError("dynamic model shader LOD requires unresolved source inputs: "+raw.name);
            if(roots[source].object_render_colors)
                apply_object_render_colors(material,*roots[source].object_render_colors);
            transformed=prepare_cpu_skin_material_inputs(cache,material,origin->vertex_class)||transformed;
            resident.push_back(std::move(material));
        }
        const unsigned input_class=(transformed?origin->vertex_class:0u)|(prepare?(section.section+1u)<<8u:0u);
        // Different compiled classes may resolve to the same input class.
        // Each slot bank uniquely identifies the resolved (source, class).
        auto [bank,new_bank]=slot_banks.try_emplace({source,input_class},slots_.size());
        input->second=bank->second;
        if(new_bank) {
            auto &slots=slots_.emplace_back();
            if(transformed || prepare) {
                slots.push_back(unsigned(model.mesh.materials.size()));
                auto root=roots[source];
                if(prepare && !prepare(root,section.section))
                    throw FormatError("model section shader requires unresolved source inputs: "+root.name);
                (void)prepare_cpu_skin_material_inputs(cache,root,origin->vertex_class);
                model.mesh.materials.push_back(std::move(root));
            } else slots.push_back(source);
            for(unsigned lod=0;lod<resident.size();++lod) {
                slots.push_back(unsigned(model.mesh.materials.size()));
                model.mesh.materials.push_back(std::move(resident[lod]));
            }
        }
        }
        auto [binding,inserted]=parts.emplace(std::pair{section.section,unsigned(part.ordinal)},
            Part{part.lod_scale>0?part.lod_scale:1.f,definition->second,input->second});
        if(!inserted && binding->second.slot_bank!=input->second)
            throw FormatError("dynamic model duplicate part changed its material");
    }
    parts_.assign(parts.begin(),parts.end());
}
std::vector<unsigned> SourceDynamicModelShaders::material_slots(unsigned section)const {
    std::vector<unsigned> result;
    for(const auto&[identity,part]:parts_)if(identity.first==section)
        for(const auto slot:slots_.at(part.slot_bank))
            if(std::find(result.begin(),result.end(),slot)==result.end())result.push_back(slot);
    return result;
}
SourceDynamicModelShaders::PartSlots SourceDynamicModelShaders::select_parts(
    const SourceModelShaderCollector &collector,const SourceModelShaderView &view)const {
    PartSlots selected;selected.reserve(parts_.size());
    for(const auto &entry:parts_) {
        const auto &part=entry.second;
        const auto choice=source_model_shader_part(collector,part.scale,definitions_.at(part.definition),view).choice;
        selected.push_back(choice.accepted && choice.index>=0?
            slots_.at(part.slot_bank).at(unsigned(choice.index)):0xffffffffu);
    }
    return selected;
}
unsigned SourceDynamicModelShaders::PartLookup::operator()(const Vertex &vertex) {
    const std::pair key{vertex.source_section,vertex.source_part};
    if(valid && key==identity)return slot;
    const auto found=std::lower_bound(parts.begin(),parts.end(),key,
        [](const auto &entry,const auto &value){return entry.first<value;});
    if(found==parts.end() || found->first!=key)throw FormatError("dynamic model vertex lost its authored shader part");
    identity=key;slot=slots.at(std::size_t(found-parts.begin()));valid=true;return slot;
}
void SourceDynamicModelShaders::select(std::vector<Vertex> &vertices,
    const SourceModelShaderCollector &collector,const SourceModelShaderView &view)const {
    const auto selected=select_parts(collector,view);
    PartLookup lookup{parts_,selected};
    vertices.erase(std::remove_if(vertices.begin(),vertices.end(),[&](auto &vertex) {
        const auto slot=lookup(vertex);
        if(slot==0xffffffffu)return true;
        vertex.material=slot;return false;
    }),vertices.end());
}
void SourceDynamicModelShaders::append_selected(std::vector<Vertex> &output,std::span<const Vertex> source,
    const SourceModelShaderCollector &collector,const SourceModelShaderView &view,unsigned material_base,
    std::optional<SelectedOrdinals> ordinals)const {
    if(ordinals && (ordinals->source.size()!=source.size() || ordinals->output.size()!=output.size()))
        throw FormatError("dynamic model source ordinals differ from vertex extent");
    const auto selected=select_parts(collector,view);
    if(ordinals) {
        // Allocate both banks before appending any run so a failed allocation
        // cannot publish vertices without their corresponding ordinals.
        if(source.size()>output.max_size()-output.size())
            throw std::length_error("dynamic model selected vertex extent is too large");
        const auto capacity=output.size()+source.size();
        output.reserve(capacity);
        ordinals->output.reserve(capacity);
    }
    PartLookup lookup{parts_,selected};
    for(std::size_t first=0;first<source.size();) {
        const auto identity=std::pair{source[first].source_section,source[first].source_part};
        const auto slot=lookup(source[first]);
        auto end=first+1;
        while(end<source.size() && std::pair{source[end].source_section,source[end].source_part}==identity)++end;
        if(slot!=0xffffffffu) {
            const auto offset=output.size();const auto run=source.subspan(first,end-first);
            output.insert(output.end(),run.begin(),run.end());
            for(std::size_t i=offset;i<output.size();++i)output[i].material=slot+material_base;
            if(ordinals) {
                const auto selected_ordinals=ordinals->source.subspan(first,end-first);
                ordinals->output.insert(ordinals->output.end(),selected_ordinals.begin(),selected_ordinals.end());
            }
        }
        first=end;
    }
}

void SourceDynamicModelShaders::select_indexed(std::vector<Vertex> &vertices,
    std::vector<std::uint32_t> &indices,const SourceModelShaderCollector &collector,
    const SourceModelShaderView &view)const {
    if(vertices.size()!=indices.size())throw FormatError("dynamic model source ordinals differ from vertex extent");
    const auto selected=select_parts(collector,view);
    PartLookup lookup{parts_,selected};
    std::size_t count{};
    for(std::size_t i=0;i<vertices.size();++i) {
        const auto slot=lookup(vertices[i]);
        if(slot==0xffffffffu)continue;
        if(count!=i)std::memcpy(&vertices[count],&vertices[i],sizeof(Vertex));
        vertices[count].material=slot;indices[count]=indices[i];++count;
    }
    vertices.resize(count);indices.resize(count);
}

}
