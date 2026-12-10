#pragma once

#include "physics/vehicles/physics_vehicle_runtime_internal.hpp"

#include <bit>

namespace halo2::native_vehicle_velocity_bc200_detail {
using namespace physics_vehicle_runtime_detail;

enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
inline constexpr std::uint32_t no_datum = 0xffffffffu;
inline constexpr std::uint32_t object_pool = 0x4ecbd0u;
inline constexpr std::uint32_t component_pool = 0x52be5cu;
inline constexpr std::uint32_t default_vector = 0x474d04u;

// Register, stack, flag, and cursor state belong to the caller. The motion
// unit publishes canonical sites, including when the world's services remap
// them to TU1.5. Keep that ABI through every observed access and early exit.
struct Frame {
    VehicleState &state;
    std::array<std::uint32_t, 8> &gp = state.gp;

    void at(std::uint32_t site) { state.instruction_literal(site); }
    std::uint32_t word(std::uint32_t site, std::uint32_t address, unsigned width = 4) {
        at(site);
        return r(state.memory, address, width);
    }
    void store(std::uint32_t site, std::uint32_t address, std::uint32_t value) {
        at(site);
        w(state.memory, state.observe, site, address, 4, value);
    }
    void push(std::uint32_t site, std::uint32_t value) {
        at(site);
        state.push(site, value);
    }
    void restore(std::uint32_t site, Register reg) {
        at(site);
        gp[reg] = state.pop();
    }
    void finish(std::uint32_t site, unsigned argument_bytes) {
        at(site);
        state.pop();
        gp[esp] += argument_bytes;
    }
    void test(std::uint32_t site, std::uint32_t value, unsigned width = 4) {
        at(site);
        state.flags.logic(value, width);
    }
    void compare(std::uint32_t site, std::uint32_t value, std::uint32_t other) {
        at(site);
        state.flags.minus(value, other, 4);
    }
    void set_low(std::uint32_t &reg, std::uint32_t value, std::uint32_t mask = 0xffu) {
        reg = (reg & ~mask) | (value & mask);
    }
    template <class Signed, class Unsigned>
    std::uint32_t extend(std::uint32_t value) {
        return static_cast<std::uint32_t>(std::bit_cast<Signed>(static_cast<Unsigned>(value)));
    }

    // Follow object parents to the body whose velocities are inherited.
    void find_root() {
        push(0xbb0c0u, gp[ebx]);
        push(0xbb0c1u, gp[esi]);
        at(0xbb0c2u);
        gp[edx] = state.flags.logic(no_datum, 4);
        compare(0xbb0c5u, gp[eax], no_datum);
        push(0xbb0c8u, gp[edi]);
        gp[edi] = word(0xbb0c9u, object_pool);
        at(0xbb0cfu);
        if (!state.flags.zf) {
            gp[esi] = word(0xbb0d1u, gp[edi] + 0x44u);
            do {
                at(0xbb0d4u);
                gp[edx] = gp[eax];
                at(0xbb0d6u);
                gp[eax] = state.flags.logic(gp[eax] & 0xffffu, 4);
                at(0xbb0dbu);
                gp[eax] *= 3u;
                gp[eax] = word(0xbb0deu, gp[esi] + gp[eax] * 4u + 8u);
                gp[eax] = word(0xbb0e2u, gp[eax] + 0x14u);
                compare(0xbb0e5u, gp[eax], no_datum);
                at(0xbb0e8u);
            } while (!state.flags.zf);
        }
        gp[eax] = word(0xbb0eau, gp[edi] + 0x44u);
        at(0xbb0edu);
        gp[edx] = state.flags.logic(gp[edx] & 0xffffu, 4);
        at(0xbb0f3u);
        gp[edx] *= 3u;
        gp[edx] = word(0xbb0f6u, gp[eax] + gp[edx] * 4u + 8u);
    }

