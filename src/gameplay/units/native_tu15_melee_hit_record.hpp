#pragma once

#include "physics/runtime/physics_step_internal.hpp"

namespace halo2::native_tu15_melee_hit_record {

template<class State>
class MeleeHitRecord {
public:
    explicit MeleeHitRecord(State &state) : state_(state) {}

    bool has_primary() {
        mark(0xd1e3bu);
        flags().minus(gp()[5], none, 4);
        mark(0xd1e3eu);
        return !flags().zf;
    }

    bool stage() {
        mark(0xd1e44u);
        flags().minus(gp()[1], none, 4);
        mark(0xd1e47u);
        if (flags().zf) {
            mark(0xd1e49u);
            flags().minus(stack(instance, 2), gp()[1], 2);
            mark(0xd1e4eu);
            if (flags().zf) return false;
        }

        write_hit_record();
        if (!allows_seat_melee()) return false;
        mark(0xd1f18u);
        state_.set(0, stack(0x198u, 1), 1, 0);
        mark(0xd1f1fu);
        flags().logic(gp()[0], 1);
        mark(0xd1f21u);
        return flags().zf;
    }

private:
    static constexpr std::uint32_t none = 0xffffffffu;
    static constexpr std::uint32_t instance = 0x2cu;
    static constexpr std::uint32_t hit_record = 0x74u;
    static constexpr std::uint32_t strength = hit_record + 0x14u;
    static constexpr std::uint32_t object_header = 0x4ecbd0u;
    static constexpr std::uint32_t seat_stride = 0xb0u;
    State &state_;

    auto &gp() { return state_.gp; }
    auto &flags() { return state_.flags; }
    auto &xmm() { return state_.xmm; }
    void mark(std::uint32_t pc) { state_.instruction_literal(pc); }
    std::uint32_t read(std::uint32_t address, unsigned width = 4) {
        return physics_step_detail::r(state_.memory, address, width);
    }
    std::uint32_t stack(std::uint32_t offset, unsigned width = 4) { return read(gp()[4] + offset, width); }
    void store(std::uint32_t pc, std::uint32_t offset, std::uint32_t value, unsigned width = 4) {
        mark(pc);
        physics_step_detail::w(state_.memory, state_.observe, pc, gp()[4] + offset, width, value);
    }
    void store_strength(std::uint32_t pc, unsigned lane) {
        store(pc, strength, physics_step_detail::u(_mm_cvtss_f32(xmm()[lane])));
    }
    void write_hit_record() {
        mark(0xd1e54u);
        gp()[0] = std::uint32_t(std::int32_t(std::int16_t(stack(instance, 2))));
        mark(0xd1e59u);
        gp()[2] = stack(0x48u);
        mark(0xd1e5du);
        xmm()[0] = _mm_set_ss(physics_step_detail::f(stack(0x19cu)));
        mark(0xd1e66u);
        xmm()[1] = _mm_setzero_ps();
        mark(0xd1e69u);
        flags().scalar_compare(xmm()[1], xmm()[0], false);
        store(0xd1e6cu, hit_record, gp()[1]);
        mark(0xd1e70u);
        gp()[1] = stack(0x54u);
        store(0xd1e74u, hit_record + 4u, gp()[0]);
        mark(0xd1e78u);
        state_.set(0, stack(0x14u, 2), 2, 0);
        store(0xd1e7du, hit_record + 8u, gp()[1]);
        mark(0xd1e81u);
        state_.set(1, stack(0x13u, 1), 1, 0);
        store(0xd1e85u, hit_record + 0xcu, gp()[2]);
        store(0xd1e8cu, hit_record + 0x10u, gp()[0], 2);
        store(0xd1e94u, hit_record + 0x18u, gp()[1], 1);

        mark(0xd1e9bu);
        if (!flags().cf && !flags().zf) {
            store_strength(0xd1e9du, 1);
            mark(0xd1ea6u);
            return;
        }
        mark(0xd1ea8u);
        xmm()[1] = _mm_set_ss(physics_step_detail::f(read(0x46a0d0u)));
        mark(0xd1eb0u);
        flags().scalar_compare(xmm()[0], xmm()[1], false);
        store_strength(0xd1eb3u, 1);
        mark(0xd1ebcu);
        if (flags().cf || flags().zf) store_strength(0xd1ebeu, 0);
    }
    bool allows_seat_melee() {
        mark(0xd1ec7u);
        gp()[0] = read(gp()[3] + 0x14u);
        mark(0xd1ecau);
        flags().minus(gp()[0], none, 4);
        mark(0xd1ecdu);
        if (flags().zf) return true;

        mark(0xd1ecfu);
        state_.set(1, read(gp()[3] + 0x1fcu, 2), 2, 0);
        mark(0xd1ed6u);
        flags().minus(gp()[1], none, 2);
        mark(0xd1edau);
        if (flags().zf) return true;

        mark(0xd1edcu);
        gp()[0] = flags().logic(gp()[0] & 0xffffu, 4);
        mark(0xd1ee1u);
        gp()[2] = gp()[0] * 3u;
        mark(0xd1ee4u);
        gp()[0] = read(object_header);
        mark(0xd1ee9u);
        gp()[0] = read(gp()[0] + 0x44u);
        mark(0xd1eecu);
        gp()[2] = read(gp()[0] + gp()[2] * 4u + 8u);
        mark(0xd1ef0u);
        gp()[0] = read(gp()[2]);
        mark(0xd1ef2u);
        gp()[0] = flags().logic(gp()[0] & 0xffffu, 4);
        mark(0xd1ef7u);
        gp()[0] = flags().shift(gp()[0], 4, 4);
        mark(0xd1efau);
        gp()[2] = read(gp()[0] + gp()[6] + 8u);
        mark(0xd1efeu);
        gp()[0] = std::uint32_t(std::int32_t(std::int16_t(gp()[1])));
        mark(0xd1f01u);
        gp()[1] = read(gp()[2] + 0x1ccu);
        mark(0xd1f07u);
        gp()[0] = flags().product(gp()[0], seat_stride);
        mark(0xd1f0du);
        gp()[2] = read(gp()[0] + gp()[1]);
        mark(0xd1f10u);
        gp()[2] = flags().right(gp()[2], 0xb, 4, false);
        mark(0xd1f13u);
        flags().logic(gp()[2] & 1u, 1);
        mark(0xd1f16u);
        return !flags().zf;
    }
};

} // namespace halo2::native_tu15_melee_hit_record
