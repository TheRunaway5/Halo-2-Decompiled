#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_unit_effect_frame_setup {
using physics_world_runtime_detail::WorldState;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ebp;
using native_world_leaves_detail::ebx;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edi;
using native_world_leaves_detail::edx;
using native_world_leaves_detail::esi;
using native_world_leaves_detail::esp;

constexpr std::uint32_t entry = 0xdeae0u;
constexpr std::uint32_t origin_call = 0xdeb8bu;
constexpr std::uint32_t origin_return = 0xdeb90u;

template<unsigned Count>
inline std::uint32_t shift_left(WorldState &state, std::uint32_t value) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    // Use the original immediate encoding for the flags exposed at a memory boundary.
    const auto context = state.flags.bits();
    auto flags = ((context&0xd5u)<<8u)|((context>>11u)&1u);
    unsigned overflow{};
    asm volatile("addb $127,%%al;sahf;shll %3,%2;seto %%cl;lahf;movzbl %%ah,%%eax"
        :"+&a"(flags),"=c"(overflow),"+&r"(value):"i"(Count):"cc");
    state.flags.load((flags&0xd5u)|((overflow&1u)<<11u));
    return value;
#else
    return state.flags.shift(value,Count,4);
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
        const auto value = physics_step_detail::r(state.memory,address,width);
        provider_returned = true;
        return value;
    }

    std::uint32_t signed_halfword(std::uint32_t pc, std::uint32_t address) {
        const auto bits = std::uint16_t(read(pc,address,2));
        return std::uint32_t(std::bit_cast<std::int16_t>(bits));
    }

    void store(std::uint32_t pc, std::uint32_t offset, std::uint32_t value, unsigned width = 4) {
        at(pc);
        physics_step_detail::w(state.memory,state.observe,pc,gp[esp]+offset,width,value);
        provider_returned = true;
    }

    void push(std::uint32_t pc, std::uint32_t value) {
        at(pc);
        native_two_bone_solve::push_word(state,pc,value);
        provider_returned = true;
    }

public:
    explicit Frame(WorldState &s) : state(s) {}

    bool quiet() const {
        if (state.active_mmx)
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
        at(entry); gp[esp] = flags.minus(gp[esp],0xfcu,4);
        gp[ecx] = read(0xdeae6u,gp[esp]+0x100u);
        gp[edx] = read(0xdeaedu,0x4ecbd0u);
        gp[edx] = read(0xdeaf3u,gp[edx]+0x44u);
        at(0xdeaf6u); gp[eax] = gp[ecx];
        at(0xdeaf8u); gp[eax] = flags.logic(gp[eax]&0xffffu,4);
        at(0xdeafdu); gp[eax] *= 3u;
        at(0xdeb00u); gp[eax] = shift_left<2>(state,gp[eax]);
        store(0xdeb03u,0x50u,gp[eax]);
        push(0xdeb07u,gp[ebx]);
        gp[ebx] = read(0xdeb08u,gp[edx]+gp[eax]+8u);
        gp[eax] = read(0xdeb0cu,gp[ebx]);
        gp[edx] = read(0xdeb0eu,0x4f0414u);
        at(0xdeb14u); gp[eax] = flags.logic(gp[eax]&0xffffu,4);
        const auto scale = read(0xdeb19u,0x46a0d0u);
        state.xmm[6] = _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(scale)));
        at(0xdeb21u); gp[eax] = shift_left<4>(state,gp[eax]);
        gp[eax] = read(0xdeb24u,gp[eax]+gp[edx]+8u);
        gp[edx] = read(0xdeb28u,0x52be5cu);
        store(0xdeb2eu,8u,gp[eax]);
        gp[eax] = read(0xdeb32u,gp[ebx]+0xb4u);
        push(0xdeb38u,gp[ebp]);
        gp[ebp] = signed_halfword(0xdeb39u,gp[ebx]+0x12au);
        at(0xdeb40u); gp[eax] = flags.logic(gp[eax]&0xffffu,4);
        push(0xdeb45u,gp[esi]);
        push(0xdeb46u,gp[edi]);
        at(0xdeb47u); gp[edi] = gp[eax]*5u;
        gp[eax] = read(0xdeb4au,gp[edx]+0x44u);
        gp[edx] = read(0xdeb4du,gp[ebx]+gp[ebp]+0x7cu);
        at(0xdeb51u); gp[edi] = shift_left<5>(state,gp[edi]);
        at(0xdeb54u); gp[edi] = flags.plus(gp[edi],gp[eax],4);
        gp[eax] = signed_halfword(0xdeb56u,gp[ebx]+0x33eu);
        at(0xdeb5du); gp[eax] = flags.plus(gp[eax],gp[ebx],4);
        at(0xdeb5fu); gp[ebp] = flags.plus(gp[ebp],gp[ebx],4);
        store(0xdeb61u,0x70u,gp[eax]);
        at(0xdeb65u); flags.minus(gp[edx],0xe0000c2u,4);
        at(0xdeb6bu); gp[esi] = gp[esp]+0x74u;
        at(0xdeb6fu); gp[eax] = gp[ecx];
        store(0xdeb71u,0xa8u,gp[edi]);
        store(0xdeb78u,0x38u,flags.zf,1);
        store(0xdeb7du,0x9cu,0u);
        at(0xdeb88u); state.xmm[5] = state.xmm[6];
        push(origin_call,origin_return);
        invoke();
        return origin_return;
    }
};

template<class Invoke>
std::uint32_t run(WorldState &state, Invoke invoke) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_UNIT_EFFECT_FRAME_SETUP");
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
} // namespace halo2::native_unit_effect_frame_setup
