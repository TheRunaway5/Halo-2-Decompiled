#pragma once

#include "gameplay/weapons/native_tu15_projectile_abi.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_projectile_spread_angle {

namespace detail {
using physics_world_runtime_detail::WorldState;
using namespace physics_step_detail;
using native_tu15_leaves::ordered_difference_ss;

class Frame {
    WorldState &state;
    decltype(WorldState::gp) &gp = state.gp;
    decltype(WorldState::flags) &flags = state.flags;
    decltype(WorldState::xmm) &xmm = state.xmm;

    std::uint32_t slot(unsigned offset) const { return gp[4] + offset; }
    void at(std::uint32_t pc) { state.instruction_literal(pc); }
    std::uint32_t read_at(std::uint32_t pc, unsigned offset, unsigned width = 4) {
        at(pc);
        return r(state.memory, slot(offset), width);
    }
    void write(std::uint32_t pc, unsigned offset, unsigned width, std::uint32_t value) {
        at(pc);
        w(state.memory, state.observe, pc, slot(offset), width, value);
    }
    static std::uint32_t single(__m128 lane) { return u(_mm_cvtss_f32(lane)); }
    static std::uint32_t signed_half(std::uint32_t bits) {
        return std::uint32_t(std::bit_cast<std::int16_t>(std::uint16_t(bits)));
    }

    __m128 read_lane(std::uint32_t pc, std::uint32_t address) {
        at(pc);
        return _mm_set_ss(f(r(state.memory, address, 4)));
    }

    void write_lane(std::uint32_t pc, std::uint32_t address, __m128 value) {
        at(pc);
        w(state.memory, state.observe, pc, address, 4, single(value));
    }

    void integral_index() {
        at(0x10a687u); flags.logic(state.reg(2, 2, 0), 2);
        at(0x10a68au);
        if (flags.zf) {
            at(0x10a68cu); xmm[0] = _mm_setzero_ps();
            write(0x10a68fu, 0xcu, 4, single(xmm[0]));
            at(0x10a695u);
            return;
        }
        at(0x10a697u); gp[2] = flags.increment(gp[2], 4, true);
        at(0x10a698u); flags.logic(state.reg(2, 1, 0) & 1u, 1);
        write(0x10a69bu, 0xcu, 4, gp[2]);
        at(0x10a69fu);
        if (!flags.zf) {
            at(0x10a6a1u);
            const auto address = slot(0xcu);
            w(state.memory, state.observe, 0x10a6a1u, address, 2,
              flags.right(r(state.memory, address, 2), 1u, 2, true));
            gp[2] = signed_half(read_at(0x10a6a6u, 0xcu, 2));
            at(0x10a6abu); xmm[0] = _mm_cvtsi32_ss(xmm[0], si(gp[2]));
            write(0x10a6afu, 0xcu, 4, single(xmm[0]));
            at(0x10a6b5u);
            return;
        }
        at(0x10a6b7u); gp[2] = flags.logic(0u, 4);
        state.set(2, read_at(0x10a6b9u, 0xcu, 2), 2, 0);
        at(0x10a6beu); state.set(2, flags.right(state.reg(2, 2, 0), 1u, 2, true), 2, 0);
        at(0x10a6c1u); gp[2] = flags.minus(0u, gp[2], 4);
        write(0x10a6c3u, 0xcu, 4, gp[2]);
        at(0x10a6c7u); gp[2] = signed_half(gp[2]);
        at(0x10a6cau); xmm[0] = _mm_cvtsi32_ss(xmm[0], si(gp[2]));
        write(0x10a6ceu, 0xcu, 4, single(xmm[0]));
        at(0x10a6d4u);
    }

    void half_index() {
        at(0x10a6d6u); native_two_bone_solve::push_word(state, 0x10a6d6u, gp[6]);
        at(0x10a6d7u); state.set(6, state.reg(2, 2, 0), 2, 0);
        at(0x10a6dau); state.set(6, flags.right(state.reg(6, 2, 0), 1u, 2, true), 2, 0);
        at(0x10a6ddu); flags.logic(state.reg(2, 1, 0) & 1u, 1);
        at(0x10a6e0u); gp[6] = signed_half(gp[6]);
        at(0x10a6e3u); xmm[0] = _mm_cvtsi32_ss(xmm[0], si(gp[6]));
        at(0x10a6e7u); xmm[0] = ordered_difference_ss(xmm[0], _mm_set_ss(f(r(state.memory, 0x46a0ccu, 4))));
        write(0x10a6efu, 0x10u, 4, single(xmm[0]));
        at(0x10a6f5u); gp[6] = state.pop();
        at(0x10a6f6u);
        if (flags.zf) return;
        at(0x10a6f8u); xmm[1] = _mm_setzero_ps();
        at(0x10a6fbu); xmm[1] = ordered_difference_ss(xmm[1], xmm[0]);
        write(0x10a6ffu, 0xcu, 4, single(xmm[1]));
    }

