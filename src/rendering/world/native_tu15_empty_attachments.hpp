#pragma once
#include "halo2/source_runtime_write_protection.hpp"
#include <cstdint>
#include <optional>

namespace halo2 {
class SourceRuntimeMemory;
class SourceRuntimeWriteSerial;
namespace detail {
// Borrowed only by the command walk on the owning World executor. The caller
// has a normal top-level frame, no trace or store observer, and owns topology.
struct EmptyRenderAttachments {
    // 41970's frame and four saved registers, then return address and arguments.
    static constexpr std::uint32_t below_sp=0x1ca0u+16u,stack_bytes=below_sp+12u;
    SourceRuntimeMemory& memory;
    const void* camera_receipts;
    std::uint32_t sp;
    std::uint32_t& cursor;
    const SourceRuntimeWriteSerial* serial{};
    struct Work {std::uint32_t inactive_rows{};bool window{},reused{};};
    bool submit(std::uint32_t object,std::uint32_t mode,std::uint32_t flags,Work* work=nullptr) const;
};
// A run of call-free D7230/41970 pairs shares one caller stack. Leave the
// window before any callback or fallback, including an early exit. The queue
// walker between pairs only reads the current World on the same executor.
class EmptyRenderAttachmentBatch {
    const EmptyRenderAttachments& pair_;
    std::optional<SourceRuntimeNativeWriteWindow> window_;
    using Work=EmptyRenderAttachments::Work;
    bool attempt(std::uint32_t object,std::uint32_t mode,std::uint32_t flags,Work*);
public:
    explicit EmptyRenderAttachmentBatch(const EmptyRenderAttachments& pair):pair_(pair){}
    bool submit(std::uint32_t object,std::uint32_t mode,std::uint32_t flags,Work* work=nullptr);
};
}
}