    bool select_component_body() {
        gp[eax] = word(0xbb0fau, gp[edx] + 0xb4u);
        compare(0xbb100u, gp[eax], no_datum);
        at(0xbb103u);
        if (state.flags.zf) return false;

        at(0xbb109u);
        gp[eax] = state.flags.logic(gp[eax] & 0xffffu, 4);
        at(0xbb10eu);
        gp[esi] = gp[eax] * 5u;
        gp[eax] = word(0xbb111u, component_pool);
        gp[ebx] = word(0xbb116u, gp[eax] + 0x44u);
        at(0xbb119u);
        gp[esi] = state.flags.shift(gp[esi], 5u, 4);
        set_low(gp[eax], word(0xbb11cu, gp[esi] + gp[ebx] + 0x18u, 1));
        at(0xbb120u);
        gp[esi] = state.flags.plus(gp[esi], gp[ebx], 4);

        test(0xbb122u, gp[eax] & 0xffu, 1);
        at(0xbb124u);
        bool valid_slot = state.flags.sf == state.flags.of;
        if (valid_slot) {
            gp[ebx] = word(0xbb126u, gp[esi] + 0x74u);
            at(0xbb129u);
            gp[edi] = extend<std::int8_t, std::uint8_t>(gp[eax]);
            compare(0xbb12cu, gp[edi], gp[ebx]);
            at(0xbb12eu);
            valid_slot = state.flags.sf != state.flags.of;
        }
        if (valid_slot) {
            at(0xbb130u);
            set_low(gp[eax], extend<std::int8_t, std::uint8_t>(gp[eax]), 0xffffu);
            at(0xbb134u);
        } else {
            at(0xbb136u);
            gp[eax] = state.flags.logic(no_datum, 4);
        }
        at(0xbb139u);
        gp[edi] = extend<std::int16_t, std::uint16_t>(gp[eax]);
        compare(0xbb13cu, gp[edi], no_datum);
        at(0xbb13fu);
        return !state.flags.zf;
    }

    // The two component-body readers differ only in the velocity field and
    // their observation sites. XYZ stores retain the original bit patterns.
    void sample_channel(bool angular) {
        const auto base = angular ? 0x1d44c0u : 0x1d43c0u;
        const auto field = angular ? 0x50u : 0x40u;
        gp[edx] = word(base, gp[edx] + 0x70u);
        at(base + 3u);
        gp[eax] *= 3u;
        at(base + 6u);
        gp[eax] = state.flags.shift(gp[eax], 5u, 4);
        gp[eax] = word(base + 9u, gp[edx] + gp[eax] + 0x40u);
        set_low(gp[edx], word(base + 0xdu, gp[eax] + 0x40u, 1));
        test(base + 0x10u, gp[edx] & 0xffu, 1);
        at(base + 0x12u);
        if (state.flags.zf) {
            gp[eax] = word(base + 0x14u, gp[eax] + 0x3cu);
            state.xmm[0] = _mm_set_ss(f(word(base + 0x17u, gp[eax] + field + 8u)));
            state.xmm[1] = _mm_set_ss(f(word(base + 0x1cu, gp[eax] + field + 4u)));
            at(base + 0x21u);
            gp[eax] = state.flags.plus(gp[eax], field, 4);
            gp[eax] = word(base + 0x24u, gp[eax]);
            store(base + 0x26u, gp[ecx], gp[eax]);
            store(base + 0x28u, gp[ecx] + 4u, u(_mm_cvtss_f32(state.xmm[1])));
            store(base + 0x2du, gp[ecx] + 8u, u(_mm_cvtss_f32(state.xmm[0])));
            finish(base + 0x32u, 0u);
            return;
        }
        gp[edx] = word(base + 0x33u, default_vector);
        gp[eax] = word(base + 0x39u, gp[edx]);
        store(base + 0x3bu, gp[ecx], gp[eax]);
        gp[eax] = word(base + 0x3du, gp[edx] + 4u);
        store(base + 0x40u, gp[ecx] + 4u, gp[eax]);
        gp[edx] = word(base + 0x43u, gp[edx] + 8u);
        store(base + 0x46u, gp[ecx] + 8u, gp[edx]);
        finish(base + 0x49u, 0u);
    }

    void restore_caller(std::uint32_t first) {
        restore(first, edi);
        restore(first + 1u, esi);
        restore(first + 2u, ebx);
        finish(first + 3u, 4u);
    }

