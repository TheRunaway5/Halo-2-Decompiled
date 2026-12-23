#pragma once

#include "physics/runtime/native_tu15_observed_contact_frame.hpp"
#include <cstdlib>

namespace halo2::native_object_queries {
using namespace native_tu15_contact;

inline bool admitted(SourcePhysicsContactImage image) {
    static const bool reference = std::getenv("HALO2_REFERENCE_OBJECT_QUERIES") != nullptr;
    return !reference && image == SourcePhysicsContactImage::TitleUpdate15;
}

// These eight TU1.5 entries have no arguments or children. The constant
// in 1CB030 is an OR, so that one also updates the arithmetic flags.
constexpr Word result_for(Word entry) {
    switch (entry) {
    case 0x0ad740: return 1;
    case 0x31d520: return 2;
    case 0x31e2f0: return 3;
    case 0x2e8cf0: return 4;
    case 0x31dd70: return 5;
    case 0x31edf0: return 6;
    case 0x31ede0: return 7;
    case 0x1cb030: return ~0u;
    default: return 0;
    }
}

template<class State> void fixed_register_result(State &s, Word site, Word value) {
    s.instruction_literal(site);
    s.gp[0] = value == ~0u ? s.flags.logic(~0u, 4) : value;
    s.instruction_literal(site + (value == ~0u ? 3u : 5u));
}

template<class State> void fixed_result(State &s, Word site, Word value) {
    fixed_register_result(s, site, value);
    s.pop();
}

// A required owner has already serialized the outer state. Keep the same
// entry load, FP controls, instruction delivery and exceptional exit as
// both of the original live-support and multiplayer engine providers.
inline void required_result(M &memory, SourcePhysicsContactRuntimeAbi &abi, FP fp,
                            const SourcePhysicsContactRuntimeServices &services, const O &observe,
                            Word entry, Word value) {
    physics_step_detail::FpScope scope(fp);
    WorldState state(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    state.load(abi);
    try {
        fixed_result(state, entry, value);
    } catch (...) {
        abi = state.save();
        throw;
    }
    abi = state.save();
}

template<class State> struct Fixed {
    State &s;
    template<Word Original, Word Actual> void run() {
        static_assert(result_for(Actual));
        fixed_result(s, s.selected_observation_pcs ? Actual : Original, result_for(Actual));
    }
};

template<class State, Word Delta> struct Query : Frame<State, Delta> {
    using Base = Frame<State, Delta>;
    using Base::s;
    using Base::gp;
    using Base::pc;
    using Base::at;
    using Base::push;
    using Base::pop;
    using Base::read;
    using Base::store;
    using Base::finish;
    using Base::flags;
    Word &a = gp[0], &c = gp[1], &d = gp[2], &sp = gp[4], &si = gp[6];

    void endpoint() {
        a = read(0x2e7e10, sp + 4);
        at(0x2e7e14); s.xmm[0] = v(s.memory, c + 32);
        at(0x2e7e18); vw(s.memory, s.observe, pc(0x2e7e18), a, s.xmm[0]);
        finish(0x2e7e1b, 4);
    }
    void member() {
        a = read(0x316200, c + 0x250);
        finish(0x316206, 0);
    }
    template<class Dispatch> void child(Dispatch &dispatch) {
        c = read(0x2e5da0, c + 0x30);
        a = read(0x2e5da3, c);
        const auto target = read(0x2e5da5, a + 0x38);
        dispatch(s, target, 0x2e22a5, true);
    }

    // Select either the instance material table or the global material
    // table. The last path returns the default word read before the branch.
    void material() {
        c = read(0x1f66d0, d + 28);
        at(0x1f66d3); flags.minus(c, ~0u, 4);
        push(0x1f66d6, si);
        s.set(6, read(0x1f66d7, 0x55d728, 2), 2, 0);
        at(0x1f66de);
        if (!flags.zf) {
            si = read(0x1f66e0, 0x4f0414);
            at(0x1f66e6); c = flags.logic(c & 0xffffu, 4);
            at(0x1f66ec); c = flags.shift(c, 4, 4);
            si = read(0x1f66ef, c + si + 8);
            c = Word(std::int16_t(read(0x1f66f3, d + 24, 2)));
            d = read(0x1f66f7, si + 0x5c);
            at(0x1f66fa); c *= 5;
            s.set(1, read(0x1f66fd, d + 4 * c + 16, 2), 2, 0);
            store(0x1f6702, a, 2, c & 0xffffu);
            pop(0x1f6705, 6);
            finish(0x1f6706, 0);
            return;
        }
        s.set(2, read(0x1f6707, d + 24, 2), 2, 0);
        at(0x1f670b); flags.minus(d & 0xffffu, 0xffffu, 2);
        at(0x1f670f);
        if (!flags.zf) {
            at(0x1f6711); c = Word(std::int16_t(d));
            d = read(0x1f6714, 0x4ecc18);
            d = read(0x1f671a, d + 16);
            at(0x1f671d); c *= 5;
            s.set(1, read(0x1f6720, d + 4 * c + 8, 2), 2, 0);
            store(0x1f6725, a, 2, c & 0xffffu);
            pop(0x1f6728, 6);
            finish(0x1f6729, 0);
        } else {
            store(0x1f672a, a, 2, si & 0xffffu);
            pop(0x1f672d, 6);
            finish(0x1f672e, 0);
        }
    }
    void property() {
        d = read(0x1d7530, c + 0x34);
        push(0x1d7533, si);
        at(0x1d7534); a = flags.logic(0, 4);
        at(0x1d7536); flags.logic(d, 4);
        at(0x1d7538);
        if (!flags.zf && flags.sf == flags.of) {
            si = read(0x1d753a, c + 0x30);
            at(0x1d753d); c = si;
            at(0x1d753f);
            do {
                flags.minus(read(0x1d7540, c), 0x2001, 4);
                at(0x1d7546);
                if (flags.zf) {
                    a = read(0x1d7554, si + 8 * a + 4);
                    pop(0x1d7558, 6);
                    finish(0x1d7559, 0);
                    return;
                }
                at(0x1d7548); a = flags.increment(a, 4, false);
                at(0x1d7549); c = flags.plus(c, 8, 4);
                at(0x1d754c); flags.minus(a, d, 4);
                at(0x1d754e);
            } while (flags.sf != flags.of);
        }
        at(0x1d7550); a = flags.logic(0, 4);
        pop(0x1d7552, 6);
        finish(0x1d7553, 0);
    }
    // Return the original top entry even when trailing holes are trimmed.
    void top_entry() {
        c = read(0x22dd90, 0x50ec10);
        at(0x22dd96); d = flags.logic(~0u, 4);
        at(0x22dd99); flags.minus(c, d, 4);
        at(0x22dd9b); a = d;
        at(0x22dd9d);
        if (!flags.zf) {
            at(0x22dd9f); flags.logic(c, 4);
            a = read(0x22dda1, 0x50ec14 + 4 * c);
            at(0x22dda8);
            if (flags.sf == flags.of) {
                at(0x22ddaa);
                do {
                    flags.minus(read(0x22ddb0, 0x50ec14 + 4 * c), d, 4);
                    at(0x22ddb7); if (!flags.zf) break;
                    at(0x22ddb9); c = flags.increment(c, 4, true);
                    store(0x22ddba, 0x50ec10, 4, c);
                    at(0x22ddc0);
                } while (!flags.sf);
            }
        }
        finish(0x22ddc2, 0);
    }
};

template<class T> using End = Query<T, 0x3ab0u>;
template<class T> using Field = Query<T, 0x3b10u>;
template<class T> using Child = Query<T, 0x3b00u>;
template<class T> using Material = Query<T, 0x48f0u>;
template<class T> using Property = Query<T, 0x48c0u>;
template<class T> using Top = Query<T, 0x4900u>;
} // namespace halo2::native_object_queries
