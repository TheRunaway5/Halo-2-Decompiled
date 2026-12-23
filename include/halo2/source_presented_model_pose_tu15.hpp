#pragma once
#include "halo2/transform.hpp"
#include "halo2/presented_model_node_bank.hpp"
#include "halo2/source_shadow.hpp"
#include <array>
#include <memory>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <vector>

namespace halo2 {
class PhysicsLiveWorldTu15;
class SourcePhysicsContactMemory;
inline constexpr std::size_t source_presented_model_owner_capacity_tu15=2048;
inline constexpr std::size_t source_presented_model_node_capacity_tu15=256;
bool source_has_presented_model_pose_tu15(const SourcePhysicsContactMemory&)noexcept;
// A scope admitted after a palette was already built must precede the real
// next native model-frame entry. Never make an old palette appear fresh by
// changing its authentic cache token or stamp.
void source_validate_presented_model_frame_tu15(const SourcePhysicsContactMemory&,
    std::uint32_t object,std::uint32_t render_frame);
// Existing completed WORLD interpolation/prediction supplied by the actual
// submitting renderer. These inputs change presentation only, never animation
// selection, native object allocation, section choice or simulation authority.
struct SourcePresentedModelPoseTu15 {
    std::uint32_t object=~0u,definition=~0u,render_model=~0u;
    Transform root;
    ShadowCasterSphere sphere;
    std::vector<Transform> nodes;
};
void validate_source_presented_model_poses_tu15(std::span<const SourcePresentedModelPoseTu15>);
// Keep the wire/validation order intact. Palette lookup, adoption and the
// renderer share the full-datum order without copying a second set of nodes.
class SourcePresentedModelFrameTu15 final {
public:
    explicit SourcePresentedModelFrameTu15(std::vector<SourcePresentedModelPoseTu15>&&,
        bool render_node_inputs=false,std::shared_ptr<const PresentedModelNodeBank> late_nodes={});
    std::span<const SourcePresentedModelPoseTu15> rows() const noexcept{return rows_;}
    std::span<const std::uint16_t> order() const noexcept{return order_;}
    const SourcePresentedModelPoseTu15* find(std::uint32_t object) const noexcept;
    bool render_node_inputs() const noexcept{return render_node_inputs_;}
    std::span<const Transform> nodes(const SourcePresentedModelPoseTu15&) const;
    PresentedModelNodeRead acquire(const SourcePresentedModelPoseTu15&) const;
    unsigned count(const SourcePresentedModelPoseTu15&) const;
    const Transform& first(const SourcePresentedModelPoseTu15&) const;
    bool deferred() const noexcept{return bool(late_nodes_);}
    SourcePresentedModelFrameTu15(const SourcePresentedModelFrameTu15&)=delete;
    SourcePresentedModelFrameTu15& operator=(const SourcePresentedModelFrameTu15&)=delete;
private:
    friend class LocalRenderPublication;
    std::vector<SourcePresentedModelPoseTu15> rows_;
    std::vector<std::uint16_t> order_;
    // One-based row numbers belong to this frame, independent of node storage
    // that the renderer may recycle after releasing its last reader.
    std::optional<std::array<std::uint16_t,source_presented_model_owner_capacity_tu15>> by_slot_;
    bool render_node_inputs_{};
    std::shared_ptr<const PresentedModelNodeBank> late_nodes_;
};
// Borrow only during the current synchronous binding. The caller must prove
// the physical input has no other readers or aliases before using this span.
std::span<const Transform> source_presented_render_nodes_tu15(const SourcePhysicsContactMemory&,
    std::uint32_t object,std::uint32_t model,unsigned count);
// Only an immutable deferred bank can back a current-frame completion.
// All other successful lookups still require a copy before returning.
PresentedModelNodeRead source_acquire_presented_render_nodes_tu15(const SourcePhysicsContactMemory&,
    std::uint32_t object,std::uint32_t model,unsigned count);
// Private low-level input lease. Native kernel libraries own the registry
// and temporary node-bank use without depending on the gameplay World layer.
// Only the World adoption scope below can publish a binding.
class SourcePresentedModelInputBindingTu15 {
public:
    ~SourcePresentedModelInputBindingTu15();
private:
    friend class SourcePresentedModelPoseScopeTu15;
    SourcePresentedModelInputBindingTu15(SourcePhysicsContactMemory&,
        const SourcePresentedModelFrameTu15&,
        std::uint32_t frame,std::set<std::uint32_t> already_built);
    struct Impl;std::unique_ptr<Impl> impl_;
};
// The frame owns interpolated roots, spatial membership and node output
// during a synchronous presentation. The retained bank keeps persistent
// callback results. Taped and observed callers use an ordered undo journal.
class SourcePresentedModelPoseScopeTu15 {
public:
    SourcePresentedModelPoseScopeTu15(PhysicsLiveWorldTu15 &,
        std::span<const SourcePresentedModelPoseTu15>);
    SourcePresentedModelPoseScopeTu15(PhysicsLiveWorldTu15 &,
        std::shared_ptr<const SourcePresentedModelFrameTu15>);
    ~SourcePresentedModelPoseScopeTu15()noexcept(false);
    SourcePresentedModelPoseScopeTu15(const SourcePresentedModelPoseScopeTu15 &)=delete;
    SourcePresentedModelPoseScopeTu15 &operator=(const SourcePresentedModelPoseScopeTu15 &)=delete;
private:
    void adopt(PhysicsLiveWorldTu15&,std::span<const SourcePresentedModelPoseTu15>);
    struct Impl;std::unique_ptr<Impl> impl_;
};
// Native137800 input lifetime. BF640 always executes first. The sampled WORLD
// bytes occupy its actual returned source bank only while original palette,
// compound and region-map instructions consume them; no return is replaced.
class SourcePresentedModelNodeUseTu15 {
public:
    explicit SourcePresentedModelNodeUseTu15(SourcePhysicsContactMemory &);
    ~SourcePresentedModelNodeUseTu15();
    void publish(std::uint32_t object,std::uint32_t model,std::uint32_t nodes,
        unsigned count,bool first_person=false);
    SourcePresentedModelNodeUseTu15(const SourcePresentedModelNodeUseTu15 &)=delete;
private:
    SourcePhysicsContactMemory &memory_;
    std::uint32_t address_{};std::vector<std::byte> before_;
};
}
