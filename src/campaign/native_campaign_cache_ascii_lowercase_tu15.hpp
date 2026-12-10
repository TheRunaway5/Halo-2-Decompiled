#pragma once

#include "physics/runtime/physics_step_internal.hpp"

namespace halo2::native_campaign_cache_ascii_lowercase_tu15 {

// 32B946 converts the low 16 bits of its cdecl argument. The active-locale
// classifier remains the actual provider of the original conditional path.
template<class State, class Dispatch>
class AsciiLowercase {
public:
    AsciiLowercase(State &state, Dispatch &dispatch) : state_(state), dispatch_(dispatch) {}

    void run() {
        push(0x32b946u, gp()[esi]);
        mark(0x32b947u);
        gp()[esi] = physics_step_detail::r(state_.memory, gp()[esp] + 8u);
        mark(0x32b94bu);
        gp()[eax] = 0xffffu;
        mark(0x32b950u);
        flags().minus(character(), 0xffffu, 2);
        mark(0x32b953u);
        if (flags().zf) {
            finish(0x32b98bu, 0x32b98cu);
            return;
        }

        mark(0x32b955u);
        flags().minus(physics_step_detail::r(state_.memory, 0x48d508u), 0, 4);
        mark(0x32b95cu);
        if (flags().zf) convert_ascii();
        else query_locale_classification();
    }

    void continue_after_classifier() {
        mark(0x32b986u);
        gp()[ecx] = state_.pop();
        mark(0x32b987u);
        gp()[ecx] = state_.pop();
        finish_locale();
    }

private:
    using Word = std::uint32_t;
    enum Register : unsigned { eax = 0, ecx = 1, esp = 4, esi = 6 };
    State &state_;
    Dispatch &dispatch_;

    auto &gp() { return state_.gp; }
    auto &flags() { return state_.flags; }
    Word character() { return gp()[esi] & 0xffffu; }
    void mark(Word site) { state_.instruction_literal(site); }

    void convert_ascii() {
        mark(0x32b95eu);
        flags().minus(character(), 0x41u, 2);
        mark(0x32b962u);
        if (!flags().cf) {
            mark(0x32b964u);
            flags().minus(character(), 0x5au, 2);
            mark(0x32b968u);
            if (flags().cf || flags().zf) {
                mark(0x32b96au);
                gp()[eax] = character();
                mark(0x32b96du);
                gp()[eax] = flags().plus(gp()[eax], 0x20u, 4);
                finish(0x32b970u, 0x32b971u);
                return;
            }
        }
        mark(0x32b972u);
        gp()[eax] = character();
        finish(0x32b975u, 0x32b976u);
    }

    void query_locale_classification() {
        mark(0x32b977u);
        flags().minus(character(), 0x100u, 2);
        mark(0x32b97cu);
        if (flags().cf) {
            push(0x32b97eu, 1);
            push(0x32b980u, gp()[esi]);
            push(0x32b981u, 0x32b986u);
            dispatch_(state_, 0x32f02cu, 0x32b981u);
            continue_after_classifier();
        } else {
            finish_locale();
        }
    }

    void finish_locale() {
        mark(0x32b988u);
        state_.set(eax, character(), 2, 0);
        finish(0x32b98bu, 0x32b98cu);
    }

    void push(Word site, Word value) {
        mark(site);
        state_.push(site, value);
    }

    void finish(Word restore, Word ret) {
        mark(restore);
        gp()[esi] = state_.pop();
        mark(ret);
        state_.pop();
    }
};

} // namespace halo2::native_campaign_cache_ascii_lowercase_tu15
