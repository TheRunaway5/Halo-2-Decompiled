#pragma once

#include "gameplay/weapons/native_tu15_projectile_collision_vector.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"

namespace halo2::native_projectile_contact_fraction {
using physics_world_runtime_detail::WorldState;
using native_tu15_leaves::ordered_difference_ss;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ebp;
using native_world_leaves_detail::ebx;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::esp;
using native_world_leaves_detail::ordered_add_ss;

constexpr std::uint32_t entry = 0xfe726u;
constexpr std::uint32_t state_call = 0xfe7b4u;
constexpr std::uint32_t state_return = 0xfe7b9u;
constexpr std::uint32_t unit_fraction = 0xfe7d1u;
constexpr std::uint32_t zero_fraction = 0xfe7bbu;
constexpr std::uint32_t apply_fraction = 0xfe7d9u;

inline __m128 divide(__m128 left, __m128 right) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    asm volatile("divss %1,%0" : "+x"(left) : "x"(right));
    return left;
#else
    return _mm_div_ss(left,right);
#endif
}

struct Resume { std::uint32_t pc; };

class Frame {
    WorldState &state;
    decltype(WorldState::gp) &gp = state.gp;
    decltype(WorldState::flags) &flags = state.flags;
    decltype(WorldState::xmm) &x = state.xmm;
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
        const auto value = physics_step_detail::r(state.memory,address);
        provider_returned = true;
        return value;
    }

    __m128 scalar(std::uint32_t pc, std::uint32_t address) {
        return _mm_set_ss(physics_step_detail::f(read(pc,address)));
    }

    void publish(std::uint32_t pc, std::uint32_t address, __m128 value) {
        at(pc);
        physics_step_detail::w(state.memory,state.observe,pc,address,4,
            std::uint32_t(_mm_cvtsi128_si32(_mm_castps_si128(value))));
        provider_returned = true;
    }

    void test_zero(std::uint32_t compare, std::uint32_t lahf, std::uint32_t test) {
        at(compare); flags.scalar_compare(x[0],x[3],true);
        at(lahf); state.set(eax,flags.bits()|2u,1,8);
        at(test); flags.logic(state.reg(eax,1,8)&0x44u,1);
    }

public:
    explicit Frame(WorldState &s) : state(s) {}

    bool quiet() const {
        return (_mm_getcsr() & 0x1f80u) == 0x1f80u &&
            native_projectile_collision_vector::Frame::quiet(state,cursor,position);
    }

    template<class Invoke>
    std::uint32_t run(Invoke &invoke) {
        x[2] = scalar(entry,gp[esp]+0x20u);
        x[1] = scalar(0xfe72cu,gp[esp]+0x18u);
        at(0xfe732u); x[0] = ordered_mul_ss(x[0],x[2]);
        at(0xfe736u); x[1] = ordered_difference_ss(x[1],x[0]);
        x[0] = ordered_mul_ss(x[0],scalar(0xfe73au,0x46a0ccu));
        publish(0xfe742u,gp[esp]+0x18u,x[1]);
        x[1] = scalar(0xfe748u,gp[esp]+0x50u);
        at(0xfe74eu); x[1] = ordered_difference_ss(x[1],x[0]);
        x[0] = scalar(0xfe752u,gp[ebx]+0xe0u);
        test_zero(0xfe75au,0xfe75du,0xfe75eu);
        at(0xfe761u); x[4] = x[1];
        at(0xfe764u);
        if (!flags.pf)
            return unit_fraction;

        x[0] = scalar(0xfe766u,gp[esp]+0x80u);
        x[5] = scalar(0xfe76fu,gp[ebp]+0x168u);
        at(0xfe777u); x[1] = x[0];
        at(0xfe77au); x[1] = ordered_mul_ss(x[1],x[2]);
        at(0xfe77eu); x[5] = ordered_add_ss(x[5],x[1]);
        const auto limit = scalar(0xfe782u,gp[ebx]+0xe0u);
        flags.scalar_compare(x[5],limit,false);
        at(0xfe789u);
        if (flags.cf || flags.zf)
            return unit_fraction;

        test_zero(0xfe78bu,0xfe78eu,0xfe78fu);
        at(0xfe792u);
        if (!flags.pf)
            return zero_fraction;

        x[0] = scalar(0xfe794u,gp[ebx]+0xe0u);
        x[0] = ordered_difference_ss(x[0],scalar(0xfe79cu,gp[ebp]+0x168u));
        gp[eax] = read(0xfe7a4u,gp[esp]+0x12cu);
        at(0xfe7abu); gp[ecx] = 1u;
        at(0xfe7b0u); x[0] = divide(x[0],x[1]);
        at(state_call);
        native_two_bone_solve::push_word(state,state_call,state_return);
        invoke();
        provider_returned = true;
        at(state_return);
        return apply_fraction;
    }
};

template<class Invoke>
std::uint32_t run(WorldState &state, Invoke invoke) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_PROJECTILE_CONTACT_FRACTION");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15 || state.active_mmx)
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
} // namespace halo2::native_projectile_contact_fraction
