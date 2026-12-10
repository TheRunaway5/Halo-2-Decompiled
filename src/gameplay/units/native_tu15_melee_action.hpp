#pragma once

#include "physics/runtime/physics_contact_runtime_internal.hpp"
#include "physics/runtime/physics_step_internal.hpp"

namespace halo2::native_tu15_melee_action {

template<class State>
class MeleeAction {
public:
    explicit MeleeAction(State &state) : state_(state) {}

    template<class Dispatch>
    void update(Dispatch dispatch) {
        push(0xec620u, gp()[1]);
        push(0xec621u, gp()[3]);
        push(0xec622u, gp()[5]);
        mark(0xec623u);
        gp()[5] = read(gp()[4] + 0x10u);
        push(0xec627u, gp()[6]);
        mark(0xec628u);
        gp()[0] = gp()[5];
        mark(0xec62au);
        gp()[0] = flags().logic(gp()[0] & 0xffffu, 4);
        push(0xec62fu, gp()[7]);
        mark(0xec630u);
        gp()[7] = gp()[0] * 3u;
        mark(0xec633u);
        gp()[0] = read(object_header_table);
        mark(0xec638u);
        gp()[1] = read(gp()[0] + 0x44u);
        mark(0xec63bu);
        gp()[7] = flags().shift(gp()[7], 2, 4);
        mark(0xec63eu);
        gp()[0] = read(gp()[1] + gp()[7] + 8u);
        mark(0xec642u);
        gp()[6] = signed_word(gp()[0] + action_block_offset);
        mark(0xec649u);
        gp()[1] = read(gp()[6] + gp()[0] + animation_offset);
        mark(0xec64du);
        gp()[6] = flags().plus(gp()[6], gp()[0], 4);
        mark(0xec64fu);
        set_byte(0, flags().logic(0, 1));

        compare(0xec651u, 0xec654u, gp()[1], none);
        if (flags().zf) {
            clear_active();
            return_finished();
            return;
        }
        deliver_impact(dispatch);
        check_lunge_end();
        if (!advance_progress()) {
            return_active();
            return;
        }
        restart(dispatch);
        if (flags().zf) clear_active();
        return_finished();
    }

    void interrupt() {
        mark(0xec750u);
        gp()[0] = read(gp()[4] + 4u);
        mark(0xec754u);
        gp()[1] = read(object_header_table);
        mark(0xec75au);
        gp()[2] = read(gp()[1] + 0x44u);
        mark(0xec75du);
        gp()[0] = flags().logic(gp()[0] & 0xffffu, 4);
        mark(0xec762u);
        gp()[0] *= 3u;
        mark(0xec765u);
        gp()[0] = read(gp()[2] + 4u * gp()[0] + 8u);
        mark(0xec769u);
        gp()[1] = signed_word(gp()[0] + action_block_offset);
        mark(0xec770u);
        write(0xec770u, gp()[1] + gp()[0] + animation_offset, none);
        ret(0xec778u);
    }

private:
    static constexpr std::uint32_t object_header_table = 0x4ecbd0u;
    static constexpr std::uint32_t action_block_offset = 0x346u;
    static constexpr std::uint32_t animation_offset = 0x2cu;
    static constexpr std::uint32_t progress_offset = 0x32u;
    static constexpr std::uint32_t none = 0xffffffffu;
    static constexpr std::uint32_t melee_lunge = 0x0a0005bbu;
    static constexpr std::uint32_t sword_lunge = 0x130005bcu;
    State &state_;

