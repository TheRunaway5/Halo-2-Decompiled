#pragma once

#include "physics/runtime/physics_step_internal.hpp"

namespace halo2::native_campaign_cache_classification_tu15 {

// 1A4320 classifies the requested authored path before the cache loader runs.
// A registered header takes precedence over the three other path sources.
template<class State, class Dispatch>
class CacheClassification {
public:
    CacheClassification(State &state, Dispatch &dispatch) : state_(state), dispatch_(dispatch) {}

    void run() {
        mark(0x1a4320u);
        gp()[esp] = flags().minus(gp()[esp], 0x100u, 4);
        push(0x1a4326u, gp()[ebx]);
        push(0x1a4327u, gp()[edi]);
        mark(0x1a4328u);
        gp()[edi] = gp()[eax];
        mark(0x1a432au);
        gp()[ebx] = gp()[esp] + 8u;
        mark(0x1a432eu);
        physics_step_detail::w(state_.memory, state_.observe, 0x1a432eu, gp()[esp] + 8u, 1, 0);
        call(0x1a4333u, 0x1a51d0u, 0x1a4338u);
        after_normalization();
    }

    void after_normalization() {
        mark(0x1a4338u);
        gp()[eax] = gp()[esp] + 8u;
        call(0x1a433cu, 0x1a4e80u, 0x1a4341u);
        after_registry();
    }

    void after_registry() {
        if (found(0x1a4341u, 0x1a4344u)) {
            finish_class(0x1a4346u, 3);
            return;
        }
        mark(0x1a4354u);
        gp()[ecx] = gp()[edi];
        call(0x1a4356u, 0x1a4470u, 0x1a435bu);
        after_secondary();
    }

    void after_secondary() {
        mark(0x1a435bu);
        flags().logic(gp()[eax], 4);
        mark(0x1a435du);
        if (!flags().zf) {
            mark(0x1a435fu);
            flags().minus(physics_step_detail::r(state_.memory, gp()[eax] + 0x104u, 4), 3, 4);
            mark(0x1a4366u);
            if (flags().sf == flags().of) {
                finish_class(0x1a4368u, 4);
                return;
            }
        }
        mark(0x1a4376u);
        gp()[eax] = gp()[edi];
        call(0x1a4378u, 0x1a4240u, 0x1a437du);
        after_first_alternate();
    }

    void after_first_alternate() {
        if (found(0x1a437du, 0x1a4380u)) {
            finish_class(0x1a4382u, 2);
            return;
        }
        mark(0x1a4390u);
        gp()[eax] = gp()[edi];
        call(0x1a4392u, 0x1a42a0u, 0x1a4397u);
        after_second_alternate();
    }

    void after_second_alternate() {
        mark(0x1a4397u);
        gp()[ecx] = flags().logic(0, 4);
        mark(0x1a4399u);
        flags().minus(gp()[eax], 0xffffffffu, 4);
        mark(0x1a439cu);
        gp()[ecx] = unsigned(!flags().zf);
        pop(0x1a439fu, edi);
        pop(0x1a43a0u, ebx);
        mark(0x1a43a1u);
        gp()[eax] = gp()[ecx];
        finish(0x1a43a3u);
    }

private:
    using Word = std::uint32_t;
    enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    State &state_;
    Dispatch &dispatch_;

    auto &gp() { return state_.gp; }
    auto &flags() { return state_.flags; }
    void mark(Word site) { state_.instruction_literal(site); }
    void push(Word site, Word value) { mark(site); state_.push(site, value); }
    void pop(Word site, Register reg) { mark(site); gp()[reg] = state_.pop(); }
    void call(Word site, Word owner, Word next) {
        push(site, next);
        dispatch_(state_, owner, site);
    }
    bool found(Word test, Word branch) {
        mark(test);
        flags().minus(gp()[eax], 0xffffffffu, 4);
        mark(branch);
        return !flags().zf;
    }
    void finish_class(Word site, Word result) {
        pop(site, edi);
        mark(site + 1);
        gp()[eax] = result;
        pop(site + 6, ebx);
        finish(site + 7);
    }
    void finish(Word site) {
        mark(site);
        gp()[esp] = flags().plus(gp()[esp], 0x100u, 4);
        mark(site + 6);
        state_.pop();
    }
};

} // namespace halo2::native_campaign_cache_classification_tu15
