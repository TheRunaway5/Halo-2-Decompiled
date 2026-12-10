#pragma once

#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <stdexcept>

namespace halo2::native_campaign_menu_local_users_tu15 {

class UnsupportedUserCount final : public std::runtime_error {
public:
    UnsupportedUserCount() : std::runtime_error("Original menu local users exceed the four-slot caller bank") {}
};

// 13B120 builds an options-local roster. The sorter and wide-string copy
// run through their own providers on the genuine caller stack.
template<class State, class Dispatch>
class MenuLocalUsers {
public:
    MenuLocalUsers(State &state, Dispatch &dispatch) : state_(state), dispatch_(dispatch) {}

    void run() {
        if (std::bit_cast<std::int32_t>(physics_step_detail::r(state_.memory, gp()[esp] + 4u)) > 4)
            throw UnsupportedUserCount{};
        initialize_options();
        initialize_local_slots();
        select_local_users();
        sort_local_users();
        continue_after_sort();
    }

    void continue_after_sort() {
        if (clear_player_table()) {
            mark(0x13b22eu);
            gp()[esi] = gp()[ebp] + 0x2d5u;
            mark(0x13b234u);
            publish_slot();
            continue_after_slot_copy();
        } else {
            close_frame();
        }
    }

    void continue_after_slot_copy() {
        while (finish_slot()) publish_slot();
        close_frame();
    }

private:
    using Word = std::uint32_t;
    enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    State &state_;
    Dispatch &dispatch_;

    auto &gp() { return state_.gp; }
    auto &flags() { return state_.flags; }
    bool smaller() { return flags().sf != flags().of; }

    void initialize_options() {
        mark(0x13b120u);
        gp()[esp] = flags().minus(gp()[esp], 0x10u, 4);
        push(0x13b123u, gp()[ebx]);
        push(0x13b124u, gp()[ebp]);
        gp()[ebp] = load(0x13b125u, gp()[esp] + 0x20u);
        mark(0x13b129u);
        gp()[eax] = gp()[ebp] + 0x26cu;
        mark(0x13b12fu);
        gp()[ecx] = flags().logic(0, 4);
        mark(0x13b131u);
        gp()[edx] = gp()[eax];
        store(0x13b133u, gp()[ebp] + 0x268u, 1);
        store(0x13b13du, gp()[edx], gp()[ecx]);
        store(0x13b13fu, gp()[edx] + 4u, gp()[ecx], 2);
        gp()[edx] = load(0x13b143u, gp()[eax]);
        load_low(0x13b145u, eax, gp()[eax] + 4u, 2);
        mark(0x13b149u);
        gp()[ecx] = gp()[ebp] + 0x2cdu;
        store(0x13b14fu, gp()[ecx], gp()[edx]);
        store(0x13b151u, gp()[ecx] + 4u, gp()[eax], 2);
        mark(0x13b155u);
        gp()[eax] = flags().logic(0, 4);
        push(0x13b157u, gp()[esi]);
        store(0x13b158u, gp()[ebp] + 0x2ccu, 1, 1);
        mark(0x13b15fu);
        gp()[ebx] = flags().logic(0xffffffffu, 4);
    }

    // The three original scans use the same 0..3 successor and sentinel.
    // Keep each caller's comparison and successful next-slot PCs.
    bool next_slot(Word copy, Word negative, Word compare_end, Word end, Word step,
                   Word compare_sentinel, Word publish, Word branch) {
        mark(copy);
        gp()[ecx] = gp()[ebx];
        mark(negative);
        if (!smaller()) {
            mark(compare_end);
            flags().minus(gp()[eax], 3u, 4);
            mark(end);
            if (smaller()) {
                mark(step);
                gp()[ecx] = gp()[eax] + 1u;
            }
        }
        mark(compare_sentinel);
        flags().minus(gp()[ecx], gp()[ebx], 4);
        mark(publish);
        gp()[eax] = gp()[ecx];
        mark(branch);
        return !flags().zf;
    }

    void initialize_local_slots() {
        do {
            mark(0x13b162u);
            flags().logic(gp()[eax], 4);
            store(0x13b164u, gp()[esp] + gp()[eax] + 0x24u, 0, 1);
            store(0x13b169u, gp()[esp] + gp()[eax] * 4u + 0xcu, gp()[ebx]);
        } while (next_slot(0x13b16du, 0x13b16fu, 0x13b171u, 0x13b174u, 0x13b176u,
                           0x13b179u, 0x13b17bu, 0x13b17du));
        gp()[esi] = load(0x13b17fu, gp()[esp] + 0x20u);
        push(0x13b183u, gp()[edi]);
        mark(0x13b184u);
        gp()[edi] = flags().logic(0, 4);
    }