    void copy_component_velocities() {
        set_low(gp[ebx], word(0xbb141u, gp[edx] + 0xc1u, 1));
        at(0xbb147u);
        set_low(gp[ebx], state.flags.logic(gp[ebx] & 1u, 1));
        test(0xbb14au, gp[ecx]);
        push(0xbb14cu, gp[ebp]);
        gp[ebp] = word(0xbb14du, default_vector);
        at(0xbb153u);
        if (!state.flags.zf) {
            test(0xbb155u, gp[ebx] & 0xffu, 1);
            at(0xbb157u);
            if (!state.flags.zf) {
                at(0xbb159u);
                gp[edx] = gp[ebp];
                gp[eax] = word(0xbb15bu, gp[edx]);
                store(0xbb15du, gp[ecx], gp[eax]);
                gp[eax] = word(0xbb15fu, gp[edx] + 4u);
                store(0xbb162u, gp[ecx] + 4u, gp[eax]);
                gp[edx] = word(0xbb165u, gp[edx] + 8u);
                store(0xbb168u, gp[ecx] + 8u, gp[edx]);
                at(0xbb16bu);
            } else {
                at(0xbb16du);
                gp[eax] = gp[edi];
                at(0xbb16fu);
                gp[edx] = gp[esi];
                push(0xbb171u, 0xbc2b6u);
                sample_channel(false);
            }
        }

        gp[ecx] = word(0xbb176u, gp[esp] + 0x14u);
        test(0xbb17au, gp[ecx]);
        at(0xbb17cu);
        if (!state.flags.zf) {
            test(0xbb17eu, gp[ebx] & 0xffu, 1);
            at(0xbb180u);
            if (state.flags.zf) {
                at(0xbb19au);
                gp[eax] = gp[edi];
                at(0xbb19cu);
                gp[edx] = gp[esi];
                push(0xbb19eu, 0xbc2e3u);
                sample_channel(true);
                restore(0xbb1a3u, ebp);
                restore_caller(0xbb1a4u);
                return;
            }
            gp[eax] = word(0xbb182u, gp[ebp]);
            store(0xbb185u, gp[ecx], gp[eax]);
            gp[edx] = word(0xbb187u, gp[ebp] + 4u);
            store(0xbb18au, gp[ecx] + 4u, gp[edx]);
            gp[eax] = word(0xbb18du, gp[ebp] + 8u);
            store(0xbb190u, gp[ecx] + 8u, gp[eax]);
        }
        restore(0xbb193u, ebp);
        restore_caller(0xbb194u);
    }

    void copy_object_velocities() {
        test(0xbb1aau, gp[ecx]);
        at(0xbb1acu);
        if (!state.flags.zf) {
            at(0xbb1aeu);
            gp[eax] = gp[edx] + 0x88u;
            gp[esi] = word(0xbb1b4u, gp[eax]);
            store(0xbb1b6u, gp[ecx], gp[esi]);
            gp[esi] = word(0xbb1b8u, gp[eax] + 4u);
            store(0xbb1bbu, gp[ecx] + 4u, gp[esi]);
            gp[eax] = word(0xbb1beu, gp[eax] + 8u);
            store(0xbb1c1u, gp[ecx] + 8u, gp[eax]);
        }
        gp[eax] = word(0xbb1c4u, gp[esp] + 0x10u);
        test(0xbb1c8u, gp[eax]);
        at(0xbb1cau);
        if (state.flags.zf) {
            restore_caller(0xbb194u);
            return;
        }
        at(0xbb1ccu);
        gp[edx] = state.flags.plus(gp[edx], 0x94u, 4);
        gp[ecx] = word(0xbb1d2u, gp[edx]);
        store(0xbb1d4u, gp[eax], gp[ecx]);
        gp[ecx] = word(0xbb1d6u, gp[edx] + 4u);
        restore(0xbb1d9u, edi);
        store(0xbb1dau, gp[eax] + 4u, gp[ecx]);
        gp[edx] = word(0xbb1ddu, gp[edx] + 8u);
        restore(0xbb1e0u, esi);
        store(0xbb1e1u, gp[eax] + 8u, gp[edx]);
        restore(0xbb1e4u, ebx);
        finish(0xbb1e5u, 4u);
    }
};

inline void inherited_velocities(VehicleState &state) {
    Frame frame{state};
    frame.find_root();
    if (frame.select_component_body()) frame.copy_component_velocities();
    else frame.copy_object_velocities();
}

inline void component_velocity(VehicleState &state, bool angular) {
    Frame{state}.sample_channel(angular);
}
} // namespace halo2::native_vehicle_velocity_bc200_detail
