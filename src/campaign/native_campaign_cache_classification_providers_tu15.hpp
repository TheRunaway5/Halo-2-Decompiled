#pragma once

#include "physics/runtime/physics_step_internal.hpp"

namespace halo2::native_campaign_cache_classification_tu15 {

// The secondary table matches its retained normalized names case sensitively.
// The alternate paths normalize both names and use the original case comparator.
template<class State, class Dispatch>
class CacheClassificationProviders {
public:
    CacheClassificationProviders(State &state, Dispatch &dispatch) : state_(state), dispatch_(dispatch) {}

    void run(std::uint32_t owner) {
        switch (owner) {
        case 0x1a4470u: find_secondary(); return;
        case 0x1a4240u: find_alternate(first_alternate); return;
        case 0x1a42a0u: find_alternate(second_alternate); return;
        default: throw std::runtime_error("Unknown native cache classification provider");
        }
    }

    void resume(std::uint32_t site) {
        switch (site) {
        case 0x1a448fu: scan_secondary_rows(); return;
        case 0x1a4262u: normalize_retained_path(first_alternate); return;
        case 0x1a42c2u: normalize_retained_path(second_alternate); return;
        case 0x1a4275u: compare_alternate(first_alternate); return;
        case 0x1a42d5u: compare_alternate(second_alternate); return;
        case 0x1a4285u: finish_alternate(first_alternate); return;
        case 0x1a42e5u: finish_alternate(second_alternate); return;
        default: throw std::runtime_error("Unknown native cache classification provider continuation");
        }
    }

private:
    using Word = std::uint32_t;
    enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    static constexpr Word secondary_base = 0x569af4u;
    static constexpr Word secondary_stride = 0x108u;
    static constexpr Word secondary_count = 8;
    struct Alternate { Word entry, path, result; };
    static constexpr Alternate first_alternate{0x1a4240u, 0x56ab69u, 0x56ad6cu};
    static constexpr Alternate second_alternate{0x1a42a0u, 0x56ad70u, 0x56ae70u};

    State &state_;
    Dispatch &dispatch_;

    auto &gp() { return state_.gp; }
    auto &flags() { return state_.flags; }
    void mark(Word site) { state_.instruction_literal(site); }
    Word read(Word address, unsigned width) { return physics_step_detail::r(state_.memory, address, width); }
    void store(Word site, Word address, unsigned width, Word value) {
        mark(site);
        physics_step_detail::w(state_.memory, state_.observe, site, address, width, value);
    }
    void low_byte(Register to, Word value) { state_.set(to, value, 1, 0); }
    void push(Word site, Word value) { mark(site); state_.push(site, value); }
    void pop(Word site, Register reg) { mark(site); gp()[reg] = state_.pop(); }
    void call(Word site, Word owner) {
        push(site, site + 5u);
        dispatch_(state_, owner, site);
    }
    void finish(Word site, Word extent) {
        mark(site);
        gp()[esp] = flags().plus(gp()[esp], extent, 4);
        mark(site + 6u);
        state_.pop();
    }

    void find_secondary() {
        mark(0x1a4470u);
        gp()[esp] = flags().minus(gp()[esp], 0x104u, 4);
        push(0x1a4476u, gp()[ebx]);
        push(0x1a4477u, gp()[ebp]);
        push(0x1a4478u, gp()[esi]);
        mark(0x1a4479u);
        gp()[eax] = flags().logic(0, 4);
        push(0x1a447bu, gp()[edi]);
        mark(0x1a447cu);
        gp()[ebx] = gp()[esp] + 0x14u;
        mark(0x1a4480u);
        gp()[edi] = gp()[ecx];
        store(0x1a4482u, gp()[esp] + 0x14u, 1, gp()[eax]);
        store(0x1a4486u, gp()[esp] + 0x10u, 4, gp()[eax]);
        call(0x1a448au, 0x1a51d0u);
        scan_secondary_rows();
    }

    void scan_secondary_rows() {
        mark(0x1a448fu);
        gp()[edi] = secondary_base;
        mark(0x1a4494u);
        gp()[ebp] = flags().logic(0, 4);
        do {
            mark(0x1a4496u);
            gp()[esi] = gp()[edi];
            mark(0x1a4498u);
            gp()[ecx] = gp()[esp] + 0x14u;
            mark(0x1a449cu);
            compare_secondary_path();
            mark(0x1a44cdu);
            flags().logic(gp()[ecx], 4);
            mark(0x1a44cfu);
            if (flags().zf) {
                mark(0x1a44f4u);
                gp()[eax] = gp()[edi];
                restore_secondary(0x1a44f6u);
                return;
            }
            mark(0x1a44d1u);
            gp()[ebp] = flags().plus(gp()[ebp], secondary_stride, 4);
            mark(0x1a44d7u);
            gp()[edi] = flags().plus(gp()[edi], secondary_stride, 4);
            mark(0x1a44ddu);
            flags().minus(gp()[ebp], secondary_count * secondary_stride, 4);
            mark(0x1a44e3u);
        } while (flags().cf);
        mark(0x1a44e5u);
        gp()[eax] = read(gp()[esp] + 0x10u, 4);
        restore_secondary(0x1a44e9u);
    }

