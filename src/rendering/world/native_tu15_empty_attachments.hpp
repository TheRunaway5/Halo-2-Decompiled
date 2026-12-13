#pragma once
#include <cstdint>

namespace halo2 {
class SourceRuntimeMemory;
namespace detail {
// Borrowed only by the command walk on the owning World executor. The caller
// has a normal top-level frame, no trace or store observer, and owns topology.
struct EmptyRenderAttachments {
    SourceRuntimeMemory& memory;
    const void* camera_receipts;
    std::uint32_t sp;
    std::uint32_t& cursor;
    bool submit(std::uint32_t object,std::uint32_t mode,std::uint32_t flags) const;
};
}
}
