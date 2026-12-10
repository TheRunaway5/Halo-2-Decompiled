#pragma once

#include "gameplay/weapons/native_tu15_projectile_collision_vector.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include <cstdlib>

namespace halo2::native_projectile_impact_vector_rotation {
using physics_world_runtime_detail::WorldState;
using native_projectile_collision_vector::Arithmetic;
using native_tu15_leaves::ordered_difference_ss;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::edx;
using native_world_leaves_detail::edi;
using native_world_leaves_detail::esp;
using native_world_leaves_detail::ordered_add_ss;

constexpr std::uint32_t skip_normalize = 0xfe4dcu;
constexpr std::uint32_t normalize = 0xfe3cau;
struct Resume { std::uint32_t pc; };

inline void multiply_float(Arithmetic &fp, std::uint32_t address) {
    const auto bits = fp.read(address);
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    asm volatile("fmuls %0" :: "m"(bits) : "st");
#endif
}

inline void sine() {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    asm volatile("fsin" ::: "st");
#endif
}

inline void cosine() {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    asm volatile("fcos" ::: "st");
#endif
}

class Rotation {
    WorldState &state;
    Arithmetic fp;
    decltype(WorldState::xmm) &x = state.xmm;
    const WorldState::InstructionCursor *cursor;
    std::uint32_t *position;
    bool provider_returned = false;

    std::uint32_t local(unsigned offset) const { return state.gp[esp] + offset; }

    void at(std::uint32_t pc) {
        if (provider_returned && !quiet(state, cursor, position))
            throw Resume{pc};
        provider_returned = false;
        if (position)
            *position = pc;
    }

    __m128 scalar(std::uint32_t pc, std::uint32_t address) {
        at(pc);
        const auto value = fp.read(address);
        provider_returned = true;
        return _mm_set_ss(physics_step_detail::f(value));
    }

    void publish(std::uint32_t pc, unsigned offset, __m128 value) {
        at(pc);
        fp.write(pc, local(offset), 4, physics_step_detail::u(_mm_cvtss_f32(value)));
        provider_returned = true;
    }

    void copy(std::uint32_t pc, unsigned target, unsigned source) {
        at(pc);
        x[target] = x[source];
    }

    void multiply(std::uint32_t pc, unsigned target, unsigned source) {
        at(pc);
        x[target] = ordered_mul_ss(x[target], x[source]);
    }

    void add(std::uint32_t pc, unsigned target, unsigned source) {
        at(pc);
        x[target] = ordered_add_ss(x[target], x[source]);
    }

    void difference(std::uint32_t pc, unsigned target, unsigned source) {
        at(pc);
        x[target] = ordered_difference_ss(x[target], x[source]);
    }

public:
    static bool quiet(const WorldState &state, const WorldState::InstructionCursor *cursor,
                      const std::uint32_t *position) {
        return (_mm_getcsr() & 0x1f80u) == 0x1f80u &&
            native_projectile_collision_vector::Frame::quiet(state, cursor, position);
    }

    Rotation(WorldState &s, const WorldState::InstructionCursor *active, std::uint32_t *pc)
        : state(s), fp(s), cursor(active), position(pc) {}

