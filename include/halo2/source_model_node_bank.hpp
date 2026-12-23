#pragma once
#include "halo2/detail/source_model_writes.hpp"
#include "halo2/presented_model_node_bank.hpp"
#include "halo2/source_model_resources.hpp"
#include "halo2/transform.hpp"
#include <memory>

namespace halo2 {
struct SourceModelNodeWorld {
    SourceModelResourceWorld memory;
    bool resource_cache_present{}; // Actual4E6494 null gate.
    // DeepBD610 animation/deferred-node production remains an explicit owner.
    // Its caller-owned bank may be mutated before the returned token is read.
    std::function<std::uint32_t(std::uint32_t,std::uint32_t,std::uint32_t)> deferred_nodes;
    // Read-only handoff of the effective WORLD input before palette creation,
    // including models whose original deferred-node gate returns immediately.
    std::function<void(std::uint32_t,std::uint32_t,std::int32_t)> observed_world_nodes;
    std::function<std::shared_ptr<void>(std::uint32_t,std::uint32_t,std::uint32_t,unsigned)> presented_world_nodes;
    model_writes::Service native_stores{};
    // Optional synchronous TU1.5 owner. Only the real bank may authorize a
    // render span: direct reads, ordinary writes, and resident130980 requests
    // must all use that bank. A refusal runs the physical publication above.
    std::function<PresentedModelNodeRead(std::uint32_t,std::uint32_t,unsigned)> render_world_nodes;
    std::function<bool(const SourcePhysicsContactMemory&,std::span<const SourceRuntimeNativeWriteRange>,
        const std::function<void()>&)> with_render_nodes;
    std::function<void(std::uint32_t,const PresentedModelNodeRead&)> observed_render_nodes;
    // A committed recipient can keep a staged backing callback that
    // prevents ordinary extent discovery. Only its physical allocation
    // owner can prove the same committed range. This is an identity check.
    // with_render_nodes still admits the write policy and executes stores.
    std::function<bool(const SourcePhysicsContactMemory&,
        SourceRuntimeNativeWriteRange)> retained_render_extent;
};
// Whole1376C0 over current WORLD nodes and literal inverse binds. Output is
// three float4 rows per node; every remaining output byte survives.
std::int32_t source_model_skin_node_bank(std::uint32_t model,std::uint32_t nodes,
    std::uint32_t output,const SourceModelResourceWorld&);
// Whole137800, including native1376C0/compound blends, compact palette, ordered
// resident section maps and their literal fallback counts. OriginalBD610's
// no-local-node and positive deferred-counter returns are native; deeper
// animation updates and12DE70 publication remain explicit owners.
void source_model_geometry_node_bank(std::uint32_t owner,std::uint32_t model,
    std::uint32_t nodes,std::uint32_t selected,std::int32_t lod,
    std::uint32_t first_person,std::uint32_t output,const SourceModelNodeWorld&);
// 4B5D0 supplies its current admission memory and the actual 4B88A
// allocation extent directly, without republishing the memory callbacks.
void source_model_geometry_node_bank(std::uint32_t owner,std::uint32_t model,
    std::uint32_t nodes,std::uint32_t selected,std::int32_t lod,
    std::uint32_t first_person,std::uint32_t output,const SourceModelNodeWorld&,
    const SourceModelResourceWorld& memory,std::size_t allocation_bytes);
}