    void trigonometry() {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        native_raw_x87_detail::Scope<WorldState> scope(state);
        scope.io([&] { at(0x10a705u); });
        scope.require_capacity(1);
        std::uint32_t angle;
        scope.io([&] { angle = r(state.memory, slot(0xcu), 4); });
        asm volatile("flds %0" :: "m"(angle) : "st");
        scope.io([&] {
            gp[2] = signed_half(read_at(0x10a709u, 4u, 2));
            at(0x10a70eu); gp[2] = flags.increment(gp[2], 4, true);
        });
        std::uint32_t interval;
        scope.io([&] { interval = read_at(0x10a70fu, 8u); });
        asm volatile("fmuls %0" :: "m"(interval) : "st");
        scope.io([&] { at(0x10a713u); });
        scope.require_capacity(1);
        asm volatile("fld %%st(0)" ::: "st");
        scope.io([&] { at(0x10a715u); });
        asm volatile("fcos" ::: "st");
        store_angle(scope, 0x10a717u, 0xcu);
        scope.io([&] { at(0x10a71bu); });
        asm volatile("fsin" ::: "st");
        store_angle(scope, 0x10a71du, 8u);
#else
        throw std::runtime_error("Original TU1.5 projectile x87 spread backend unavailable");
#endif
    }

    void store_angle(native_raw_x87_detail::Scope<WorldState> &scope, std::uint32_t pc, unsigned offset) {
        scope.io([&] { at(pc); });
        native_projectile_abi::spill_single(scope, state, pc, slot(offset), true);
    }

public:
    explicit Frame(WorldState &state) : state(state) {}

    bool rotation_requested() {
        const auto mode = read_at(0x10a680u, 0xcu, 1);
        flags.logic(mode & 1u, 1);
        at(0x10a685u);
        if (flags.zf) half_index();
        else integral_index();
        trigonometry();
        at(0x10a721u);
        return flags.zf;
    }

    void rotate_direction() {
        rotate(*this, xmm, gp[0], gp[1]);
    }

