#pragma once

#include "gameplay/weapons/native_tu15_projectile_abi.hpp"
#include "gameplay/weapons/native_tu15_weapon_reload.hpp"

#include <cstdlib>

namespace halo2::native_e82a0_orientation_tail {
using namespace native_tu15_weapon_reload;

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
class Orientation {
    WorldState &state;
    native_raw_x87_detail::Scope<WorldState> x87;

    void at(std::uint32_t pc) {
        const auto *cursor = state.immutable_cursor.cursor;
        if (cursor && !(cursor->first_trace && *cursor->first_trace) && !(cursor->second_trace && *cursor->second_trace)) {
            *cursor->position = pc;
        } else if (state.services.instruction) {
            x87.io([&] { state.instruction_literal(pc); });
        }
    }

    std::uint32_t stack(unsigned offset) const { return state.gp[esp] + offset; }

    std::uint32_t word(std::uint32_t pc, unsigned offset) {
        at(pc);
        const auto address = stack(offset);
        std::uint32_t bits;
        if (!native_raw_x87_detail::direct_read(state.memory,address,std::as_writable_bytes(std::span(&bits,1))))
            x87.io([&] { bits = r(state.memory,address,4); });
        return bits;
    }

    void store(std::uint32_t pc, unsigned offset, std::uint32_t bits) {
        at(pc);
        x87.io([&] { w(state.memory,state.observe,pc,stack(offset),4,bits); });
    }

    __m128 scalar(std::uint32_t pc, unsigned offset) {
        return _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(word(pc,offset))));
    }

    void load(std::uint32_t pc, unsigned offset) {
        const auto bits = word(pc,offset);
        asm volatile("flds %0" :: "m"(bits) : "st");
    }

    void multiply(std::uint32_t pc, unsigned offset) {
        const auto bits = word(pc,offset);
        asm volatile("fmuls %0" :: "m"(bits) : "st");
    }

    void add_pop(std::uint32_t pc) {
        at(pc);
        asm volatile("faddp %%st(0),%%st(1)" ::: "st", "st(1)");
    }

    void spill_angle(std::uint32_t pc, unsigned offset) {
        at(pc);
        native_projectile_abi::spill_single(x87,state,pc,state.gp[esi]+offset,true);
    }

public:
    explicit Orientation(WorldState &s) : state(s), x87(s) {}

    void publish_angles() {
        using native_tu15_leaves::ordered_difference_ss;
        using native_tu15_leaves::ordered_mul_ss;
        auto &g = state.gp;
        auto &v = state.xmm;
        g[edx] = word(0xe87feu,0x18u);
        g[ecx] = word(0xe8802u,0x14u);
        g[eax] = word(0xe8806u,0x10u);
        v[3] = scalar(0xe880au,0x60u);
        v[0] = scalar(0xe8810u,0x78u);
        v[4] = scalar(0xe8816u,0x74u);
        v[1] = scalar(0xe881cu,0x5cu);
        v[6] = scalar(0xe8822u,0x70u);

        store(0xe8828u,0x24u,g[edx]);
        load(0xe882cu,0x24u);
        multiply(0xe8830u,0x60u);
        store(0xe8834u,0x20u,g[ecx]);
        load(0xe8838u,0x20u);
        store(0xe883cu,0x1cu,g[eax]);
        multiply(0xe8840u,0x5cu);
        at(0xe8844u); v[2] = v[3];
        at(0xe8847u); v[5] = v[0];
        at(0xe884au); v[5] = ordered_mul_ss(v[5],v[1]);
        add_pop(0xe884eu);
        at(0xe8850u); v[2] = ordered_mul_ss(v[2],v[4]);
        load(0xe8854u,0x1cu);
        at(0xe8858u); v[3] = ordered_mul_ss(v[3],v[6]);
        multiply(0xe885cu,0x58u);
        at(0xe8860u); v[2] = ordered_difference_ss(v[2],v[5]);
        v[5] = scalar(0xe8864u,0x58u);
        at(0xe886au); v[0] = ordered_mul_ss(v[0],v[5]);
        add_pop(0xe886eu);
        at(0xe8870u); v[0] = ordered_difference_ss(v[0],v[3]);
        load(0xe8874u,0x24u);
        v[3] = scalar(0xe8878u,0x24u);
        multiply(0xe887eu,0x78u);
        at(0xe8882u); v[1] = ordered_mul_ss(v[1],v[6]);
        load(0xe8886u,0x20u);
        at(0xe888au); v[4] = ordered_mul_ss(v[4],v[5]);
        multiply(0xe888eu,0x74u);
        at(0xe8892u); v[1] = ordered_difference_ss(v[1],v[4]);
        at(0xe8896u); v[3] = ordered_mul_ss(v[3],v[1]);
        v[1] = scalar(0xe889au,0x20u);
        add_pop(0xe88a0u);
        at(0xe88a2u); v[1] = ordered_mul_ss(v[1],v[0]);
        load(0xe88a6u,0x1cu);
        v[0] = scalar(0xe88aau,0x1cu);
        multiply(0xe88b0u,0x70u);
        at(0xe88b4u); v[3] = native_world_leaves_detail::ordered_add_ss(v[3],v[1]);
        at(0xe88b8u); v[0] = ordered_mul_ss(v[0],v[2]);
        at(0xe88bcu); v[3] = native_world_leaves_detail::ordered_add_ss(v[3],v[0]);
        add_pop(0xe88c0u);
        store(0xe88c2u,0x14u,std::uint32_t(_mm_cvtsi128_si32(_mm_castps_si128(v[3]))));

        // The first angle consumes copies of the terms needed by the second.
        load(0xe88c8u,0x14u);
        at(0xe88ccu);
        asm volatile("fld %%st(2)" ::: "st");
        at(0xe88ceu);
        asm volatile("fpatan" ::: "st", "st(1)");
        spill_angle(0xe88d0u,0u);
        load(0xe88d2u,0x14u);
        multiply(0xe88d6u,0x14u);
        at(0xe88dau);
        asm volatile("fld %%st(2)" ::: "st");
        at(0xe88dcu);
        asm volatile("fmul %%st(3),%%st(0)" ::: "st");
        add_pop(0xe88deu);
        at(0xe88e0u);
        asm volatile("fsqrt" ::: "st");
        at(0xe88e2u);
        asm volatile("fstp %%st(2)" ::: "st", "st(1)", "st(2)");
        at(0xe88e4u);
        asm volatile("fxch %%st(1)" ::: "st", "st(1)");
        at(0xe88e6u);
        asm volatile("fpatan" ::: "st", "st(1)");
        spill_angle(0xe88e8u,4u);
    }
};
#endif

inline bool run(WorldState &state) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_E82A0_ORIENTATION_TAIL");
        return value && *value && *value != '0';
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15 || state.fp.count > 4 ||
        !native_raw_x87_detail::supported(state))
        return false;

    Orientation(state).publish_angles();
    Frame frame{state};
    frame.pop(0xe88ebu,edi);
    frame.pop(0xe88ecu,esi);
    frame.pop(0xe88edu,ebp);
    frame.pop(0xe88eeu,ebx);
    frame.at(0xe88efu);
    frame.gp[esp] = frame.flags.plus(frame.gp[esp],0xc8u,4);
    frame.finish(0xe88f5u,12u);
    return true;
#else
    (void)state;
    return false;
#endif
}
} // namespace halo2::native_e82a0_orientation_tail
