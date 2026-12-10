#pragma once

#include "physics/runtime/physics_step_internal.hpp"

namespace halo2::native_campaign_locale_loader_tu15 {

// 1A9DF0 allocates two banks from the current physical partition, reads the
// authored sector extents, and publishes the locale readiness byte.
template<class State, class Dispatch>
class LocaleLoader {
public:
    LocaleLoader(State &state, Dispatch &dispatch) : state_(state), dispatch_(dispatch) {}

    void run() {
        gp()[edx] = read(0x1a9df0u, physical_slot);
        gp()[ecx] = read(0x1a9df6u, gp()[edi] + 8u);
        gp()[eax] = read(0x1a9df9u, address(upper_bound));
        push(0x1a9e00u, gp()[ebx]);
        push(0x1a9e01u, gp()[ebp]);
        gp()[ebp] = read(0x1a9e02u, address(lower_bound));
        push(0x1a9e09u, gp()[esi]);
        mark(0x1a9e0au);
        gp()[ecx] = gp()[ecx] * 8u + 0xfffu;
        mark(0x1a9e11u);
        gp()[esi] = address(upper_bound);
        allocate_and_protect(0x1a9e18u);
        read_indices();

        // Re-read the physical bounds after the first request has returned.
        gp()[edx] = read(0x1a9e64u, physical_slot);
        gp()[ecx] = read(0x1a9e6au, gp()[edi] + 0xcu);
        gp()[eax] = read(0x1a9e6du, address(upper_bound));
        gp()[ebp] = read(0x1a9e74u, address(lower_bound));
        mark(0x1a9e7bu);
        gp()[ecx] = flags().plus(gp()[ecx], 0xfffu, 4);
        mark(0x1a9e81u);
        gp()[esi] = address(upper_bound);
        allocate_and_protect(0x1a9e88u);
        read_string_bytes();

        // The source publishes readiness after both provider returns.
        mark(0x1a9ed2u);
        gp()[esi] = state_.pop();
        mark(0x1a9ed3u);
        state_.set(eax, 1u, 1);
        mark(0x1a9ed5u);
        gp()[ebp] = state_.pop();
        store(0x1a9ed6u, gp()[edi] + 0x18u, 1u, 1);
        mark(0x1a9ed9u);
        gp()[ebx] = state_.pop();
        mark(0x1a9edau);
        state_.pop();
    }

private:
    using Word = std::uint32_t;
    enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    static constexpr Word physical_slot = 0x4f2cf0u;
    static constexpr Word lower_bound = 0x4f2cfcu;
    static constexpr Word upper_bound = 0x4f2d10u;
    State &state_;
    Dispatch &dispatch_;

    auto &gp() { return state_.gp; }
    auto &flags() { return state_.flags; }

    void allocate_and_protect(Word site) {
        // The upper-bound allocation sequences have the same instruction
        // layout for both banks. `site` is the first page alignment operation.
        mark(site);
        gp()[ecx] = flags().logic(gp()[ecx] & 0xfffff000u, 4);
        mark(site + 6u);
        gp()[eax] = flags().minus(gp()[eax], gp()[ecx], 4);
        mark(site + 8u);
        gp()[ebx] = flags().logic(0, 4);
        mark(site + 0xau);
        flags().minus(gp()[eax], gp()[ebp], 4);
        mark(site + 0xcu);
        if (flags().sf != flags().of) return;

        mark(site + 0xeu);
        flags().logic(gp()[eax], 4);
        store(site + 0x10u, gp()[esi], gp()[eax]);
        mark(site + 0x12u);
        gp()[ebx] = gp()[eax];
        mark(site + 0x14u);
        if (flags().zf) return;

        mark(site + 0x16u);
        gp()[eax] = flags().logic(gp()[eax] | 0x80000000u, 4);
        mark(site + 0x1bu);
        gp()[ebx] = gp()[eax];
        mark(site + 0x1du); // The high mapping bit makes the result nonzero.
        push(site + 0x1fu, 4u);
        push(site + 0x21u, gp()[ecx]);
        push(site + 0x22u, gp()[ebx]);
        call(site + 0x23u, 0x2db4cau, site + 0x28u);
    }

    void read_indices() {
        gp()[esi] = read(0x1a9e40u, gp()[edi] + 8u);
        mark(0x1a9e43u);
        gp()[esi] = flags().shift(gp()[esi], 3u, 4);
        mark(0x1a9e46u);
        flags().logic(gp()[esi] & 0x1ffu, 4);
        store(0x1a9e4cu, gp()[edi], gp()[ebx]);
        mark(0x1a9e4eu);
        if (!flags().zf) round_read_size(0x1a9e50u, 0x1a9e56u);
        gp()[eax] = read(0x1a9e57u, gp()[edi] + 0x10u);
        push(0x1a9e5au, gp()[eax]);
        push(0x1a9e5bu, 0xffffffffu);
        mark(0x1a9e5du);
        gp()[edx] = gp()[ebx];
        call(0x1a9e5fu, 0x125870u, 0x1a9e64u);
    }

    void read_string_bytes() {
        gp()[esi] = read(0x1a9eb0u, gp()[edi] + 0xcu);
        mark(0x1a9eb3u);
        flags().logic(gp()[esi] & 0x1ffu, 4);
        store(0x1a9eb9u, gp()[edi] + 4u, gp()[ebx]);
        mark(0x1a9ebcu);
        if (!flags().zf) round_read_size(0x1a9ebeu, 0x1a9ec4u);
        gp()[ecx] = read(0x1a9ec5u, gp()[edi] + 0x14u);
        push(0x1a9ec8u, gp()[ecx]);
        push(0x1a9ec9u, 0xffffffffu);
        mark(0x1a9ecbu);
        gp()[edx] = gp()[ebx];
        call(0x1a9ecdu, 0x125870u, 0x1a9ed2u);
    }

    void round_read_size(Word pad, Word increment) {
        mark(pad);
        gp()[esi] = flags().logic(gp()[esi] | 0x1ffu, 4);
        mark(increment);
        gp()[esi] = flags().increment(gp()[esi], 4, false);
    }

    Word address(Word array) { return array + 4u * gp()[edx]; }
    void mark(Word site) { state_.instruction_literal(site); }

    Word read(Word site, Word address) {
        mark(site);
        return physics_step_detail::r(state_.memory, address, 4);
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

} // namespace halo2::native_campaign_locale_loader_tu15
