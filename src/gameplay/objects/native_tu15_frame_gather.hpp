#pragma once

#include "halo2/physics_contact_runtime.hpp"

namespace halo2::physics_world_runtime_detail { struct WorldState; }

namespace halo2::native_frame_gather {
using Word=std::uint32_t;
using State=physics_world_runtime_detail::WorldState;
using Services=SourcePhysicsContactRuntimeServices;
using Abi=SourcePhysicsContactRuntimeAbi;
using Memory=SourcePhysicsContactMemory;

// Only a World frame can bypass the required-owner call to 145560. The
// normal owner handles observers, tests with custom children, and faults.
struct Result { Word count{}, mapped{}; };
// 16B4E8 keeps its registers in the caller until each child boundary.
struct AttachmentProduct {
    Word stack, frame, parent_nodes, marker;
    Word &node;
};
// 16B6AC and 16B6AF already resolved both authored marker records.
struct AttachmentMarkers {
    Word stack, frame, left, right;
};
struct MarkerPosition {
    Word x, y, z;
};
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    Result (*gather)(const void *,State &);
    bool (*marker)(const void *,Memory &,Abi &,const Services &,Word *,Word &,const Word *);
    bool (*rotation)(const void *,Memory &,Abi &,const Services &,Word *);
    bool (*camera)(const void *,State &,Word *,Word,Word){};
    bool (*attachment)(const void *,State &,Word *,AttachmentProduct){};
    bool (*reset)(const void *,State &,Word *,AttachmentMarkers,MarkerPosition &){};
};
} // namespace halo2::native_frame_gather
