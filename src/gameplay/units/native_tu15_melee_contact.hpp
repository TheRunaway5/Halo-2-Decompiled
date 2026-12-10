#pragma once

#include "physics/runtime/physics_step_internal.hpp"

namespace halo2::native_tu15_melee_contact {

enum class NextRay { next_column, next_row, finished };

template<class State>
class MeleeContact {
public:
    explicit MeleeContact(State &state) : state_(state) {}

    void select() {
        mark(0xd1b89u);
        flags().logic(gp()[0], 1);
        mark(0xd1b8bu);
        if (flags().zf) return;

        copy_contact_pose();
        mark(0xd1bdbu);
        if (flags().zf) {
            select_surface();
            return;
        }
        mark(0xd1be1u);
        gp()[0] = flags().minus(gp()[0], 2, 4);
        mark(0xd1be4u);
        if (flags().zf) {
            select_surface();
            return;
        }
        mark(0xd1beau);
        gp()[0] = flags().increment(gp()[0], 4, true);
        mark(0xd1bebu);
        if (flags().zf) select_target();
    }

    NextRay advance_grid() {
        load(0xd1cd4u, 0, 0x4cu);
        mark(0xd1cd8u);
        gp()[0] = flags().increment(gp()[0], 4, false);
        mark(0xd1cd9u);
        flags().minus(gp()[0], 2, 4);
        store(0xd1cdcu, 0x4cu, gp()[0]);
        mark(0xd1ce0u);
        if (flags().zf || flags().sf != flags().of) return NextRay::next_column;

        load(0xd1ce6u, 1, 0x50u);
        mark(0xd1ceau);
        gp()[1] = flags().increment(gp()[1], 4, false);
        mark(0xd1cebu);
        flags().minus(gp()[1], 2, 4);
        store(0xd1ceeu, 0x50u, gp()[1]);
        mark(0xd1cf2u);
        if (flags().zf || flags().sf != flags().of) return NextRay::next_row;
        return NextRay::finished;
    }

private:
    static constexpr std::uint32_t none = 0xffffffffu;
    static constexpr std::uint32_t candidate = 0x18u;
    static constexpr std::uint32_t candidate_fraction = 0x20u;
    static constexpr std::uint32_t candidate_type = 0x24u;
    static constexpr std::uint32_t object_headers = 0x4ecbd0u;
    static constexpr std::uint32_t object_type = 0xaau;
    State &state_;

