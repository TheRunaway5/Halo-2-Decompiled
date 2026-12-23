#pragma once
#include "rendering/models/model_world_pose_cache.hpp"
#include <map>

namespace halo2 {
struct RetainedModelDraws;
// Sections and compatible views reuse a full skin. Each draw still selects
// its own sections and shaders. Inter-frame reuse is opt-in for CPU poses.
class ModelFramePoseCache {
    // The selected CPU output follows its pose across adjacent frames. A
    // removed owner loses both, even if an allocator later reuses its address.
    struct Slot : ModelWorldPoseCache {
        // Mesh identity and its immutable section index outlive a change
        // of WORLD coordinates. A replaced LOD bank loses both.
        struct Section {
            const RenderModel* model{};
            std::shared_ptr<const ModelSectionIndex> index;
            std::shared_ptr<const RetainedModelDraws> draw;
        };
        Section selection;
        // Vehicles submit one section at a time. Keep these independent.
        std::map<unsigned,Section> sections;
    };
    using Bank=std::map<std::pair<std::uint32_t,unsigned>,Slot>;
    Bank poses_,previous_cpu_;
    friend struct RetainedModelDraws;
    // A retained draw can finish after this bank has rotated or been
    // cleared. Only its issuing frame may promote the completed CPU skin.
    std::uint64_t generation_{};
    unsigned builds_{},reuses_{};
    std::span<const Vertex> update_cpu(const Bank::key_type& key,const RenderModel& model,
        std::span<const Transform> nodes,bool preserve_effects,ModelSkinStream** section=nullptr) {
        if(!previous_cpu_.empty()) {
            auto retained=previous_cpu_.extract(key);
            if(retained && poses_.insert(std::move(retained)).inserted)preserve_effects=true;
        }
        auto& slot=poses_[key];
        const auto result=slot.update(model,nodes,preserve_effects,false,false,section);
        if(result.reused)++reuses_;else ++builds_;
        return result.pose.vertices;
    }
public:
    // Only the last frame's active keys can be reused. A first touch has to
    // preserve the arithmetic effects of a fresh skin on this worker. Later
    // sections of the same frame keep the usual within-frame admission.
    void begin_cpu_frame()noexcept {
        ++generation_;
        previous_cpu_.clear();
        previous_cpu_.swap(poses_);
        builds_=reuses_=0;
    }
    std::span<const Vertex> update(std::uint32_t owner,unsigned lod,
        const RenderModel &model,std::span<const Transform> nodes) {
        return update_cpu({owner,lod},model,nodes,false);
    }
    unsigned builds() const noexcept{return builds_;}
    unsigned reuses() const noexcept{return reuses_;}
    void clear()noexcept {++generation_;poses_.clear();previous_cpu_.clear();builds_=reuses_=0;}
    ModelWorldPoseCache::DeferredResult update_factory(std::uint32_t owner,unsigned lod,
        const RenderModel &model,std::span<const Transform> nodes,bool allow_gpu) {
        const auto result=poses_[{owner,lod}].update_factory(model,nodes,allow_gpu);
        if(result.reused)++reuses_;else ++builds_;
        return result;
    }
    std::span<const Vertex> update_preserving_effects(std::uint32_t owner,unsigned lod,
        const RenderModel &model,std::span<const Transform> nodes) {
        return update_cpu({owner,lod},model,nodes,true);
    }
    ModelWorldPoseCache::DeferredResult update_deferred(std::uint32_t owner,unsigned lod,
        const RenderModel &model,std::span<const Transform> nodes,bool preserve_effects=false) {
        const auto result=poses_[{owner,lod}].update_deferred(model,nodes,preserve_effects);
        if(result.reused)++reuses_;else ++builds_;
        return result;
    }
};
}
