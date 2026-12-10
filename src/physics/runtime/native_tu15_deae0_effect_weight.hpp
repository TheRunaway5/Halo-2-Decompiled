#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_deae0_effect_weight {
using physics_world_runtime_detail::WorldState;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ebx;
using native_world_leaves_detail::edi;
using native_world_leaves_detail::edx;
using native_world_leaves_detail::esi;
using native_world_leaves_detail::esp;
using native_tu15_leaves::ordered_difference_ss;
using native_tu15_leaves::ordered_mul_ss;

constexpr std::uint32_t entry = 0xdec51u;
constexpr std::uint32_t weight_call = 0xdec88u;
constexpr std::uint32_t weight_return = 0xdec8du;
constexpr std::uint32_t bypass = 0xdecb8u;
constexpr std::uint32_t continuation = 0xdecbfu;

inline std::uint32_t shift_mode_bits(WorldState &state) {
    auto value = state.gp[edx];
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    // The following instruction's trace can see the immediate SHR's unspecified OF.
    const auto context = state.flags.bits();
    auto flags = ((context&0xd5u)<<8u)|((context>>11u)&1u);
    unsigned overflow{};
    asm volatile("addb $127,%%al;sahf;shrl $2,%2;seto %%cl;lahf;movzbl %%ah,%%eax"
        :"+&a"(flags),"=c"(overflow),"+&r"(value)::"cc");
    state.flags.load((flags&0xd5u)|((overflow&1u)<<11u));
    return value;
#else
    return state.flags.right(value,2u,4,false);
#endif
}

struct Resume { std::uint32_t pc; };

class Frame {
    WorldState &state;
    decltype(WorldState::gp) &gp = state.gp;
    const WorldState::InstructionCursor *cursor = state.live_instruction_cursor();
    std::uint32_t *position = cursor ? cursor->position : nullptr;
    bool provider_returned = false;

    void at(std::uint32_t pc) {
        if (provider_returned && !quiet())
            throw Resume{pc};
        provider_returned = false;
        if (position)
            *position = pc;
    }

    std::uint32_t read(std::uint32_t pc, std::uint32_t address, unsigned width = 4) {
        at(pc);
        const auto bits = physics_step_detail::r(state.memory,address,width);
        provider_returned = true;
        return bits;
    }

    __m128 scalar(std::uint32_t pc, std::uint32_t address) {
        return _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(read(pc,address))));
    }

public:
    explicit Frame(WorldState &s) : state(s) {}

    bool quiet() const {
        if (state.active_mmx || (_mm_getcsr() & 0x1f80u) != 0x1f80u)
            return false;
        if (!state.services.instruction)
            return !cursor && !state.observe;
        return cursor && state.live_instruction_cursor() == cursor && position == cursor->position &&
            WorldState::has_literal_service_sites(*cursor) && (!state.observe || cursor->observation_only_stores) &&
            !(cursor->first_trace && *cursor->first_trace) && !(cursor->second_trace && *cursor->second_trace);
    }

    template<class Invoke>
    std::uint32_t run(Invoke &invoke) {
        auto &flags = state.flags;
        flags.minus(read(entry,gp[ebx]+0x3dcu,1),1u,1);
        at(0xdec58u);
        if (!flags.zf)
            return bypass;

        gp[edx] = read(0xdec5au,gp[esi]+0x264u);
        at(0xdec60u); gp[edx] = shift_mode_bits(state);
        at(0xdec63u); state.set(edx,flags.logic(gp[edx]&1u,1),1);
        at(0xdec66u);
        physics_step_detail::w(state.memory,state.observe,0xdec66u,gp[esp]+0x13u,1,gp[edx]&0xffu);
        provider_returned = true;
        at(0xdec6au);
        if (flags.zf)
            return bypass;

        state.set(eax,read(0xdec6cu,gp[esp]+0x38u,1),1);
        at(0xdec70u); flags.logic(gp[eax]&0xffu,1);
        at(0xdec72u);
        if (!flags.zf)
            return bypass;

        gp[eax] = read(0xdec74u,0x4ecc1cu);
        gp[esi] = read(0xdec79u,gp[eax]+0x134u);
        gp[edi] = read(0xdec7fu,gp[esp]+0x110u);
        at(0xdec86u); gp[eax] = gp[edi];
        at(weight_call);
        native_two_bone_solve::push_word(state,weight_call,weight_return);
        invoke();
        provider_returned = true;

        auto &xmm = state.xmm;
        xmm[1] = scalar(weight_return,gp[ebx]+0x2e4u);
        xmm[1] = ordered_mul_ss(xmm[1],scalar(0xdec95u,gp[esi]+0x78u));
        xmm[5] = scalar(0xdec9au,0x46a0d0u);
        xmm[6] = scalar(0xdeca2u,0x46a0d0u);
        gp[esi] = read(0xdecaau,gp[esp]+0x14u);
        at(0xdecaeu); xmm[5] = ordered_difference_ss(xmm[5],xmm[1]);
        at(0xdecb2u); xmm[5] = ordered_mul_ss(xmm[5],xmm[0]);
        at(0xdecb6u);
        return continuation;
    }
};

template<class Invoke>
std::uint32_t run(WorldState &state, Invoke invoke) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_DEAE0_EFFECT_WEIGHT");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15)
        return 0;
    Frame frame(state);
    if (!frame.quiet())
        return 0;
    try {
        return frame.run(invoke);
    } catch (Resume next) {
        return next.pc;
    }
}
} // namespace halo2::native_deae0_effect_weight
