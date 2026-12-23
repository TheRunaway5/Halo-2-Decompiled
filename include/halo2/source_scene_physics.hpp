#pragma once
#include "halo2/transform.hpp"
#include "halo2/native_runtime_address.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace halo2 {
class SourceRuntimeMemory;
class SceneObjects;
// A single read-only selection during a quiescent view walk. No object or
// memory mutation is allowed between selection and reading its transform.
// Roots without render models only need their definition.
class SourceScenePhysicsView {
public:
    SourceScenePhysicsView(const SourceRuntimeMemory &,std::uint32_t object_pool,std::uint32_t full_object);
    std::uint32_t definition() const noexcept {return definition_;}
    Transform transform() const;
    // A single local publication owns one of these per full object. Keep
    // values only. Never retain an address or a borrow of the live body.
    class RootCache {
        friend class SourceScenePhysicsView;
        std::array<std::byte,36> basis_position_{};
        std::uint32_t scale_{};
        bool mirrored_{},valid_{};
        Transform value_;
        std::size_t hits_{};
    public:
        std::size_t hits() const noexcept {return hits_;}
    };
    Transform transform(RootCache&) const;
private:
    const SourceRuntimeMemory &memory_;
    std::uint32_t pool_,header_,definition_;
};
Transform source_scene_physics_transform(const SourceRuntimeMemory &,
    NativeRuntimeAddress object_pool,std::uint32_t full_object);
std::vector<Transform> source_scene_physics_nodes(const SourceRuntimeMemory &,
    NativeRuntimeAddress object_pool,std::uint32_t full_object);
void publish_source_scene_physics(SceneObjects &,const SourceRuntimeMemory &,
    NativeRuntimeAddress object_pool);
// Read-only presentation of a live source object's root. TU1.5 BF5C3..BF620
// supplies position/+64, forward/+70, up/+7C, scale/+A0 and flag10 to BFC70.
// Attached objects consume the actual parent's WORLD node and handedness.
// Both identities are checked against the retained full salted object pool.
Transform source_scene_physics_transform(const SourceRuntimeMemory &,
    std::uint32_t object_pool,std::uint32_t full_object);
std::vector<Transform> source_scene_physics_nodes(const SourceRuntimeMemory &,
    std::uint32_t object_pool,std::uint32_t full_object);
// Publish completed source state for scene/render interpolation. This neither
// advances physics nor writes to the source bank or its placement metadata.
void publish_source_scene_physics(SceneObjects &,const SourceRuntimeMemory &,
    std::uint32_t object_pool);
}
