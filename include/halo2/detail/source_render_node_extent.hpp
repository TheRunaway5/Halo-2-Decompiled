#pragma once
#include "halo2/source_runtime_write_protection.hpp"

namespace halo2 {
class SourcePhysicsContactMemory;
namespace detail {
// One synchronous palette visit can prove two host spans disjoint without
// borrowing the hidden bytes of a pending placement. Only the render field
// owner can provide the bounds. There is no pointer or data accessor.
class SourceRenderNodeExtent final {
    friend class SourceRuntimeRenderFields;
    const std::byte* first_{};
    const std::byte* end_{};
    SourceRenderNodeExtent(const std::byte* first,std::size_t bytes)
        :first_(first),end_(first+bytes) {}
public:
    SourceRenderNodeExtent()=default;
    explicit operator bool()const noexcept{return first_!=nullptr;}
    bool disjoint(std::span<const std::byte> bytes)const noexcept {
        const std::less<const std::byte*> before;
        return !first_ || bytes.empty() || !before(first_,bytes.data()+bytes.size()) ||
            !before(bytes.data(),end_);
    }
};

// Preserve the existing retained physical range service and its ABI.
// Only this exact owner also supports an opaque, topology-only query.
struct SourceRenderNodeOwner final {
    using Range=SourceRuntimeNativeWriteRange;
    using Service=std::function<bool(const SourcePhysicsContactMemory&,Range)>;
    const void* context{};
    bool (*inspect)(const void*,const SourcePhysicsContactMemory&,Range,SourceRenderNodeExtent*){};

    bool operator()(const SourcePhysicsContactMemory& bank,Range range)const {
        return context && inspect && inspect(context,bank,range,nullptr);
    }
    static SourceRenderNodeExtent pending(const Service& service,
            const SourcePhysicsContactMemory& bank,Range range) {
        SourceRenderNodeExtent extent;
        const auto* owner=service.target<SourceRenderNodeOwner>();
        if(!owner || !owner->context || !owner->inspect ||
           !owner->inspect(owner->context,bank,range,&extent))return {};
        return extent;
    }
};
} // namespace detail
} // namespace halo2
