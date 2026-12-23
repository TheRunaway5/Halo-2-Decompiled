#pragma once
#include "gameplay/objects/native_tu15_frame_node_chain.hpp"

namespace halo2::native_frame_codec {
using Word=std::uint32_t;
using Quaternion=std::array<Word,4>;
using Keys=std::array<std::int16_t,4>;
using Channel=native_frame_nodes::CodecChannel;

// 1E5DF0's native stack record is copied only when all three words
// belong to the caller's frame. The pointers are rechecked at each use.
struct Block {
    Word data,header,count;
};
struct Rotation {
    Keys current,next;
    Quaternion base;
    Word fraction,mxcsr;
    bool interpolate;
};
struct Output {
    Quaternion decoded,orientation;
};
using Compose=Output (*)(const Rotation&) noexcept;

// Only the animation sample is shared between simulation and placement.
// Never install a presentation provider for a simulation call.
struct Provider {
    inline static thread_local const Provider* current{};
    const SourcePhysicsContactMemory* memory;
    const native_frame_nodes::Provider* placement;
    const void* context;
    bool (*initialize)(const void*,const Channel&,Word);
    bool (*select)(const void*,const Block&,bool first,bool forced);
    bool (*layer)(const void*,Word mxcsr,Compose);

    static const Provider* for_memory(const SourcePhysicsContactMemory& memory) noexcept {
        const auto* p=current;
        return p && p->memory==&memory && p->placement==native_frame_nodes::Provider::current?p:nullptr;
    }
};
} // namespace halo2::native_frame_codec