    std::uint32_t execute() {
        at(0xfe299u);
        fp.load(local(0x40u));
        provider_returned = true;
        x[5] = scalar(0xfe29du, local(0x70u));
        at(0xfe2a3u);
        multiply_float(fp, local(0x20u));
        provider_returned = true;
        x[6] = scalar(0xfe2a7u, local(0x10u));
        x[4] = scalar(0xfe2adu, local(0x78u));
        x[3] = scalar(0xfe2b3u, local(0x18u));
        at(0xfe2b9u);
        fp.duplicate<0>();
        x[7] = scalar(0xfe2bbu, local(0x74u));
        at(0xfe2c1u);
        sine();
        x[2] = scalar(0xfe2c3u, 0x46a0d0u);
        copy(0xfe2cbu, 0, 5);
        multiply(0xfe2ceu, 0, 6);
        copy(0xfe2d2u, 1, 4);
        multiply(0xfe2d5u, 1, 3);
        add(0xfe2d9u, 0, 1);
        copy(0xfe2ddu, 1, 7);
        x[1] = ordered_mul_ss(x[1], scalar(0xfe2e0u, local(0x14u)));
        add(0xfe2e6u, 0, 1);

        at(0xfe2eau);
        state.gp[edx] = state.gp[edi];
        at(0xfe2ecu);
        state.gp[edx] = state.flags.right(state.gp[edx], 6, 4, false);
        at(0xfe2efu);
        state.flags.logic(state.gp[edx] & 1u, 1);
        at(0xfe2f2u);
        fp.spill(0xfe2f2u, local(0xb0u), true);
        provider_returned = true;
        at(0xfe2f9u);
        cosine();
        at(0xfe2fbu);
        fp.spill(0xfe2fbu, local(0x60u), true);
        provider_returned = true;
        x[1] = scalar(0xfe2ffu, local(0x60u));
        difference(0xfe305u, 2, 1);
        multiply(0xfe309u, 0, 2);
        copy(0xfe30du, 2, 5);
        multiply(0xfe310u, 2, 3);
        copy(0xfe314u, 3, 4);
        multiply(0xfe317u, 3, 6);
        difference(0xfe31bu, 2, 3);
        copy(0xfe31fu, 3, 7);
        multiply(0xfe322u, 3, 6);
        copy(0xfe326u, 6, 5);
        x[6] = ordered_mul_ss(x[6], scalar(0xfe329u, local(0x14u)));
        difference(0xfe32fu, 3, 6);
        copy(0xfe333u, 6, 1);
        x[6] = ordered_mul_ss(x[6], scalar(0xfe336u, local(0x10u)));
        copy(0xfe33cu, 7, 0);
        multiply(0xfe33fu, 7, 5);
        add(0xfe343u, 6, 7);
        x[7] = scalar(0xfe347u, local(0xb0u));
        publish(0xfe350u, 0x60u, x[6]);

        x[6] = scalar(0xfe356u, local(0x74u));
        x[6] = ordered_mul_ss(x[6], scalar(0xfe35cu, local(0x18u)));
        copy(0xfe362u, 5, 4);
        x[5] = ordered_mul_ss(x[5], scalar(0xfe365u, local(0x14u)));
        difference(0xfe36bu, 5, 6);
        x[6] = scalar(0xfe36fu, local(0x60u));
        multiply(0xfe375u, 5, 7);
        difference(0xfe379u, 6, 5);
        copy(0xfe37du, 5, 1);
        x[5] = ordered_mul_ss(x[5], scalar(0xfe380u, local(0x14u)));
        x[1] = ordered_mul_ss(x[1], scalar(0xfe386u, local(0x18u)));
        publish(0xfe38cu, 0x10u, x[6]);

        x[6] = scalar(0xfe392u, local(0x74u));
        multiply(0xfe398u, 6, 0);
        multiply(0xfe39cu, 4, 0);
        add(0xfe3a0u, 5, 6);
        multiply(0xfe3a4u, 2, 7);
        add(0xfe3a8u, 1, 4);
        multiply(0xfe3acu, 3, 7);
        difference(0xfe3b0u, 5, 2);
        difference(0xfe3b4u, 1, 3);
        publish(0xfe3b8u, 0x14u, x[5]);
        publish(0xfe3beu, 0x18u, x[1]);
        at(0xfe3c4u);
        return state.flags.zf ? skip_normalize : normalize;
    }
};

inline std::uint32_t run(WorldState &state) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_PROJECTILE_IMPACT_VECTOR_ROTATION");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15 || state.active_mmx ||
        state.fp.count > 6 || !native_raw_x87_detail::supported(state))
        return 0;
    const auto *cursor = state.live_instruction_cursor();
    auto *position = cursor ? cursor->position : nullptr;
    if (!Rotation::quiet(state, cursor, position))
        return 0;
    try {
        Rotation rotation(state, cursor, position);
        return rotation.execute();
    } catch (Resume next) {
        return next.pc;
    }
}
} // namespace halo2::native_projectile_impact_vector_rotation