    bool compare_byte(Word site, Word offset) {
        mark(site);
        low_byte(eax, read(gp()[ecx] + offset, 1));
        mark(site + 2u + offset);
        low_byte(ebx, read(gp()[esi] + offset, 1));
        mark(site + 4u + offset * 2u);
        low_byte(edx, gp()[eax]);
        mark(site + 6u + offset * 2u);
        flags().minus(gp()[eax], gp()[ebx], 1);
        mark(site + 8u + offset * 2u);
        return flags().zf;
    }

    void compare_secondary_path() {
        for (;;) {
            if (!compare_byte(0x1a44a0u, 0)) break;
            mark(0x1a44aau);
            flags().logic(gp()[edx], 1);
            mark(0x1a44acu);
            if (flags().zf) return equal_secondary_path();
            if (!compare_byte(0x1a44aeu, 1)) break;
            mark(0x1a44bau);
            gp()[ecx] = flags().plus(gp()[ecx], 2, 4);
            mark(0x1a44bdu);
            gp()[esi] = flags().plus(gp()[esi], 2, 4);
            mark(0x1a44c0u);
            flags().logic(gp()[edx], 1);
            mark(0x1a44c2u);
            if (flags().zf) return equal_secondary_path();
        }
        mark(0x1a44c8u);
        gp()[ecx] = flags().borrow(gp()[ecx], gp()[ecx], 4);
        mark(0x1a44cau);
        gp()[ecx] = flags().borrow(gp()[ecx], 0xffffffffu, 4);
    }

    void equal_secondary_path() {
        mark(0x1a44c4u);
        gp()[ecx] = flags().logic(0, 4);
        mark(0x1a44c6u);
    }

    void restore_secondary(Word site) {
        pop(site, edi);
        pop(site + 1u, esi);
        pop(site + 2u, ebp);
        pop(site + 3u, ebx);
        finish(site + 4u, 0x104u);
    }

    void find_alternate(Alternate alternate) {
        const auto site = alternate.entry;
        mark(site);
        gp()[esp] = flags().minus(gp()[esp], 0x200u, 4);
        push(site + 6u, gp()[ebx]);
        push(site + 7u, gp()[esi]);
        push(site + 8u, gp()[edi]);
        mark(site + 9u);
        gp()[ebx] = gp()[esp] + 0x10cu;
        mark(site + 0x10u);
        gp()[edi] = gp()[eax];
        mark(site + 0x12u);
        gp()[esi] = flags().logic(0xffffffffu, 4);
        store(site + 0x15u, gp()[esp] + 0x10cu, 1, 0);
        call(site + 0x1du, 0x1a51d0u);
        normalize_retained_path(alternate);
    }

    void normalize_retained_path(Alternate alternate) {
        const auto site = alternate.entry;
        mark(site + 0x22u);
        gp()[ebx] = gp()[esp] + 0xcu;
        mark(site + 0x26u);
        gp()[edi] = alternate.path;
        store(site + 0x2bu, gp()[esp] + 0xcu, 1, 0);
        call(site + 0x30u, 0x1a51d0u);
        compare_alternate(alternate);
    }

    void compare_alternate(Alternate alternate) {
        const auto site = alternate.entry;
        mark(site + 0x35u);
        gp()[eax] = gp()[esp] + 0xcu;
        mark(site + 0x39u);
        gp()[ecx] = gp()[esp] + 0x10cu;
        call(site + 0x40u, 0x11f2f0u);
        finish_alternate(alternate);
    }

    void finish_alternate(Alternate alternate) {
        const auto site = alternate.entry;
        mark(site + 0x45u);
        flags().logic(gp()[eax], 4);
        mark(site + 0x47u);
        gp()[eax] = read(alternate.result, 4);
        mark(site + 0x4cu);
        if (!flags().zf) {
            mark(site + 0x4eu);
            gp()[eax] = gp()[esi];
        }
        pop(site + 0x50u, edi);
        pop(site + 0x51u, esi);
        pop(site + 0x52u, ebx);
        finish(site + 0x53u, 0x200u);
    }
};

} // namespace halo2::native_campaign_cache_classification_tu15