    // The live path reads and writes in source order, including when
    // direction and axis alias. The checked caller can instead supply a
    // private copy of this exact contiguous two-vector layout.
    template<class Access, class Registers>
    static void rotate(Access &access, Registers &xmm, std::uint32_t direction, std::uint32_t axis) {
        using native_tu15_leaves::ordered_mul_ss;
        using native_world_leaves_detail::ordered_add_ss;
        const auto slot = [&](unsigned offset) { return access.slot(offset); };
        const auto at = [&](unsigned pc) { access.at(pc); };
        const auto read_lane = [&](unsigned pc, unsigned address) { return access.read_lane(pc, address); };
        const auto write_lane = [&](unsigned pc, unsigned address, __m128 value) {
            access.write_lane(pc, address, value);
        };

        xmm[1] = read_lane(0x10a727u, axis + 8u);
        xmm[1] = ordered_mul_ss(xmm[1], read_lane(0x10a72cu, direction + 8u));
        xmm[0] = read_lane(0x10a731u, direction + 4u);
        xmm[0] = ordered_mul_ss(xmm[0], read_lane(0x10a736u, axis + 4u));
        xmm[3] = read_lane(0x10a73bu, slot(0xcu));
        xmm[2] = read_lane(0x10a741u, direction);
        xmm[2] = ordered_mul_ss(xmm[2], read_lane(0x10a745u, axis + 8u));
        xmm[4] = read_lane(0x10a74au, direction + 4u);
        xmm[4] = ordered_mul_ss(xmm[4], read_lane(0x10a74fu, axis));
        xmm[5] = read_lane(0x10a753u, direction);
        xmm[6] = read_lane(0x10a757u, direction + 4u);
        xmm[6] = ordered_mul_ss(xmm[6], read_lane(0x10a75cu, axis + 8u));
        at(0x10a761u); xmm[0] = ordered_add_ss(xmm[0], xmm[1]);
        xmm[1] = read_lane(0x10a765u, direction);
        xmm[1] = ordered_mul_ss(xmm[1], read_lane(0x10a769u, axis));
        at(0x10a76du); xmm[0] = ordered_add_ss(xmm[0], xmm[1]);
        xmm[1] = read_lane(0x10a771u, 0x46a0d0u);
        at(0x10a779u); xmm[1] = ordered_difference_ss(xmm[1], xmm[3]);
        at(0x10a77du); xmm[0] = ordered_mul_ss(xmm[0], xmm[1]);

        // Rotate in place, retaining order when the direction and axis alias.
        xmm[1] = read_lane(0x10a781u, axis);
        xmm[1] = ordered_mul_ss(xmm[1], read_lane(0x10a785u, direction + 8u));
        at(0x10a78au); xmm[1] = ordered_difference_ss(xmm[1], xmm[2]);
        xmm[2] = read_lane(0x10a78eu, direction);
        xmm[2] = ordered_mul_ss(xmm[2], read_lane(0x10a792u, axis + 4u));
        at(0x10a797u); xmm[2] = ordered_difference_ss(xmm[2], xmm[4]);
        xmm[4] = read_lane(0x10a79bu, axis);
        at(0x10a79fu); xmm[5] = ordered_mul_ss(xmm[5], xmm[3]);
        at(0x10a7a3u); xmm[4] = ordered_mul_ss(xmm[4], xmm[0]);
        at(0x10a7a7u); xmm[5] = ordered_add_ss(xmm[5], xmm[4]);
        xmm[4] = read_lane(0x10a7abu, direction + 8u);
        xmm[4] = ordered_mul_ss(xmm[4], read_lane(0x10a7b0u, axis + 4u));
        at(0x10a7b5u); xmm[6] = ordered_difference_ss(xmm[6], xmm[4]);
        xmm[4] = read_lane(0x10a7b9u, slot(8u));
        at(0x10a7bfu); xmm[6] = ordered_mul_ss(xmm[6], xmm[4]);
        at(0x10a7c3u); xmm[5] = ordered_difference_ss(xmm[5], xmm[6]);
        write_lane(0x10a7c7u, direction, xmm[5]);

        xmm[5] = read_lane(0x10a7cbu, direction + 4u);
        at(0x10a7d0u); xmm[1] = ordered_mul_ss(xmm[1], xmm[4]);
        at(0x10a7d4u); xmm[5] = ordered_mul_ss(xmm[5], xmm[3]);
        xmm[3] = ordered_mul_ss(xmm[3], read_lane(0x10a7d8u, direction + 8u));
        at(0x10a7ddu); xmm[6] = xmm[0];
        xmm[6] = ordered_mul_ss(xmm[6], read_lane(0x10a7e0u, axis + 4u));
        at(0x10a7e5u); xmm[5] = ordered_add_ss(xmm[5], xmm[6]);
        at(0x10a7e9u); xmm[5] = ordered_difference_ss(xmm[5], xmm[1]);
        write_lane(0x10a7edu, direction + 4u, xmm[5]);

        xmm[1] = read_lane(0x10a7f2u, axis + 8u);
        at(0x10a7f7u); xmm[1] = ordered_mul_ss(xmm[1], xmm[0]);
        at(0x10a7fbu); xmm[1] = ordered_add_ss(xmm[1], xmm[3]);
        at(0x10a7ffu); xmm[2] = ordered_mul_ss(xmm[2], xmm[4]);
        at(0x10a803u); xmm[1] = ordered_difference_ss(xmm[1], xmm[2]);
        write_lane(0x10a807u, direction + 8u, xmm[1]);
    }
};
} // namespace detail

inline bool rotation_requested(physics_world_runtime_detail::WorldState &state) {
    return detail::Frame(state).rotation_requested();
}

inline void rotate_direction(physics_world_runtime_detail::WorldState &state) {
    detail::Frame(state).rotate_direction();
}

inline void finish(physics_world_runtime_detail::WorldState &state) {
    state.instruction_literal(0x10a80cu);
    (void)state.pop();
    state.gp[4] += 12u;
}

} // namespace halo2::native_projectile_spread_angle