    auto &gp() { return state_.gp; }
    auto &flags() { return state_.flags; }
    void mark(std::uint32_t pc) { state_.instruction_literal(pc); }
    std::uint32_t read(std::uint32_t address, unsigned width = 4) {
        return physics_step_detail::r(state_.memory, address, width);
    }
    std::uint32_t stack(std::uint32_t offset, unsigned width = 4) {
        return read(gp()[4] + offset, width);
    }
    void load(std::uint32_t pc, unsigned destination, std::uint32_t offset) {
        mark(pc);
        gp()[destination] = stack(offset);
    }
    void store(std::uint32_t pc, std::uint32_t offset, std::uint32_t value, unsigned width = 4) {
        mark(pc);
        physics_step_detail::w(state_.memory, state_.observe, pc, gp()[4] + offset, width, value);
    }
    void copy_contact_pose() {
        load(0xd1b91u, 0, 0xa8u);
        load(0xd1b98u, 2, 0xa4u);
        load(0xd1b9fu, 1, 0xacu);
        store(0xd1ba6u, 0x60u, gp()[0]);
        load(0xd1baau, 0, 0xc8u);
        store(0xd1bb1u, 0x6cu, gp()[0]);
        load(0xd1bb5u, 0, 0x9cu);
        mark(0xd1bbcu);
        gp()[0] = flags().increment(gp()[0], 4, true);
        store(0xd1bbdu, 0x5cu, gp()[2]);
        load(0xd1bc1u, 2, 0xc4u);
        store(0xd1bc8u, 0x64u, gp()[1]);
        load(0xd1bccu, 1, 0xccu);
        store(0xd1bd3u, 0x68u, gp()[2]);
        store(0xd1bd7u, 0x70u, gp()[1]);
    }
    void lookup_target(std::uint32_t mask, std::uint32_t offset, std::uint32_t lookup) {
        mark(mask);
        gp()[0] = flags().logic(gp()[0] & 0xffffu, 4);
        mark(offset);
        gp()[0] *= 3u;
        mark(lookup);
        gp()[0] = read(gp()[1] + gp()[0] * 4u + 8u);
    }
    void select_target() {
        load(0xd1bf1u, 0, 0xdcu);
        mark(0xd1bf8u);
        gp()[1] = read(object_headers);
        mark(0xd1bfeu);
        gp()[1] = read(gp()[1] + 0x44u);
        mark(0xd1c01u);
        gp()[2] = gp()[0];
        lookup_target(0xd1c03u, 0xd1c08u, 0xd1c0bu);
        mark(0xd1c0fu);
        flags().minus(read(gp()[0] + object_type, 1), 2, 1);
        mark(0xd1c16u);
        if (flags().zf) {
            mark(0xd1c18u);
            gp()[5] = read(gp()[0] + 0x14u);
            mark(0xd1c1bu);
            flags().minus(gp()[5], none, 4);
            mark(0xd1c1eu);
            if (!flags().zf) {
                mark(0xd1c20u);
                gp()[2] = gp()[5];
                mark(0xd1c22u);
                gp()[0] = gp()[2];
                lookup_target(0xd1c24u, 0xd1c29u, 0xd1c2cu);
            }
        }
        mark(0xd1c30u);
        flags().minus(stack(candidate), none, 4);
        mark(0xd1c35u);
        state_.xmm[0] = _mm_set_ss(physics_step_detail::f(stack(0xa0u)));
        mark(0xd1c3eu);
        if (!flags().zf && !prefer_target()) return;

        mark(0xd1c6du);
        const auto type = std::uint32_t(std::int32_t(std::int8_t(read(gp()[0] + object_type, 1))));
        state_.set(1, type, 2, 0);
        store(0xd1c75u, candidate, gp()[2]);
        mark(0xd1c79u);
        state_.set(2, stack(0xc0u, 2), 2, 0);
        store(0xd1c81u, candidate_type, gp()[1], 2);
        store(0xd1c86u, 0x14u, gp()[2], 2);
        store(0xd1c8bu, candidate_fraction, physics_step_detail::u(_mm_cvtss_f32(state_.xmm[0])));
        mark(0xd1c91u);
    }
    bool prefer_target() {
        mark(0xd1c40u);
        state_.set(1, read(gp()[0] + object_type, 1), 1, 0);
        mark(0xd1c46u);
        flags().logic(gp()[1], 1);
        mark(0xd1c48u);
        if (!flags().zf) return false;

        mark(0xd1c4eu);
        flags().minus(stack(candidate_type, 2), 0, 2);
        mark(0xd1c54u);
        if (flags().zf) {
            mark(0xd1c56u);
            state_.xmm[1] = _mm_set_ss(physics_step_detail::f(stack(candidate_fraction)));
            mark(0xd1c5cu);
            flags().scalar_compare(state_.xmm[1], state_.xmm[0], false);
            mark(0xd1c5fu);
            if (!flags().cf && !flags().zf) return true;
        }
        mark(0xd1c61u);
        flags().logic(gp()[1], 1);
        mark(0xd1c63u);
        if (!flags().zf) return false;
        mark(0xd1c65u);
        flags().minus(stack(candidate_type, 2), 0, 2);
        mark(0xd1c6bu);
        return !flags().zf;
    }
    void select_surface() {
        mark(0xd1c93u);
        flags().minus(stack(candidate), gp()[5], 4);
        mark(0xd1c97u);
        if (!flags().zf) return;

        mark(0xd1c99u);
        state_.set(0, stack(0xc0u, 2), 2, 0);
        store(0xd1ca1u, 0x14u, gp()[0], 2);
        mark(0xd1ca6u);
        flags().logic(stack(0xf4u, 1) & 8u, 1);
        mark(0xd1caeu);
        if (flags().zf) return;

        mark(0xd1cb0u);
        state_.set(1, stack(0xf5u, 1), 2, 0);
        load(0xd1cb9u, 2, 0xd8u);
        load(0xd1cc0u, 0, 0xecu);
        store(0xd1cc7u, 0x2cu, gp()[1], 2);
        store(0xd1cccu, 0x54u, gp()[2]);
        store(0xd1cd0u, 0x48u, gp()[0]);
    }
};

} // namespace halo2::native_tu15_melee_contact
