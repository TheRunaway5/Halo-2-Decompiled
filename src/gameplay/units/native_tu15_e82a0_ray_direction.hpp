#pragma once

#include "gameplay/weapons/native_tu15_weapon_reload.hpp"
#include "physics/runtime/native_tu15_raw_x87_scope.hpp"

#include <cstdlib>

namespace halo2::native_e82a0_ray_direction {
using namespace native_tu15_weapon_reload;

enum class Continuation { original, vector, complete };

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
class VectorDifference {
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

    std::uint32_t word(std::uint32_t pc, std::uint32_t address) {
        at(pc);
        std::uint32_t bits;
        if (!native_raw_x87_detail::direct_read(state.memory, address, std::as_writable_bytes(std::span(&bits, 1))))
            x87.io([&] { bits = r(state.memory, address, 4); });
        return bits;
    }

    void store(std::uint32_t pc, unsigned offset, std::uint32_t bits) {
        at(pc);
        x87.io([&] { w(state.memory, state.observe, pc, stack(offset), 4, bits); });
    }

    std::uint32_t stack(unsigned offset) const { return state.gp[esp] + offset; }

    void load(std::uint32_t pc, std::uint32_t address) {
        const auto bits = word(pc,address);
        asm volatile("flds %0" :: "m"(bits) : "st");
    }

    void subtract(std::uint32_t pc, unsigned offset) {
        const auto bits = word(pc, stack(offset));
        asm volatile("fsubs %0" :: "m"(bits) : "st");
    }

    void multiply(std::uint32_t pc, unsigned offset) {
        const auto bits = word(pc, stack(offset));
        asm volatile("fmuls %0" :: "m"(bits) : "st");
    }

    void add_pop(std::uint32_t pc) {
        at(pc);
        asm volatile("faddp %%st(0),%%st(1)" ::: "st", "st(1)");
    }

    void spill(std::uint32_t pc, unsigned offset, bool pop) {
        at(pc);
        const auto pending = x87.stage_single(pop);
        const auto address = stack(offset);
        if (!state.observe) {
            x87.io([&] { w(state.memory, state.observe, pc, address, 4, pending.bits); });
            x87.commit(pending);
            return;
        }

        const auto bytes = std::as_bytes(std::span(&pending.bits, 1));
        SourcePhysicsContactRecordStore event{pc,address,{},{}};
        event.before.resize(bytes.size());
        event.written.assign(bytes.begin(),bytes.end());
        x87.io([&] {
            state.memory.read(address,event.before);
            state.memory.write(address,event.written);
        });
        x87.commit(pending);
        x87.io([&] { state.observe(event); });
    }

public:
    explicit VectorDifference(WorldState &s) : state(s), x87(s) {}

