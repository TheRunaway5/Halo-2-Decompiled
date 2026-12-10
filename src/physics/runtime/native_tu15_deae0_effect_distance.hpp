#pragma once

#include "gameplay/weapons/native_tu15_projectile_abi.hpp"
#include <bit>
#include <cstdlib>

namespace halo2::native_deae0_effect_distance {
using physics_world_runtime_detail::WorldState;
using native_raw_x87_detail::Scope;

inline bool reference_requested() {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_DEAE0_EFFECT_DISTANCE");
        return value && *value;
    }();
    return reference;
}

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
template<class ObserveSite>
class Distance {
    WorldState &state;
    ObserveSite &observe_site;
    Scope<WorldState> fp{state};
    const bool reference = reference_requested();

    std::uint32_t local(std::uint32_t offset) const { return state.gp[4]+offset; }

    void at(std::uint32_t site) {
        if (!reference) {
            if (const auto *cursor = state.live_instruction_cursor()) {
                if (WorldState::has_literal_service_sites(*cursor) &&
                    (!state.observe || cursor->observation_only_stores) &&
                    !(cursor->first_trace && *cursor->first_trace) && !(cursor->second_trace && *cursor->second_trace)) {
                    *cursor->position=site;
                    return;
                }
            } else if (!state.services.instruction && !state.observe) {
                return;
            }
        }
        fp.io([&] { observe_site(site); });
    }

    std::uint32_t word(std::uint32_t address) {
        std::uint32_t value;
        fp.io([&] { value=physics_step_detail::r(state.memory,address,4); });
        return value;
    }

    void load_local(std::uint32_t site, std::uint32_t offset) {
        at(site);
        const auto bits=word(local(offset));
        asm volatile("flds %0" :: "m"(bits) : "st");
    }

    void subtract_local(std::uint32_t site, std::uint32_t offset) {
        at(site);
        const auto bits=word(local(offset));
        asm volatile("fsubs %0" :: "m"(bits) : "st");
    }

public:
    Distance(WorldState &s, ObserveSite &observe) : state(s), observe_site(observe) {}

    void run() {
        load_local(0xdf084u,0x2cu);
        subtract_local(0xdf088u,0x54u);
        load_local(0xdf08cu,0x30u);
        subtract_local(0xdf090u,0x58u);
        at(0xdf094u); asm volatile("fld %%st(1)" ::: "st");
        at(0xdf096u); asm volatile("fmulp %%st,%%st(2)" ::: "st", "st(1)", "st(2)");
        at(0xdf098u); asm volatile("fld %%st(0)" ::: "st");
        at(0xdf09au); asm volatile("fmul %%st(1),%%st" ::: "st");
        at(0xdf09cu); asm volatile("faddp %%st,%%st(2)" ::: "st", "st(1)", "st(2)");
        at(0xdf09eu); asm volatile("fxch %%st(1)" ::: "st", "st(1)");
        at(0xdf0a0u); asm volatile("fsqrt" ::: "st");
        at(0xdf0a2u); asm volatile("fstp %%st(1)" ::: "st", "st(1)");

        at(0xdf0a4u);
        native_projectile_abi::spill_single(fp,state,0xdf0a4u,local(0x38u),true);
        at(0xdf0a8u);
        const auto threshold=word(0x46a0e8u);
        asm volatile("flds %0" :: "m"(threshold) : "st");
        at(0xdf0aeu);
        state.xmm[0]=_mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(word(local(0x38u)))));
        load_local(0xdf0b4u,0x38u);
        at(0xdf0b8u);
        unsigned char carry,equal,parity;
        asm volatile("fcomip %%st(1),%%st\n\tsetb %0\n\tsete %1\n\tsetp %2"
                     : "=qm"(carry), "=qm"(equal), "=qm"(parity) :: "cc", "st", "st(1)");
        state.flags.load(unsigned(carry)|(unsigned(equal)<<6u)|(unsigned(parity)<<2u));
        at(0xdf0bau); asm volatile("fstp %%st(0)" ::: "st");
        at(0xdf0bcu);
        if (state.flags.cf || state.flags.zf) {
            at(0xdf0beu);
            state.xmm[0]=_mm_xor_ps(state.xmm[0],state.xmm[0]);
        }

        at(0xdf0c1u);
        const auto output=std::bit_cast<std::uint32_t>(_mm_cvtsi128_si32(_mm_castps_si128(state.xmm[0])));
        fp.io([&] { physics_step_detail::w(state.memory,state.observe,0xdf0c1u,local(0x14u),4,output); });
        at(0xdf0c7u);
        fp.io([&] { physics_step_detail::w(state.memory,state.observe,0xdf0c7u,local(0x13u),1,1u); });
    }
};
#endif

template<class ObserveSite>
bool run(WorldState &state, ObserveSite observe_site) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    if (state.image==SourcePhysicsContactImage::TitleUpdate15 && state.fp.count<=5 && native_raw_x87_detail::supported(state)) {
        Distance{state,observe_site}.run();
        return true;
    }
#endif
    return false;
}
} // namespace halo2::native_deae0_effect_distance
