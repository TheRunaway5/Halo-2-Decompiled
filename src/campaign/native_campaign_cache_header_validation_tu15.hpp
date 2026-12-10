#pragma once

#include "physics/runtime/physics_step_internal.hpp"
#include <bit>

namespace halo2::native_campaign_cache_header_validation_tu15 {

// 125260 validates the header at ESI, returning success in AL. The platform
// clock keeps its actual output slot and the resource limit keeps its kind call.
template<class State, class Dispatch>
class CacheHeaderValidation {
public:
    CacheHeaderValidation(State &state, Dispatch &dispatch) : state_(state), dispatch_(dispatch) {}

    void run() {
        mark(0x125260u);
        gp()[esp] = flags().minus(gp()[esp], 8, 4);
        push(0x125263u, gp()[ebx]);
        mark(0x125264u);
        gp()[eax] = gp()[esp] + 4u;
        push(0x125268u, gp()[eax]);
        mark(0x125269u);
        state_.set(ebx, flags().logic(0, 1), 1, 0);
        call(0x12526bu, 0x33a4d3u, 0x125270u);
        continue_after_clock();
    }

    void continue_after_clock() {
        if (!has_supported_header()) {
            finish();
            return;
        }

        mark(0x1252a5u);
        gp()[ecx] = Word(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(gp()[eax]))));
        call(0x1252a8u, 0x1a52f0u, 0x1252adu);
        continue_after_capacity();
    }

    void continue_after_capacity() {
        mark(0x1252adu);
        flags().minus(gp()[edx], gp()[eax], 4);
        mark(0x1252afu);
        if (!greater() && has_supported_name_and_version()) {
            mark(0x1252d4u);
            state_.set(ebx, 1, 1, 0);
        }
        finish();
    }

private:
    using Word = std::uint32_t;
    enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi };
    State &state_;
    Dispatch &dispatch_;

    auto &gp() { return state_.gp; }
    auto &flags() { return state_.flags; }
    bool smaller() { return flags().sf != flags().of; }
    bool greater() { return !flags().zf && !smaller(); }

    bool has_supported_header() {
        flags().minus(read(0x125270u, gp()[esi]), 0x68656164u, 4);
        mark(0x125276u);
        if (!flags().zf) return false;

        flags().minus(read(0x125278u, gp()[esi] + 0x7fcu), 0x666f6f74u, 4);
        mark(0x125282u);
        if (!flags().zf) return false;

        gp()[edx] = read(0x125284u, gp()[esi] + 8u);
        mark(0x125287u);
        flags().logic(gp()[edx], 4);
        mark(0x125289u);
        if (smaller()) return false;

        mark(0x12528bu);
        flags().minus(gp()[edx], 0x20800000u, 4);
        mark(0x125291u);
        if (greater()) return false;

        const auto kind = read(0x125293u, gp()[esi] + 0x140u, 2);
        state_.set(eax, kind, 2, 0);
        mark(0x12529au);
        flags().logic(kind, 2);
        mark(0x12529du);
        if (smaller()) return false;

        mark(0x12529fu);
        flags().minus(kind, 5, 2);
        mark(0x1252a3u);
        return smaller();
    }

    bool has_supported_name_and_version() {
        mark(0x1252b1u);
        gp()[eax] = gp()[esi] + 0x198u;
        mark(0x1252b7u);
        gp()[edx] = gp()[eax] + 1u;
        mark(0x1252bau);
        do {
            const auto character = read(0x1252c0u, gp()[eax], 1);
            state_.set(ecx, character, 1, 0);
            mark(0x1252c2u);
            gp()[eax] = flags().increment(gp()[eax], 4, false);
            mark(0x1252c3u);
            flags().logic(character, 1);
            mark(0x1252c5u);
        } while (!flags().zf);
        mark(0x1252c7u);
        gp()[eax] = flags().minus(gp()[eax], gp()[edx], 4);
        mark(0x1252c9u);
        flags().minus(gp()[eax], 32, 4);
        mark(0x1252ccu);
        if (!flags().cf) return false;

        flags().minus(read(0x1252ceu, gp()[esi] + 4u), 8, 4);
        mark(0x1252d2u);
        return flags().zf;
    }

    void finish() {
        mark(0x1252d6u);
        state_.set(eax, gp()[ebx] & 0xffu, 1, 0);
        mark(0x1252d8u);
        gp()[ebx] = state_.pop();
        mark(0x1252d9u);
        gp()[esp] = flags().plus(gp()[esp], 8, 4);
        mark(0x1252dcu);
        state_.pop();
    }

    void mark(Word site) { state_.instruction_literal(site); }

    Word read(Word site, Word address, unsigned width = 4) {
        mark(site);
        return physics_step_detail::r(state_.memory, address, width);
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

} // namespace halo2::native_campaign_cache_header_validation_tu15
