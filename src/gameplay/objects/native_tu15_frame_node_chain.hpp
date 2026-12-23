#pragma once
#include "halo2/detail/source_render_node_program.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include <array>
#include <span>

namespace halo2 { class SourcePhysicsContactMemory; }
namespace halo2::native_frame_nodes {
using Word = std::uint32_t;
using Bytes = std::span<const std::byte>;
using Matrix = std::array<Word,13>;
using Orientation = std::array<Word,8>;
// BFF20 publishes the model, secondary and partition spheres in that order
// while detached. The existing connected case owns relinking and callbacks.
struct BoundsInput {
    Matrix node;
    Word scale;
    std::array<Word,12> definition;
};
struct Spheres {
    std::array<Word,4> model,secondary,partition;
};
using ComposeBounds=Spheres(*)(const BoundsInput &,Word mxcsr) noexcept;
// 2835B0 alternates between the track bitmap and the channel block.
// The two uninterrupted runs can take separate, short-lived borrows.
struct CodecChannel {
    Word entry, mask, index, animation, orientations, flag;
};
struct Chain {
    Word count, nodes, orientations, model;
    Word initialized, epsilon;
    std::array<Word,8> mask;
    Word mxcsr{};
    detail::SourceRenderNodeProgram::Compose compose{};
    bool driven(Word node) const { return mask[node/32] & (1u << (node%32)); }
};

// BF0C0 has already built the root and all physics-controlled nodes.
// Only the remaining parent-ordered products are free of callbacks.
struct Views {
    Bytes orientations, matrices;
    std::array<std::uint16_t,256> parent;
    Word epsilon;
};
struct Build {
    void (*stores)(void *,const Chain &,const Views &,SourceRuntimeNativeWriteWindow &);
    std::uint64_t (*direct)(void *,const Chain &,const Views &,std::span<std::byte>) noexcept;
};
struct RotationCounts {
    unsigned long long normalized{},products{},interpolated{};
};
struct Provider {
    inline static thread_local const Provider *current{};
    const SourcePhysicsContactMemory *memory;
    const void *context;
    bool (*build)(const void *, const Chain &, void *, Build);
    bool (*defaults)(const void *,Word model,Word output,Word count);
    bool (*clear_tracks)(const void *);
    bool (*reset_channel)(const void *,const CodecChannel &);
    bool (*bounds)(const void *,Word body,Word definition,Word nodes,Word mxcsr,ComposeBounds){};
    RotationCounts* rotations{};
};
} // namespace halo2::native_frame_nodes