    void select_local_users() {
        mark(0x13b186u);
        flags().logic(gp()[esi], 4);
        mark(0x13b188u);
        if (flags().zf || smaller()) return;
        mark(0x13b18au);
        do {
            select_connected_slot();
            if (slot_in_use()) select_any_unused_slot();
            store(0x13b1f0u, gp()[esp] + gp()[edi] * 4u + 0x10u, gp()[edx]);
            mark(0x13b1f4u);
            gp()[edi] = flags().increment(gp()[edi], 4, false);
            mark(0x13b1f5u);
            flags().minus(gp()[edi], gp()[esi], 4);
            store(0x13b1f7u, gp()[esp] + gp()[edx] + 0x28u, 1, 1);
            mark(0x13b1fcu);
        } while (smaller());
    }

    void select_connected_slot() {
        mark(0x13b190u);
        gp()[eax] = flags().logic(0, 4);
        for (;;) {
            mark(0x13b192u);
            gp()[ecx] = Word(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(gp()[eax]))));
            gp()[edx] = load(0x13b195u, 0x4f2a9cu + gp()[ecx] * 4u);
            mark(0x13b19cu);
            flags().logic(gp()[edx], 4);
            mark(0x13b19eu);
            if (!flags().zf) {
                load_low(0x13b1a0u, ecx, gp()[esp] + gp()[eax] + 0x28u, 1);
                mark(0x13b1a4u);
                flags().logic(gp()[ecx] & 0xffu, 1);
                mark(0x13b1a6u);
                if (flags().zf) {
                    mark(0x13b1beu);
                    flags().minus(gp()[eax], gp()[ebx], 4);
                    mark(0x13b1c0u);
                    gp()[edx] = gp()[eax];
                    mark(0x13b1c2u);
                    if (!flags().zf) return;
                    break;
                }
            }
            mark(0x13b1a8u);
            flags().logic(gp()[eax], 4);
            if (!next_slot(0x13b1aau, 0x13b1acu, 0x13b1aeu, 0x13b1b1u, 0x13b1b3u,
                           0x13b1b6u, 0x13b1b8u, 0x13b1bau)) {
                mark(0x13b1bcu);
                break;
            }
        }
        mark(0x13b1c4u);
        gp()[edx] = flags().logic(0, 4);
    }

    bool slot_in_use() {
        load_low(0x13b1c6u, eax, gp()[esp] + gp()[edx] + 0x28u, 1);
        mark(0x13b1cau);
        flags().logic(gp()[eax] & 0xffu, 1);
        mark(0x13b1ccu);
        return !flags().zf;
    }

    void select_any_unused_slot() {
        mark(0x13b1ceu);
        gp()[eax] = flags().logic(0, 4);
        do {
            load_low(0x13b1d0u, ecx, gp()[esp] + gp()[eax] + 0x28u, 1);
            mark(0x13b1d4u);
            flags().logic(gp()[ecx] & 0xffu, 1);
            mark(0x13b1d6u);
            if (flags().zf) {
                mark(0x13b1eeu);
                gp()[edx] = gp()[eax];
                return;
            }
            mark(0x13b1d8u);
            flags().logic(gp()[eax], 4);
        } while (next_slot(0x13b1dau, 0x13b1dcu, 0x13b1deu, 0x13b1e1u, 0x13b1e3u,
                           0x13b1e6u, 0x13b1e8u, 0x13b1eau));
        mark(0x13b1ecu);
    }

    void sort_local_users() {
        push(0x13b1feu, 0x13b0e0u);
        push(0x13b203u, 4);
        mark(0x13b205u);
        gp()[edx] = gp()[esp] + 0x18u;
        push(0x13b209u, 4);
        push(0x13b20bu, gp()[edx]);
        call(0x13b20cu, 0x32b560u, 0x13b211u);
    }

    bool clear_player_table() {
        mark(0x13b211u);
        gp()[eax] = flags().logic(0, 4);
        mark(0x13b213u);
        gp()[esp] = flags().plus(gp()[esp], 0x10u, 4);
        mark(0x13b216u);
        gp()[ecx] = 0x390u;
        mark(0x13b21bu);
        gp()[edi] = gp()[ebp] + 0x2d4u;
        mark(0x13b221u);
        gp()[ebx] = flags().logic(0, 4);
        mark(0x13b223u);
        flags().logic(gp()[esi], 4);
        mark(0x13b225u);
        const Word stride = state_.other_flags & 0x400u ? 0xfffffffcu : 4u;
        while (gp()[ecx]) {
            physics_step_detail::w(state_.memory, state_.observe, 0x13b225u, gp()[edi], 4, gp()[eax]);
            gp()[edi] += stride;
            --gp()[ecx];
        }
        mark(0x13b227u);
        gp()[edi] = state_.pop();
        mark(0x13b228u);
        return !flags().zf && !smaller();
    }

    void publish_slot() {
        store(0x13b240u, gp()[esi] - 1u, 1, 1);
        store(0x13b244u, gp()[esi], 0, 1);
        mark(0x13b247u);
        gp()[eax] = gp()[ebp] + 0x2cdu;
        gp()[edx] = load(0x13b24du, gp()[eax]);
        mark(0x13b24fu);
        gp()[ecx] = gp()[esi] + 7u;
        store(0x13b252u, gp()[ecx], gp()[edx]);
        load_low(0x13b254u, eax, gp()[eax] + 4u, 2);
        store(0x13b258u, gp()[ecx] + 4u, gp()[eax], 2);
        gp()[ecx] = load(0x13b25cu, gp()[esp] + gp()[ebx] * 4u + 0xcu);
        store(0x13b260u, gp()[esi] + 3u, gp()[ecx]);
        mark(0x13b263u);
        gp()[eax] = gp()[esi] + 0xdu;
        mark(0x13b266u);
        gp()[edx] = flags().logic(0, 4);
        store(0x13b268u, gp()[esi] + 1u, gp()[ebx], 2);
        mark(0x13b26cu);
        gp()[ecx] = gp()[eax];
        store(0x13b26eu, gp()[ecx], gp()[edx]);
        store(0x13b270u, gp()[ecx] + 4u, gp()[edx]);
        store(0x13b273u, gp()[ecx] + 8u, gp()[edx]);
        push(0x13b276u, 0x1fu);
        mark(0x13b278u);
        gp()[edx] = gp()[esi] + 0x1bu;
        push(0x13b27bu, 0x45c7ccu);
        push(0x13b280u, gp()[edx]);
        store(0x13b281u, gp()[eax], gp()[ebx], 1);
        store(0x13b283u, gp()[esi] + 0xeu, 0xffu, 1);
        store(0x13b287u, gp()[esi] + 0xfu, 0xffu, 1);
        store(0x13b28bu, gp()[esi] + 0x10u, 0xffu, 1);
        call(0x13b28fu, 0x32a8edu, 0x13b294u);
    }

    bool finish_slot() {
        mark(0x13b294u);
        gp()[eax] = flags().logic(0, 4);
        store(0x13b296u, gp()[esi] + 0x59u, 0, 2);
        mark(0x13b29cu);
        gp()[ecx] = gp()[esi] + 0x5bu;
        store(0x13b29fu, gp()[ecx], gp()[eax]);
        store(0x13b2a1u, gp()[ecx] + 4u, gp()[eax]);
        store(0x13b2a4u, gp()[ecx] + 8u, gp()[eax]);
        store(0x13b2a7u, gp()[ecx] + 0xcu, gp()[eax]);
        gp()[eax] = load(0x13b2aau, gp()[ebp]);
        mark(0x13b2adu);
        gp()[esp] = flags().plus(gp()[esp], 0xcu, 4);
        mark(0x13b2b0u);
        flags().minus(gp()[eax], 2u, 4);
        mark(0x13b2b3u);
        if (flags().zf) {
            store(0x13b2b5u, gp()[esi] + 0x97u, gp()[ebx], 1);
            mark(0x13b2bbu);
        } else {
            store(0x13b2bdu, gp()[esi] + 0x97u, 1, 1);
        }
        gp()[eax] = load(0x13b2c4u, gp()[esp] + 0x20u);
        mark(0x13b2c8u);
        gp()[ebx] = flags().increment(gp()[ebx], 4, false);
        mark(0x13b2c9u);
        gp()[esi] = flags().plus(gp()[esi], 0xe4u, 4);
        mark(0x13b2cfu);
        flags().minus(gp()[ebx], gp()[eax], 4);
        mark(0x13b2d1u);
        return smaller();
    }

    void close_frame() {
        mark(0x13b2d7u);
        gp()[esi] = state_.pop();
        mark(0x13b2d8u);
        gp()[ebp] = state_.pop();
        mark(0x13b2d9u);
        gp()[ebx] = state_.pop();
        mark(0x13b2dau);
        gp()[esp] = flags().plus(gp()[esp], 0x10u, 4);
        mark(0x13b2ddu);
        state_.pop();
        gp()[esp] += 8u;
    }

    void mark(Word site) { state_.instruction_literal(site); }

    Word load(Word site, Word address, unsigned width = 4) {
        mark(site);
        return physics_step_detail::r(state_.memory, address, width);
    }

    void load_low(Word site, Register reg, Word address, unsigned width) {
        state_.set(reg, load(site, address, width), width, 0);
    }

    void store(Word site, Word address, Word value, unsigned width = 4) {
        mark(site);
        physics_step_detail::w(state_.memory, state_.observe, site, address, width, value);
    }

    void push(Word site, Word value) {
        mark(site);
        state_.push(site, value);
    }

    void call(Word site, Word target, Word resume) {
        push(site, resume);
        dispatch_(state_, target, site);
    }
};

} // namespace halo2::native_campaign_menu_local_users_tu15
