#pragma once

#include "physics/runtime/physics_step_internal.hpp"

namespace halo2::native_campaign_cache_signing_path_tu15 {

// 21B7B0 searches the registered signing table before the thirteen built-in
// rows. Each name is compared by the original provider.
template<class State, class Dispatch>
class SigningPathLookup {
public:
    SigningPathLookup(State &state, Dispatch &dispatch) : state_(state), dispatch_(dispatch) {}

    void run() {
        state_.set(eax, read(0x21b7b0u, registered_enabled, 1), 1, 0);
        push(0x21b7b5u, gp()[ebx]);
        push(0x21b7b6u, gp()[ebp]);
        gp()[ebp] = read(0x21b7b7u, gp()[esp] + 12u);
        push(0x21b7bbu, gp()[esi]);
        mark(0x21b7bcu);
        state_.set(ebx, flags().logic(0, 1), 1, 0);
        mark(0x21b7beu);
        flags().logic(gp()[eax] & 0xffu, 1);
        push(0x21b7c0u, gp()[edi]);
        mark(0x21b7c1u);
        if (!flags().zf && registered_available()) {
            mark(0x21b7ceu);
            gp()[edi] = registered_count + 4u;
            compare_registered_row();
            continue_after_registered_comparison();
        } else {
            scan_builtin_rows();
        }
    }

    void continue_after_registered_comparison() {
        for (;;) {
            if (equal_path(0x21b7dcu, 0x21b7deu)) {
                return_match();
                return;
            }
            gp()[eax] = read(0x21b7e0u, registered_count);
            mark(0x21b7e5u);
            gp()[esi] = flags().increment(gp()[esi], 4, false);
            mark(0x21b7e6u);
            gp()[edi] = flags().plus(gp()[edi], row_size, 4);
            mark(0x21b7ecu);
            flags().minus(gp()[esi], gp()[eax], 4);
            mark(0x21b7eeu);
            if (flags().sf == flags().of) break;
            compare_registered_row();
        }
        scan_builtin_rows();
    }

    void continue_after_builtin_comparison() {
        for (;;) {
            if (equal_path(0x21b800u, 0x21b802u)) {
                return_match();
                return;
            }
            mark(0x21b804u);
            gp()[esi] = flags().plus(gp()[esi], row_size, 4);
            mark(0x21b80au);
            gp()[edi] = flags().plus(gp()[edi], row_size, 4);
            mark(0x21b810u);
            flags().minus(gp()[esi], 13u * row_size, 4);
            mark(0x21b816u);
            if (!flags().cf) break;
            compare_builtin_row();
        }
        return_miss();
    }

private:
    using Word = std::uint32_t;
    enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    static constexpr Word registered_enabled = 0x52d494u;
    static constexpr Word registered_count = 0x52beb0u;
    static constexpr Word builtin_rows = 0x453c28u;
    static constexpr Word row_size = 0x118u;
    State &state_;
    Dispatch &dispatch_;

    auto &gp() { return state_.gp; }
    auto &flags() { return state_.flags; }
    void mark(Word site) { state_.instruction_literal(site); }

    bool registered_available() {
        gp()[eax] = read(0x21b7c3u, registered_count);
        mark(0x21b7c8u);
        gp()[esi] = flags().logic(0, 4);
        mark(0x21b7cau);
        flags().logic(gp()[eax], 4);
        mark(0x21b7ccu);
        return !flags().zf && flags().sf == flags().of;
    }

    void scan_builtin_rows() {
        mark(0x21b7f0u);
        gp()[edi] = builtin_rows;
        mark(0x21b7f5u);
        gp()[esi] = flags().logic(0, 4);
        compare_builtin_row();
        continue_after_builtin_comparison();
    }

    void compare_registered_row() {
        compare_row(0x21b7d3u, 0x21b7d5u, 0x21b7d7u, 0x21b7dcu);
    }

    void compare_builtin_row() {
        compare_row(0x21b7f7u, 0x21b7f9u, 0x21b7fbu, 0x21b800u);
    }

    void compare_row(Word row_operand, Word path_operand, Word call, Word resume) {
        mark(row_operand);
        gp()[eax] = gp()[edi];
        mark(path_operand);
        gp()[ecx] = gp()[ebp];
        push(call, resume);
        dispatch_(state_, 0x11f2f0u, call);
    }

    bool equal_path(Word test, Word branch) {
        mark(test);
        flags().logic(gp()[eax], 4);
        mark(branch);
        return flags().zf;
    }

    void return_match() {
        pop(0x21b821u, edi);
        pop(0x21b822u, esi);
        pop(0x21b823u, ebp);
        mark(0x21b824u);
        state_.set(eax, 1, 1, 0);
        pop(0x21b826u, ebx);
        finish(0x21b827u);
    }

    void return_miss() {
        pop(0x21b818u, edi);
        pop(0x21b819u, esi);
        pop(0x21b81au, ebp);
        mark(0x21b81bu);
        state_.set(eax, gp()[ebx] & 0xffu, 1, 0);
        pop(0x21b81du, ebx);
        finish(0x21b81eu);
    }

    Word read(Word site, Word address, unsigned width = 4) {
        mark(site);
        return physics_step_detail::r(state_.memory, address, width);
    }

    void push(Word site, Word value) {
        mark(site);
        state_.push(site, value);
    }

    void pop(Word site, Register reg) {
        mark(site);
        gp()[reg] = state_.pop();
    }

    void finish(Word site) {
        mark(site);
        state_.pop();
        gp()[esp] += 4u;
    }
};

} // namespace halo2::native_campaign_cache_signing_path_tu15
