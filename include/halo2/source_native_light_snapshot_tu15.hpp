#pragma once
#include "halo2/effect_light_view.hpp"
namespace halo2 {
class SourceRuntimeMemory;
// Read-only copy of the completed native light and spatial data arrays.
// Full generations, occupied order, partial lists and retained record bytes
// are simulation-owned. Presentation may update only its private view fields;
// it must not allocate, tick, register, retire or republish this snapshot.
struct SourceNativeLightSnapshotTu15 {
    SourceEffectLightDatumPool lights;
    SourceEffectLightSpatialPool spatial;
    explicit SourceNativeLightSnapshotTu15(std::size_t clusters):spatial(clusters){}
};
SourceNativeLightSnapshotTu15 source_native_light_snapshot_tu15(
    const SourceRuntimeMemory&,std::size_t clusters);

// Presentation scratch, private to one effects owner. Only the validated
// spatial links survive a query. No borrowed WORLD addresses, definitions,
// visibility decisions, camera fades or stamps are cached.
class SourceNativeLightQueryTu15 {
    struct Row {std::uint32_t id;SourceEffectLightDatumPool::Record fields;};
    std::vector<Row> rows_;
    std::vector<std::uint32_t> heads_;
    std::vector<std::byte> graph_,pending_;
    std::vector<std::vector<std::uint32_t>> clusters_;
    std::uint64_t hits_{},builds_{},receivers_{};
    void refresh(const SourceRuntimeMemory&,std::size_t clusters);
public:
    SourceEffectLightView query(const SourceRuntimeMemory&,std::size_t clusters,
        const SourceEffectLightDefinitions&,SourceEffectLightQueryState&,
        SourceEffectLightCollectionContext);
    // A nonzero receiver pass has no collection, only validation,
    // definition resolution and the shared epoch transition.
    std::uint32_t receiver_epoch(const SourceRuntimeMemory&,std::size_t clusters,
        const SourceEffectLightDefinitions&,SourceEffectLightQueryState&);
    std::uint64_t hits() const {return hits_;}
    std::uint64_t builds() const {return builds_;}
    std::uint64_t receivers() const {return receivers_;}
};
}
