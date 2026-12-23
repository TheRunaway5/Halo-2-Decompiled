#pragma once

#include "physics/runtime/native_tu15_frame_effect_update.hpp"
#include "physics/runtime/native_tu15_frame_mopp_ray.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <utility>

namespace halo2::native_frame_effect_update {
// Both original units implement FUCOMIP and partial MMX words identically.
// The preparer authenticates this definition against each original. The
// caller keeps its own derived type, including separate Replay<State> data.
struct SharedState : ::halo2::physics_world_runtime_detail::WorldState {
    using ::halo2::physics_world_runtime_detail::WorldState::WorldState;
    void unordered_compare_and_pop(long double other) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        const auto value=fp.st(0);unsigned char carry,zero,parity;
        // FUCOMIP retains extended operands and its unordered-NaN semantics.
        asm volatile("fldt %4\n\tfldt %3\n\tfucomip %%st(1),%%st\n\tsetb %0\n\tsete %1\n\tsetp %2\n\tfstp %%st(0)"
            :"=qm"(carry),"=qm"(zero),"=qm"(parity):"m"(value),"m"(other):"cc","st");
        flags.cf=carry;flags.zf=zero;flags.pf=parity;flags.af=flags.sf=flags.of=false;
        fp.status&=~0x200u;fp.pop();
#else
        throw std::runtime_error("Original world unordered comparison backend unavailable");
#endif
    }
    std::array<std::uint64_t,8> partial_known{};
    std::uint8_t partial_valid{};
    std::pair<std::uint64_t,std::uint64_t> partial(unsigned index) {
        if(!active_mmx)partial_valid=0;
        begin_mmx();std::uint64_t value=0;
        for(unsigned i=0;i<8;++i)value|=std::uint64_t(std::to_integer<unsigned>(active_mmx->physical[index][i]))<<(i*8u);
        const auto known=(active_mmx->known_mask&(1u<<index))?~std::uint64_t{}:
            (partial_valid&(1u<<index))?partial_known[index]:0u;
        return {value,known};
    }
    void set_partial(unsigned index,std::uint64_t value,std::uint64_t known) {
        ::halo2::physics_world_runtime_detail::WorldState::set_mmx(index,value);
        partial_valid|=std::uint8_t(1u<<index);partial_known[index]=known;
        if(known!=~std::uint64_t{})active_mmx->known_mask&=std::uint8_t(~(1u<<index));
    }
    void set_mmx(unsigned index,std::uint64_t value) {set_partial(index,value,~std::uint64_t{});}
    std::uint32_t mmx_low_dword(unsigned index) {
        const auto [value,known]=partial(index);
        if(std::uint32_t(known)!=0xffffffffu)
            throw std::runtime_error("Required original MMX low dword unavailable");
        return std::uint32_t(value);
    }
    void unpack_mmx_words(unsigned destination,unsigned source,bool high) {
        const auto [a,ak]=partial(destination);const auto [b,bk]=partial(source);
        std::uint64_t value=0,known=0;
        for(unsigned i=0;i<2;++i) {
            const auto in=(i+(high?2u:0u))*16u,out=i*32u;
            value|=((a>>in)&65535u)<<out;value|=((b>>in)&65535u)<<(out+16u);
            known|=((ak>>in)&65535u)<<out;known|=((bk>>in)&65535u)<<(out+16u);
        }
        set_partial(destination,value,known);
    }
    void shift_mmx_dwords(unsigned destination,unsigned count) {
        const auto [a,ak]=partial(destination);std::uint64_t value=0,known=0;
        const auto shift=std::min(count,31u);
        for(unsigned i=0;i<2;++i) {
            const auto bits=std::uint32_t(a>>(i*32u)),mask=std::uint32_t(ak>>(i*32u));
            const auto result=std::uint32_t(std::bit_cast<std::int32_t>(bits)>>shift);
            auto result_mask=mask>>shift;
            if(shift && (mask&0x80000000u))result_mask|=0xffffffffu<<(32u-shift);
            value|=std::uint64_t(result)<<(i*32u);known|=std::uint64_t(result_mask)<<(i*32u);
        }
        set_partial(destination,value,known);
    }
    void emms() {::halo2::physics_world_runtime_detail::WorldState::emms();partial_valid=0;}

    const Inputs *effect_input{};
    const native_frame_mopp_ray::Program *ray_input{};
};

class Entry {
public:
    Entry(SharedState &s, const Inputs &input)
        : state_(s), previous_(std::exchange(state_.effect_input, &input)) {}
    ~Entry() { state_.effect_input = previous_; }
    Entry(const Entry &) = delete;
    Entry &operator=(const Entry &) = delete;
private:
    SharedState &state_;
    const Inputs *previous_;
};
} // namespace halo2::native_frame_effect_update