    void form_and_compare() {
        const auto &g = state.gp;
        store(0xe86e9u, 0x1cu, g[ecx]);
        load(0xe86edu, stack(0x1cu));
        subtract(0xe86f1u, 0x28u);
        store(0xe86f5u, 0x20u, g[eax]);
        spill(0xe86f9u, 0x10u, true);
        load(0xe86fdu, stack(0x20u));
        subtract(0xe8701u, 0x2cu);
        spill(0xe8705u, 0x14u, true);
        load(0xe8709u, stack(0x24u));
        subtract(0xe870du, 0x30u);
        spill(0xe8711u, 0x18u, false);

        // The third component is still extended when multiplied by its own spill.
        multiply(0xe8715u, 0x18u);
        load(0xe8719u, stack(0x14u));
        multiply(0xe871du, 0x14u);
        add_pop(0xe8721u);
        load(0xe8723u, stack(0x10u));
        multiply(0xe8727u, 0x10u);
        add_pop(0xe872bu);
        at(0xe872du);
        asm volatile("fsqrt" ::: "st");
        spill(0xe872fu, 0x40u, false);
        at(0xe8733u);
        asm volatile("fabs" ::: "st");
        load(0xe8735u, 0x46a0ecu);
        at(0xe873bu);
        unsigned char carry, zero, parity;
        asm volatile("fcomip %%st(1),%%st;setb %0;setz %1;setp %2"
                     : "=qm"(carry), "=qm"(zero), "=qm"(parity) :: "cc", "st");
        state.flags.load(unsigned(carry) | (unsigned(parity) << 2u) | (unsigned(zero) << 6u));
        at(0xe873du);
        asm volatile("fstp %%st(0)" ::: "st");
    }
};
#endif

inline Continuation run(WorldState &state) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_E82A0_RAY_DIRECTION");
        return value && *value && *value != '0';
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15 || state.active_mmx ||
        state.fp.count > 6 || !native_raw_x87_detail::supported(state))
        return Continuation::original;

    Frame frame{state};
    const auto &stack = frame.gp[esp];
    auto &xmm = state.xmm;
    const auto scalar = [&](std::uint32_t pc, std::uint32_t address) {
        return _mm_set_ss(f(frame.read(pc,address)));
    };
    xmm[0] = scalar(0xe86b3u, stack + 0x3cu);
    xmm[1] = scalar(0xe86b9u, stack + 0x30u);
    frame.at(0xe86bfu);
    frame.flags.scalar_compare(xmm[0],xmm[1],false);
    frame.store(0xe86c2u, stack + 0x24u, 4, frame.gp[edx]);
    frame.at(0xe86c6u);
    if (frame.flags.cf || frame.flags.zf) {
        frame.at(0xe86c8u);
        xmm[0] = native_world_leaves_detail::ordered_add_ss(xmm[0],xmm[3]);
        frame.at(0xe86ccu);
        frame.flags.scalar_compare(xmm[1],xmm[0],false);
        frame.at(0xe86cfu);
        if (frame.flags.cf || frame.flags.zf) {
            frame.store(0xe86e3u, stack + 0x24u, 4, u(_mm_cvtss_f32(xmm[1])));
        } else {
            xmm[0] = scalar(0xe86d1u, stack + 0x24u);
            frame.at(0xe86d7u);
            xmm[0] = native_world_leaves_detail::ordered_add_ss(xmm[0],xmm[3]);
            frame.store(0xe86dbu, stack + 0x24u, 4, u(_mm_cvtss_f32(xmm[0])));
            frame.at(0xe86e1u);
        }
    }

    if (state.fp.count > 6 || !native_raw_x87_detail::supported(state))
        return Continuation::vector;
    VectorDifference(state).form_and_compare();
    frame.at(0xe873fu);
    if (!frame.flags.cf && !frame.flags.zf) {
        frame.at(0xe8784u);
        xmm[0] = xmm[5];
        return Continuation::complete;
    }

    xmm[0] = scalar(0xe8741u, stack + 0x40u);
    xmm[1] = scalar(0xe8747u, 0x46a0d0u);
    frame.at(0xe874fu);
    asm volatile("divss %1,%0" : "+x"(xmm[1]) : "x"(xmm[0]));
    frame.at(0xe8753u);
    xmm[3] = xmm[1];
    xmm[3] = native_tu15_leaves::ordered_mul_ss(xmm[3],scalar(0xe8756u, stack + 0x10u));
    frame.store(0xe875cu, stack + 0x10u, 4, u(_mm_cvtss_f32(xmm[3])));
    xmm[3] = scalar(0xe8762u, stack + 0x14u);
    frame.at(0xe8768u);
    xmm[3] = native_tu15_leaves::ordered_mul_ss(xmm[3],xmm[1]);
    frame.store(0xe876cu, stack + 0x14u, 4, u(_mm_cvtss_f32(xmm[3])));
    xmm[3] = scalar(0xe8772u, stack + 0x18u);
    frame.at(0xe8778u);
    xmm[3] = native_tu15_leaves::ordered_mul_ss(xmm[3],xmm[1]);
    frame.store(0xe877cu, stack + 0x18u, 4, u(_mm_cvtss_f32(xmm[3])));
    frame.at(0xe8782u);
    return Continuation::complete;
#else
    (void)state;
    return Continuation::original;
#endif
}
} // namespace halo2::native_e82a0_ray_direction
