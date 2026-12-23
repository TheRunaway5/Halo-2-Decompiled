#pragma once
#include "halo2/model_skin_submission.hpp"
#include "halo2/source_dynamic_model_shaders.hpp"
#include "rendering/models/retained_foreground_layout.hpp"

namespace halo2 {
// One match-local slot per view and foreground draw. The resident Visuals own
// immutable models and shader banks and outlive all slots. Only local records
// can be retained. Every pose must independently pass GPU arithmetic admission.
struct RetainedForegroundSkin {
    struct Input {
        const RenderModel &model;
        const SourceDynamicModelShaders &shaders;
        std::uint32_t owner,definition,render_model;
        unsigned material_base;
    };
    std::shared_ptr<const ModelSkinGeometry> select(const Input &in,
        const SourceModelShaderCollector &collector,const SourceModelShaderView &view,
        ModelSkinWorldPose &&pose) {
        if(!pose.gpu)throw FormatError("foreground local records require an admitted GPU pose");
        // Even a hit runs the current view's LOD arithmetic and compares the
        // entire ordered selection, including rejected parts.
        auto slots=in.shaders.select_parts(collector,view);
        // The frame plan releases its owners on completion. Never change a
        // palette still held by an earlier submission or another view.
        if(bank_ && bank_.use_count()==1 && model_==&in.model && shaders_==&in.shaders &&
           bank_->owner==in.owner && bank_->definition==in.definition &&
           bank_->render_model==in.render_model && base_==in.material_base && slots_==slots) {
            ++hits_;
        } else {
            auto bank=std::make_shared<ModelSkinGeometry>();
            bank->owner=in.owner;bank->definition=in.definition;
            bank->render_model=in.render_model;bank->lod=4;
            const auto &local=in.model.mesh.vertices;
            bank->vertices.reserve(local.size());bank->bindings.reserve(local.size());
            bank->source_vertices.reserve(local.size());
            SourceDynamicModelShaders::PartLookup lookup{in.shaders.parts_,slots};
            for(std::size_t i=0;i<local.size();++i) {
                const auto slot=lookup(local[i]);
                if(slot==0xffffffffu)continue;
                bank->vertices.push_back(local[i]);
                bank->vertices.back().material=slot+in.material_base;
                bank->source_vertices.push_back(std::uint32_t(i));
                bank->bindings.push_back(in.model.skin.at(i));
            }
            // Selection only filters records and rebases their material.
            // All admitted fields still match the full local input bank.
            bank->post_identity_placement=true;bank->arithmetic_admitted=true;
            bank_=std::move(bank);slots_=std::move(slots);
            model_=&in.model;shaders_=&in.shaders;base_=in.material_base;
            ++builds_;
        }
        bank_->palette=std::move(pose.palette);
        return bank_;
    }
    std::size_t hits()const{return hits_;}
    std::size_t builds()const{return builds_;}
private:
    friend struct RetainedForegroundPair;
    const RenderModel *model_{};
    const SourceDynamicModelShaders *shaders_{};
    unsigned base_{};
    std::vector<unsigned> slots_;
    std::shared_ptr<ModelSkinGeometry> bank_;
    std::size_t hits_{},builds_{};
};

// A single-hand view with no CPU overlays consists entirely of immutable
// local vertex runs. Retain their contiguous layout for ModelView as well.
// Weak ownership lets each slot replace its palette on the next frame.
struct RetainedForegroundPair {
    std::span<const Vertex> join(std::span<const ModelSkinSubmission> draws) {
        if(draws.empty())return {};
        if(draws.size()==1)return draws.front().geometry->vertices;
        const auto &arms=draws[0].geometry;
        const auto &gun=draws[1].geometry;
        if(draws.size()!=2 || draws[0].first || draws[1].first!=arms->vertices.size())
            throw FormatError("foreground pair lost its ordered local runs");
        if(!layout_ || !layout_->same_owners(arms,gun))
            layout_.reset(new const RetainedForegroundLayout(arms,gun));
        else ++hits_;
        return layout_->vertices_;
    }
    std::span<const Vertex> join_selected(std::span<ModelSkinSubmission> draws,
        const RetainedForegroundSkin &arms,const RetainedForegroundSkin &gun) {
        for(auto &draw:draws)draw.foreground_layout.reset();
        const auto vertices=join(draws);
        // Only these private slot owners are immutable between poses. The
        // general join of caller-owned submissions never grants this proof.
        if(draws.size()==2 && layout_->same_owners(arms.bank_,gun.bank_))
            for(auto &draw:draws)draw.foreground_layout=layout_;
        return vertices;
    }
    std::size_t hits()const{return hits_;}
private:
    std::shared_ptr<const RetainedForegroundLayout> layout_;
    std::size_t hits_{};
};
}
