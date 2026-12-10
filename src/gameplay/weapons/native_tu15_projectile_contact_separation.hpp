#pragma once

#include "gameplay/weapons/native_tu15_projectile_collision_vector.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"

namespace halo2::native_projectile_contact_separation {
using physics_world_runtime_detail::WorldState;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ebp;
using native_world_leaves_detail::ebx;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edi;
using native_world_leaves_detail::esi;
using native_world_leaves_detail::esp;
using native_world_leaves_detail::ordered_add_ss;
using native_tu15_leaves::ordered_difference_ss;
using native_tu15_leaves::ordered_mul_ss;

constexpr std::uint32_t entry = 0xfe197u;
constexpr std::uint32_t separation_call = 0xfe1a6u;
constexpr std::uint32_t separation_return = 0xfe1abu;
constexpr std::uint32_t accept = 0xfe283u;
constexpr std::uint32_t reject = 0xfe4d7u;

inline void shift_contact_flags(WorldState &state) {
    auto &value = state.gp[ecx];
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    // The trace can observe the original immediate SHR's unspecified OF before TEST replaces it.
    const auto context = state.flags.bits();
    auto flags = ((context&0xd5u)<<8u)|((context>>11u)&1u);
    unsigned overflow{};
    asm volatile("addb $127,%%al;sahf;shrl $8,%2;seto %%cl;lahf;movzbl %%ah,%%eax"
        :"+&a"(flags),"=c"(overflow),"+&r"(value)::"cc");
    state.flags.load((flags&0xd5u)|((overflow&1u)<<11u));
#else
    value = state.flags.right(value,8u,4,false);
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

    std::uint32_t read(std::uint32_t pc, std::uint32_t address) {
        at(pc);
        const auto bits = physics_step_detail::r(state.memory,address,4);
        provider_returned = true;
        return bits;
    }

    __m128 scalar(std::uint32_t pc, std::uint32_t address) {
        return _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(read(pc,address))));
    }

    void publish(std::uint32_t pc, std::uint32_t offset, __m128 value) {
        at(pc);
        const auto bits = std::uint32_t(_mm_cvtsi128_si32(_mm_castps_si128(value)));
        physics_step_detail::w(state.memory,state.observe,pc,gp[esp]+offset,4,bits);
        provider_returned = true;
    }

public:
    explicit Frame(WorldState &s) : state(s) {}

    bool quiet() const {
        return !state.active_mmx && (_mm_getcsr() & 0x1f80u) == 0x1f80u &&
            native_projectile_collision_vector::Frame::quiet(state,cursor,position);
    }

    template<class Invoke>
    std::uint32_t run(std::uint32_t start, Invoke &invoke) {
        if (start == entry) {
            gp[eax] = read(entry,gp[esp]+0x12cu);
            at(0xfe19eu);
            native_two_bone_solve::push_word(state,0xfe19eu,gp[eax]);
            provider_returned = true;
            at(0xfe19fu); gp[ebx] = gp[esp]+0xc4u;
            at(separation_call);
            native_two_bone_solve::push_word(state,separation_call,separation_return);
            invoke();
            provider_returned = true;
        }

        auto &xmm = state.xmm;
        auto &flags = state.flags;
        xmm[1] = scalar(separation_return,gp[esp]+0xc4u);
        xmm[1] = ordered_difference_ss(xmm[1],scalar(0xfe1b4u,gp[ebp]+0x68u));
        xmm[2] = scalar(0xfe1b9u,gp[esp]+0xc8u);
        xmm[2] = ordered_difference_ss(xmm[2],scalar(0xfe1c2u,gp[ebp]+0x6cu));
        xmm[3] = scalar(0xfe1c7u,gp[esi]+4u);
        xmm[4] = scalar(0xfe1ccu,gp[esi]+8u);
        gp[ebx] = read(0xfe1d1u,gp[esp]+0x3cu);
        xmm[0] = scalar(0xfe1d5u,gp[esp]+0xc0u);
        xmm[0] = ordered_difference_ss(xmm[0],scalar(0xfe1deu,gp[ebp]+0x64u));
        gp[edi] = read(0xfe1e3u,gp[ebx]+0xbcu);
        at(0xfe1e9u); xmm[3] = ordered_mul_ss(xmm[3],xmm[2]);
        at(0xfe1edu); xmm[4] = ordered_mul_ss(xmm[4],xmm[1]);
        at(0xfe1f1u); xmm[3] = ordered_difference_ss(xmm[3],xmm[4]);
        publish(0xfe1f5u,0x70u,xmm[3]);

        xmm[3] = scalar(0xfe1fbu,gp[esi]+8u);
        at(0xfe200u); xmm[3] = ordered_mul_ss(xmm[3],xmm[0]);
        at(0xfe204u); xmm[4] = xmm[2];
        xmm[4] = ordered_mul_ss(xmm[4],scalar(0xfe207u,gp[esi]));
        at(0xfe20bu); xmm[3] = ordered_difference_ss(xmm[3],xmm[4]);
        xmm[4] = scalar(0xfe20fu,gp[esi]+4u);
        publish(0xfe214u,0x74u,xmm[3]);

        at(0xfe21au); gp[ecx] = gp[edi];
        at(0xfe21cu); xmm[3] = xmm[1];
        xmm[3] = ordered_mul_ss(xmm[3],scalar(0xfe21fu,gp[esi]));
        at(0xfe223u); shift_contact_flags(state);
        at(0xfe226u); flags.logic(gp[ecx]&1u,1);
        at(0xfe229u); xmm[4] = ordered_mul_ss(xmm[4],xmm[0]);
        at(0xfe22du); xmm[3] = ordered_difference_ss(xmm[3],xmm[4]);
        publish(0xfe231u,0x90u,xmm[0]);
        publish(0xfe23au,0x94u,xmm[1]);
        publish(0xfe243u,0x98u,xmm[2]);
        publish(0xfe24cu,0x78u,xmm[3]);
        at(0xfe252u);
        if (!flags.zf)
            return accept;

        xmm[3] = scalar(0xfe254u,gp[esi]+8u);
        at(0xfe259u); xmm[3] = ordered_mul_ss(xmm[3],xmm[2]);
        xmm[2] = scalar(0xfe25du,gp[esi]+4u);
        at(0xfe262u); xmm[2] = ordered_mul_ss(xmm[2],xmm[1]);
        xmm[1] = scalar(0xfe266u,gp[esi]);
        at(0xfe26au); xmm[3] = ordered_add_ss(xmm[3],xmm[2]);
        at(0xfe26eu); xmm[1] = ordered_mul_ss(xmm[1],xmm[0]);
        at(0xfe272u); xmm[3] = ordered_add_ss(xmm[3],xmm[1]);
        flags.scalar_compare(xmm[3],scalar(0xfe276u,0x46a0e8u),false);
        at(0xfe27du);
        return flags.cf || flags.zf ? reject : accept;
    }
};

template<class Invoke>
std::uint32_t run(WorldState &state, std::uint32_t start, Invoke invoke) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_PROJECTILE_CONTACT_SEPARATION");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15)
        return 0;
    Frame frame(state);
    if (!frame.quiet())
        return 0;
    try {
        return frame.run(start,invoke);
    } catch (Resume next) {
        return next.pc;
    }
}
} // namespace halo2::native_projectile_contact_separation
