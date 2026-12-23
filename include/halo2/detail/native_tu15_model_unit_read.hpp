#pragma once
#include "halo2/detail/native_tu15_model_unit_stats.hpp"
#include "halo2/native_tu15_draw_units.hpp"
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <span>

namespace halo2::detail {
// 136CE0 -> 2CBD0. Only the 21 caller arguments are values. Take their
// snapshot after the entry checks and before either argument writeback.
// The optional view proves a single committed, callback-free read extent.
template<class ReadWord>
inline void read_model_unit_arguments_tu15(const SourcePhysicsContactMemory& memory,
    std::uint32_t sp,NativeTu15DrawUnitCall& call,bool ordered,ReadWord read_word) {
    static const bool reference=[] {
        const auto* p=std::getenv("HALO2_REFERENCE_MODEL_UNIT_READ");return p && *p;
    }();
    auto destination=std::as_writable_bytes(std::span(call.stack));
    static_assert(decltype(destination)::extent==21u*4u);
    if(!ordered && !reference && std::endian::native==std::endian::little &&
       std::uint64_t(sp)+4u+destination.size()<=(std::uint64_t{1}<<32)) {
        const auto source=memory.try_read_view(sp+4u,destination.size());
        if(source && source->size()==destination.size()) {
            // A destination overlapping the frame could alter later words.
            const std::less<const std::byte*> before;
            if(!before(source->data(),destination.data()+destination.size()) ||
               !before(destination.data(),source->data()+source->size())) {
                std::memcpy(destination.data(),source->data(),destination.size());
                record_model_unit_access(ModelUnitAccess::Read,true);
                return;
            }
        }
    }
    // Keep per-word address wrap, partial progress and the original fault.
    record_model_unit_access(ModelUnitAccess::Read,false);
    for(unsigned i=0;i<call.stack.size();++i)call.stack[i]=read_word(sp+4u+4u*i);
}
}
