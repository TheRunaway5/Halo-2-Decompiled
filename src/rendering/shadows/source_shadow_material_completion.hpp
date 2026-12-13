#pragma once
#include "halo2/source_live_shadow_phase_inputs_tu15.hpp"
#include "halo2/source_shadow_raw_draw.hpp"
#include "source_shadow_collection_stats.hpp"
#include <algorithm>
#include <cstring>
#include <memory>
#include <mutex>
#include <utility>
#include <vector>

namespace halo2::detail {
// One immutable resolution per scene slot. The alias keeps the resolution
// alive when an outstanding root outlives the slot or the whole scene.
class ResidentShadowPass {
    std::shared_ptr<const SourceLiveShadowPassTu15> resident_;
public:
    explicit ResidentShadowPass(MenuWorldSourcePass pass)
        :resident_(std::make_shared<const SourceLiveShadowPassTu15>(std::move(pass))){}
    const SourceLiveShadowPassTu15& selected()const{return *resident_;}
    const MenuWorldSourcePass& pass()const{return resident_->pass();}
    std::shared_ptr<const MenuWorldSourcePass> share()const{return {resident_,&pass()};}
};

// The selected phase owns the unmodified camera and residue. A live root
// owns c31..36 and c40..48. Until the next World call only c18..30 vary
// with the material, and a foreground entry may have overwritten c0..3.
// The binding takes its own copy before the next descriptor is prepared.
class ShadowPhaseConstants {
    const SourceShadowUniforms& root_;
    const MenuWorldSourceConstants* base_{};
    unsigned interval_{};
    MenuWorldSourceConstants bank_;
public:
    explicit ShadowPhaseConstants(const SourceShadowUniforms& root):root_(root){}
    MenuWorldSourceConstants& prepare(const MenuWorldSourceConstants& base,
        const SourceShadowMaterial& material,unsigned interval) {
        // Interval zero always requests an independent diagnostic binding.
        if(!interval || interval!=interval_ || &base!=base_) {
            bank_=source_shadow_raw_constants(base,material,root_);
            interval_=interval;base_=&base;
        } else {
            std::memcpy(bank_.data(),base.data(),4*sizeof(ShaderVector));
            std::memcpy(bank_.data()+18,material.material.program_constants[1].data(),13*sizeof(ShaderVector));
            if(auto* stats=shadow_collection_stats())++stats->constant_hits;
        }
        return bank_;
    }
};
// The fixed shadow scene preloads the selected layer with opacity 1. For
// a single static pass the only varying input to bind_pass is scalar 17.
// Keep animated owners, signed texel conversion and other externs on the
// full preparation path. The caller still validates the completed draw.
class ResidentShadowMaterial {
    const std::shared_ptr<const SourceShadowMaterial> resident_;
    std::vector<ShaderRemap> mappings_;
    bool animated_{},eligible_{};
    mutable std::mutex mutex_;
    mutable std::shared_ptr<const SourceShadowMaterial> last_,prior_;
public:
    explicit ResidentShadowMaterial(std::shared_ptr<const SourceShadowMaterial> resident)
        :resident_(std::move(resident)) {
        const auto& material=resident_->material;
        animated_=std::ranges::any_of(material.animated_textures,[](const auto& bank){return !bank.empty();});
        const auto& pass=material.passes.at(material.forward_pass_index);
        if(animated_ || !pass.state_externs.empty() || !pass.vertex_externs.empty() ||
           std::ranges::any_of(material.texture_states,[](const auto& stage){return stage.color_sign!=0;}))
            return;
        for(const auto& mapping:pass.pixel_externs) {
            if((mapping.component&7)>=4 || (mapping.source!=17 && mapping.source!=22))return;
            if(mapping.source==17)mappings_.push_back(mapping);
        }
        eligible_=true;
    }
    const SourceShadowMaterial& authored()const{return *resident_;}
    bool animated()const{return animated_;}
    std::shared_ptr<const SourceShadowMaterial> complete(float opacity)const {
        if(!eligible_)return {};
        if(mappings_.empty())return resident();
        const auto& material=resident_->material;
        const auto& pass=material.passes.at(material.forward_pass_index);
        // Replay mappings under the current FP environment even for a repeated
        // opacity. Only the exact resulting words can select a retained pass.
        auto program=pass.program;
        std::array<float,256> scalars{};scalars[17]=opacity;
        remap_pixel_externs(program,scalars,{},mappings_,pass.fragments,material.shader_switches);
        const auto matches=[&](const PixelProgram& other) {
            return program.words==other.words && program.fragment_offsets==other.fragment_offsets;
        };
        if(matches(material.forward_program))return resident();
        // Two alternating casters or views often bind one slot with distinct
        // opacity. Retain at most the last two exact non-resident programs.
        // Outstanding roots still own any evicted result through submission.
        const std::lock_guard lock(mutex_);
        if(last_ && matches(last_->material.forward_program)) {
            if(auto* stats=shadow_collection_stats())++stats->opacity_hits;
            return last_;
        }
        if(prior_ && matches(prior_->material.forward_program)) {
            std::swap(last_,prior_);
            if(auto* stats=shadow_collection_stats()) {
                ++stats->opacity_hits;
                ++stats->prior_hits;
            }
            return last_;
        }
        auto completed=std::make_shared<SourceShadowMaterial>(*resident_);
        completed->material.forward_program=program;
        prior_=std::move(last_);
        last_=std::move(completed);
        if(auto* stats=shadow_collection_stats())++stats->opacity_builds;
        return last_;
    }
private:
    const std::shared_ptr<const SourceShadowMaterial>& resident()const {
        if(auto* stats=shadow_collection_stats())++stats->resident;
        return resident_;
    }
};
}
