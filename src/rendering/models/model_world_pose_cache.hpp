#pragma once
#include "model_pose_effects.hpp"
#include "model_skin_stream.hpp"
#include "halo2/model.hpp"
#include "halo2/model_skin_submission.hpp"
#include "halo2/transform.hpp"
#include <cfenv>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <memory>
#if defined(__SSE2__) || defined(_M_X64)
#include <emmintrin.h>
#endif

namespace halo2 {
// The model's source vertices, skin bindings and hierarchy stay immutable and
// outlive this cache. Always sample current WORLD nodes before calling update.
// Returned storage stays valid until this cache is updated or destroyed.
class ModelWorldPoseCache {
    friend class ModelFramePoseCache;
    const RenderModel *model_{};
    std::vector<Transform> nodes_;
    std::vector<Vertex> vertices_;
    // Late selected draws can keep the completed full CPU pose. The frame
    // cache may advance or retire, including a different pose of this owner.
    std::shared_ptr<std::vector<Vertex>> pinned_;
    std::vector<std::array<float,12>> palette_;
    bool gpu_{},deferred_{},factory_{};
    // An admitted deferred pose borrows the model's immutable local bank
    // instead of a full copy (HALO2_REFERENCE_COPY_DEFERRED_POSES=1 copies).
    bool borrowed_{},compact_{};
    int rounding_{};
    unsigned mxcsr_{};
    ModelPoseEffects effects_;
    ModelSkinStream stream_;
    // A replacement bank must not inherit the expanded CPU attributes
    // or the stream of its predecessor at the same RenderModel address.
    const Vertex* dynamic_vertices_{};
    const SkinBinding* dynamic_bindings_{};
    std::uint64_t publication_{};
    // A compact pose owns the original palette or completed deformation.
    // Complete all pending corners before exposing a full or pinned bank.
    void complete_cpu() noexcept {
        if(!compact_)return;
        stream_.expand_all(pinned_?*pinned_:vertices_);
        compact_=false;
    }
public:
    // Identifies the completed immutable result, including rebuilds caused by
    // the arithmetic-effects gate even when the WORLD input is unchanged.
    std::uint64_t publication()const noexcept {return publication_;}
    std::shared_ptr<const std::vector<Vertex>> pin_cpu() {
        if(!publication_ || deferred_ || factory_ || borrowed_)
            throw FormatError("Cannot pin an incomplete or non-CPU WORLD skin");
        complete_cpu();
        if(!pinned_)pinned_=std::make_shared<std::vector<Vertex>>(std::move(vertices_));
        return pinned_;
    }
    bool owns_cpu(const std::shared_ptr<const std::vector<Vertex>>& pin) const noexcept {
        return pin && pin==pinned_;
    }
    struct Result {std::span<const Vertex> vertices;bool reused{};};
    struct DeferredResult {ModelSkinWorldPoseView pose;bool reused{};};
    Result update(const RenderModel &model,std::span<const Transform> nodes) {
        const auto result=update(model,nodes,false,false);
        return {result.pose.vertices,result.reused};
    }
    // Selected geometry previously computed a fresh skin. Preserve its normal
    // arithmetic/errno effects or rebuild; diagnostic modes always compute.
    Result update_preserving_effects(const RenderModel &model,std::span<const Transform> nodes) {
        const auto result=update(model,nodes,true,false);
        return {result.pose.vertices,result.reused};
    }
    // This mode owns the same original cache policy, but a cold admitted fill
    // retains local records and palette rows until the renderer deforms them.
    DeferredResult update_deferred(const RenderModel &model,std::span<const Transform> nodes,
                                  bool preserve_effects=false) {
        return update(model,nodes,preserve_effects,true);
    }
    // Retain the complete original pose-factory result, including CPU palette
    // rows. CPU/GPU admission remains a key; hits preserve the fresh factory's
    // FP/errno effects through the same strict gate as selected CPU consumers.
    DeferredResult update_factory(const RenderModel &model,std::span<const Transform> nodes,
                                  bool allow_gpu) {
        return update(model,nodes,true,allow_gpu,true);
    }
    // Only the single-view dynamic scene owns this complete factory bank.
    // All requested vertices are current before a view can be published.
    DeferredResult update_dynamic_cpu(const RenderModel &model,std::span<const Transform> nodes,bool& streamed) {
        streamed=false;
        return update(model,nodes,true,false,true,nullptr,&streamed);
    }
private:
    DeferredResult view(bool reused,ModelSkinStream** section) {
        // Only the frame-owned section gather can consume the two banks
        // together. Full views and pinned readers get every current corner.
        if(section && compact_) {
            *section=&stream_;
            return {{model_->mesh.vertices,palette_,false},reused};
        }
        complete_cpu();
        const auto& bank=borrowed_?model_->mesh.vertices:pinned_?*pinned_:vertices_;
        return {{bank,palette_,gpu_},reused};
    }
    DeferredResult update(const RenderModel &model,std::span<const Transform> nodes,
                          bool preserve_effects,bool deferred,bool factory=false,
                          ModelSkinStream** section=nullptr,bool* dynamic_cpu=nullptr) {
        if(section)*section=nullptr;
        const auto rounding=std::fegetround();unsigned mxcsr=0;
#if defined(__SSE2__) || defined(_M_X64)
        // GPU admission consumes PE after palette construction. Equal incoming
        // PE plus equal WORLD/control inputs preserves that admission even if
        // a preceding CPU deformation was what originally set the flag.
        // Other sticky effects remain covered by the strict terminal gate.
        mxcsr=_mm_getcsr()&(0xffc0u|(deferred?0x20u:0u));
#endif
        const bool replaced=dynamic_cpu && (dynamic_vertices_!=model.mesh.vertices.data() ||
            dynamic_bindings_!=model.skin.data() || model.mesh.vertices.size()!=vertices_.size() ||
            model.skin.size()!=vertices_.size());
        const bool same=!replaced && model_==&model && deferred_==deferred && factory_==factory && rounding_==rounding && mxcsr_==mxcsr && nodes_.size()==nodes.size() &&
            (nodes.empty() || !std::memcmp(nodes_.data(),nodes.data(),nodes.size_bytes()));
        if(same && !preserve_effects && !deferred)return view(true,section);
        const auto before=ModelPoseEffects::capture();
        if(same && !preserve_effects && before.normal)return view(true,section);
        if(same && preserve_effects && effects_.covered_by(before))return view(true,section);
        // Publish only a complete successful skin; failed inputs leave the
        // preceding immutable result and its key together.
        static const bool copy_deferred=[]{const auto *p=std::getenv("HALO2_REFERENCE_COPY_DEFERRED_POSES");return p && *p;}();
        // Factory callers copy the returned span into their own bank, and
        // deferred callers select from it, so neither needs a private copy
        // of an admitted (undeformed) bank.
        const bool borrow=(deferred || factory) && !copy_deferred;
        ModelSkinWorldPose pose;
        std::vector<Transform> retained(nodes.begin(),nodes.end());
        bool streamed=false;
        if(dynamic_cpu && !replaced && borrow && factory_ && !deferred_ && !gpu_ &&
           model_==&model && !pinned_ && before.normal && vertices_.size()>=64 &&
           model.vertex_origins.size()==vertices_.size() &&
           !std::getenv("HALO2_REFERENCE_DYNAMIC_CPU_STREAM") &&
           !std::getenv("HALO2_REFERENCE_SKIN_STREAM") &&
           !std::getenv("HALO2_REFERENCE_SKIN_REPEATS") &&
           !std::getenv("HALO2_REFERENCE_SKIN_VERTEX_COPY")) {
            streamed=stream_.update_factory(model,nodes,vertices_,pose);
            *dynamic_cpu=streamed;
        } else if(borrow)pose=model_skin_world_pose_borrowed(model,nodes,deferred);
        else if(factory||deferred)pose=model_skin_world_pose(model,nodes,deferred);
        else {
            // Only the last holder may stream a changed pose into the
            // previous CPU bank. A delayed selection keeps its exact bytes.
            auto& prior=pinned_?*pinned_:vertices_;
            if((!pinned_ || pinned_.use_count()==1) &&
               model_==&model && !deferred_ && !factory_ && before.normal &&
               prior.size()>=512 && model.vertex_origins.size()==prior.size() &&
               !std::getenv("HALO2_REFERENCE_SKIN_STREAM") &&
               !std::getenv("HALO2_REFERENCE_SKIN_REPEATS") &&
               !std::getenv("HALO2_REFERENCE_SKIN_VERTEX_COPY")) {
                const auto skin=model_skin_world_palette(model,nodes);
                streamed=stream_.evaluate(model,skin,prior.size(),compact_,section!=nullptr);
            }
            if(!streamed)pose.vertices=skin_model_world_nodes(model,nodes);
        }
        if(!streamed) {vertices_=std::move(pose.vertices);pinned_.reset();}
        compact_=streamed && !factory;
        if(model_!=&model || deferred || replaced || (factory && !dynamic_cpu))stream_={};
        dynamic_vertices_=dynamic_cpu?model.mesh.vertices.data():nullptr;
        dynamic_bindings_=dynamic_cpu?model.skin.data():nullptr;
        palette_=std::move(pose.palette);
        gpu_=pose.gpu;nodes_=std::move(retained);factory_=factory;borrowed_=borrow && pose.gpu;
        effects_.record(before);
        model_=&model;deferred_=deferred;rounding_=rounding;mxcsr_=mxcsr;
        if(++publication_==0)++publication_;
        return view(false,section);
    }
};
}
