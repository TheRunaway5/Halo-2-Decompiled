#pragma once
#include "halo2/appearance.hpp"
#include "halo2/model.hpp"
#include "halo2/model_selection.hpp"
#include "halo2/object_lighting.hpp"
#include "halo2/path_tracing/scene.hpp"
#include <algorithm>

namespace halo2_test {
// Static material study. The campaign biped supplies its own default variant,
// highest geometry LOD, bind pose, UVs and change colors. Forward-only layers
// (the emblem and translucent eyes) are outside this opaque PT fixture.
inline halo2::RenderModel character_model(const halo2::Cache& cache,bool arbiter) {
    using namespace halo2;
    const auto name=arbiter?"objects\\characters\\dervish\\dervish":"objects\\characters\\masterchief\\masterchief";
    const auto tag=std::ranges::find_if(cache.tags(),[&](const Tag& entry) {
        return entry.group=="bipd" && entry.address && entry.name==name;
    });
    if(tag==cache.tags().end())throw FormatError(std::string("Missing campaign biped ")+name);
    const auto definition=cache.load_initial_model_definition(tag->datum);
    const auto variant=definition.default_variant;
    const auto selection=source_deterministic_initial_model_selection(definition,variant);
    auto model=cache.load_model(tag->datum,true,variant,selection,5);
    auto& mesh=model.mesh;
    if(mesh.vertices.empty())throw FormatError("Empty character model at highest LOD");
    mesh.vertices=pose_model(model);
    std::vector<std::uint32_t> slots(mesh.materials.size(),~0u);
    std::vector<Material> opaque;
    for(std::size_t i=0;i<mesh.materials.size();++i) {
        if(std::ranges::find(mesh.vertices,i,&Vertex::material)==mesh.vertices.end())continue;
        auto& material=mesh.materials[i];
        const auto colors=material.object_render_colors;
        material.selected_shader_lod=0;
        if(!colors || !prepare_dynamic_material(cache,material,{},true,0.f))
            throw FormatError("Could not prepare campaign character material "+material.name);
        apply_object_render_colors(material,*colors);
        if(!path_tracing::traces_material(material))continue;
        slots[i]=std::uint32_t(opaque.size());
        opaque.push_back(std::move(material));
    }
    if(opaque.empty())throw FormatError("No traced character materials at highest LOD");
    mesh.materials=std::move(opaque);
    std::size_t count=0;
    for(std::size_t i=0;i<mesh.vertices.size();++i) {
        const auto slot=slots.at(mesh.vertices[i].material);
        if(slot==~0u)continue;
        mesh.vertices[count]=mesh.vertices[i];
        mesh.vertices[count].material=slot;
        model.vertex_origins[count]=model.vertex_origins[i];
        model.skin[count]=model.skin[i];
        ++count;
    }
    mesh.vertices.resize(count);
    model.vertex_origins.resize(count);
    model.skin.resize(count);
    return model;
}

// The full renderer registers these lighting passes as separate materials.
// This compact bank retains the same passes as children of the texture roots.
inline std::vector<const halo2::Texture*> character_normal_maps(std::span<const halo2::Material> materials) {
    std::vector<const halo2::Texture*> maps;
    for(const auto& material:materials) {
        const auto* lighting=material.environment_pass.get();
        maps.push_back(lighting?halo2::path_tracing::find_normal_maps(std::span(lighting,1)).front():nullptr);
    }
    return maps;
}
}