    auto &gp() { return state_.gp; }
    auto &flags() { return state_.flags; }
    void mark(std::uint32_t pc) { state_.instruction_literal(pc); }
    std::uint32_t read(std::uint32_t address, unsigned width = 4) {
        return physics_step_detail::r(state_.memory, address, width);
    }
    std::uint32_t signed_word(std::uint32_t address) {
        return std::uint32_t(std::int32_t(std::int16_t(read(address, 2))));
    }
    void write(std::uint32_t site, std::uint32_t address, std::uint32_t value, unsigned width = 4) {
        physics_step_detail::w(state_.memory, state_.observe, site, address, width, value);
    }
    std::uint32_t byte(unsigned reg) { return gp()[reg] & 0xffu; }
    void set_byte(unsigned reg, std::uint32_t value) { state_.set(reg, value, 1, 0); }
    void push(std::uint32_t pc, std::uint32_t value) {
        mark(pc);
        state_.push(pc, value);
    }
    void pop(std::uint32_t pc, unsigned reg) {
        mark(pc);
        gp()[reg] = state_.pop();
    }
    void ret(std::uint32_t pc) {
        mark(pc);
        state_.pop();
        gp()[4] += 8;
    }
    void compare(std::uint32_t pc, std::uint32_t branch, std::uint32_t left, std::uint32_t right,
                 unsigned width = 4) {
        mark(pc);
        flags().minus(left, right, width);
        mark(branch);
    }
    template<class Dispatch>
    void deliver_impact(Dispatch &dispatch) {
        mark(0xec65au);
        set_byte(2, read(gp()[6] + progress_offset, 1));
        mark(0xec65du);
        set_byte(0, read(gp()[6] + 0x33u, 1));
        mark(0xec660u);
        set_byte(3, flags().logic(0, 1));
        compare(0xec662u, 0xec664u, byte(2), byte(0), 1);
        if (!flags().zf) return;

        mark(0xec666u);
        gp()[0] = read(gp()[6] + 0x31u, 1);
        mark(0xec66au);
        gp()[2] = flags().logic(0, 4);
        mark(0xec66cu);
        set_byte(2, read(gp()[6] + 0x30u, 1));
        push(0xec66fu, gp()[1]);
        mark(0xec670u);
        state_.xmm[0] = _mm_cvtsi32_ss(state_.xmm[0], static_cast<int>(gp()[0]));
        mark(0xec674u);
        state_.xmm[0] = _mm_mul_ss(state_.xmm[0], _mm_set_ss(physics_step_detail::f(read(0x46a0c4u))));
        mark(0xec67cu);
        store_scalar(0xec67cu, gp()[4], 0);
        push(0xec681u, gp()[2]);
        push(0xec682u, gp()[1]);
        push(0xec683u, gp()[5]);
        push(0xec684u, 0xec689u);
        dispatch(state_, 0xd18c0u, 0xec684u);
    }
    void load_scalar(std::uint32_t pc, std::uint32_t address) {
        mark(pc);
        state_.xmm[0] = _mm_set_ss(physics_step_detail::f(read(address)));
    }
    void store_scalar(std::uint32_t pc, std::uint32_t address, unsigned reg) {
        write(pc, address, physics_step_detail::u(_mm_cvtss_f32(state_.xmm[reg])));
    }
    void check_lunge_end() {
        mark(0xec689u);
        gp()[0] = read(gp()[6] + animation_offset);
        compare(0xec68cu, 0xec691u, gp()[0], melee_lunge);
        if (!flags().zf) {
            compare(0xec693u, 0xec698u, gp()[0], sword_lunge);
            if (!flags().zf) return;
        }

        mark(0xec69au);
        flags().minus(gp()[0], sword_lunge, 4);
        load_scalar(0xec69fu, 0x44a8d4u);
        mark(0xec6a7u);
        if (!flags().zf) load_scalar(0xec6a9u, 0x44a8a0u);
        mark(0xec6b1u);
        gp()[0] = read(0x51df54u);
        mark(0xec6b6u);
        gp()[1] = signed_word(gp()[0] + 2u);
        mark(0xec6bau);
        state_.xmm[1] = _mm_cvtsi32_ss(state_.xmm[1], physics_step_detail::si(gp()[1]));
        mark(0xec6beu);
        state_.xmm[1] = _mm_mul_ss(state_.xmm[1], state_.xmm[0]);
        mark(0xec6c2u);
        store_scalar(0xec6c2u, gp()[4] + 0x18u, 1);
        mark(0xec6c8u);
        state_.fp.push(physics_step_detail::ext(physics_step_detail::f(read(gp()[4] + 0x18u))));
        mark(0xec6ccu);
        write(0xec6ccu, gp()[4] + 0x10u,
              physics_contact_runtime_detail::integer_spill(state_.fp.st(0), state_.fp.status));
        state_.fp.pop();

        mark(0xec6d0u);
        gp()[2] = read(object_header_table);
        mark(0xec6d6u);
        gp()[0] = read(gp()[2] + 0x44u);
        mark(0xec6d9u);
        gp()[7] = read(gp()[0] + gp()[7] + 8u);
        mark(0xec6ddu);
        flags().minus(read(gp()[7] + 0x3dcu, 1), 6, 1);
        mark(0xec6e4u);
        if (flags().zf) {
            mark(0xec6e6u);
            gp()[7] = read(gp()[7] + 0x3ecu);
            mark(0xec6ecu);
            flags().logic(gp()[7], 4);
            mark(0xec6eeu);
            if (flags().sf == flags().of) {
                mark(0xec6f0u);
                flags().minus(gp()[7], read(gp()[4] + 0x10u), 4);
                mark(0xec6f4u);
                if (!flags().zf && flags().sf == flags().of) return;
            }
        }
        mark(0xec6f6u);
        set_byte(3, 1);
    }
    bool advance_progress() {
        mark(0xec6f8u);
        set_byte(2, read(gp()[6] + progress_offset, 1));
        mark(0xec6fbu);
        set_byte(1, read(gp()[6] + 0x35u, 1));
        mark(0xec6feu);
        set_byte(2, flags().increment(byte(2), 1, false));
        mark(0xec700u);
        set_byte(0, byte(2));
        mark(0xec702u);
        flags().minus(byte(0), byte(1), 1);
        mark(0xec704u);
        write(0xec704u, gp()[6] + progress_offset, byte(2), 1);
        mark(0xec707u);
        if (flags().sf == flags().of) return true;
        mark(0xec709u);
        flags().logic(byte(3), 1);
        mark(0xec70bu);
        return !flags().zf;
    }
    template<class Dispatch>
    void restart(Dispatch &dispatch) {
        mark(0xec717u);
        gp()[1] = flags().logic(0, 4);
        mark(0xec719u);
        set_byte(1, read(gp()[6] + 0x30u, 1));
        push(0xec71cu, gp()[1]);
        push(0xec71du, none);
        push(0xec71fu, 0);
        push(0xec721u, gp()[5]);
        push(0xec722u, 0xec727u);
        dispatch(state_, 0xebfa0u, 0xec722u);
        mark(0xec727u);
        flags().logic(byte(0), 1);
        mark(0xec729u);
    }
    void clear_active() {
        const auto action = gp()[6];
        mark(0xec72bu);
        write(0xec72bu, action + 4u, flags().logic(read(action + 4u) & 0xf7ffffffu, 4));
        mark(0xec732u);
        write(0xec732u, action + animation_offset, none);
    }
    void return_active() {
        pop(0xec70du, 7);
        pop(0xec70eu, 6);
        pop(0xec70fu, 5);
        mark(0xec710u);
        set_byte(0, 1);
        pop(0xec712u, 3);
        pop(0xec713u, 1);
        ret(0xec714u);
    }
    void return_finished() {
        pop(0xec739u, 7);
        pop(0xec73au, 6);
        pop(0xec73bu, 5);
        pop(0xec73cu, 3);
        pop(0xec73du, 1);
        ret(0xec73eu);
    }
};

} // namespace halo2::native_tu15_melee_action
