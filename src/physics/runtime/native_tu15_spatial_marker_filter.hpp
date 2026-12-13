#pragma once

#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

#include <cmath>

namespace halo2::native_tu15_spatial_marker_filter {

// 1A8850 selects rows matching three optional marker indices, the distance
// limit, and the vertical tolerance. A full single-result buffer can be
// replaced by a nearer row using the original retained comparison value.
template<bool Literal, class State>
void query(State &state) {
    using namespace native_object_tick_detail::boundary;
    using native_object_tick_detail::sx16;
    using physics_step_detail::ext;
    using physics_step_detail::f;
    using physics_step_detail::sub;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &x = state.xmm;
    const auto push = [&](std::uint32_t pc, std::uint32_t value) {
        p.at(pc);
        native_crt_stack::push(state, pc, value);
    };
    const auto scalar = [&](std::uint32_t pc, std::uint32_t address) {
        return _mm_set_ss(f(p.read(pc, address, 4u)));
    };
    const auto search_field = [&](std::uint32_t parameter, std::uint32_t field,
                                  std::uint32_t load, std::uint32_t test_wildcard, std::uint32_t wildcard_branch,
                                  std::uint32_t compare, std::uint32_t unequal_branch) {
        state.set(ecx, p.read(load, g[esp] + parameter, 2u), 2u);
        p.at(test_wildcard); p.flags.minus(g[ecx] & 0xffffu, 0xffffu, 2u);
        p.at(wildcard_branch);
        if (p.flags.zf) return true;
        p.flags.minus(g[ecx] & 0xffffu, p.read(compare, g[esi] + field, 2u), 2u);
        p.at(unequal_branch);
        return p.flags.zf;
    };

    p.at(0x1a8850u); g[esp] = p.flags.minus(g[esp], 12u, 4u);
    p.at(0x1a8853u); x[3] = _mm_setzero_ps();
    push(0x1a8856u, g[ebx]);
    g[ebx] = p.read(0x1a8857u, 0x4ecc20u, 4u);
    g[ecx] = p.read(0x1a885du, g[ebx] + 0x118u, 4u);
    push(0x1a8863u, g[ebp]);
    g[ebp] = p.read(0x1a8864u, g[esp] + 0x18u, 4u);
    push(0x1a8868u, g[edi]);
    p.at(0x1a8869u); g[edi] = p.flags.logic(0u, 4u);
    p.at(0x1a886bu); g[eax] = p.flags.logic(0u, 4u);
    p.at(0x1a886du); p.flags.minus(g[ecx], g[edi], 4u);
    p.at(0x1a886fu); x[5] = x[4];
    p.at(0x1a8872u); x[5] = _mm_mul_ss(x[5], x[4]);
    p.at(0x1a8876u); x[6] = x[3];
    p.store(0x1a8879u, g[esp] + 0x1cu, 4u, g[edi]);
    p.at(0x1a887du);
    if (!p.flags.zf && p.flags.sf == p.flags.of) {
        push(0x1a8883u, g[esi]);
        p.at(0x1a8884u);
        const auto within_range = [&] {
            p.at(0x1a88dcu); p.test32(g[ebp]);
            p.at(0x1a88deu); x[0] = x[3];
            p.at(0x1a88e1u);
            if (p.flags.zf) return true;
            g[ecx] = p.read(0x1a88e7u, g[ebx] + 0x11cu, 4u);
            x[1] = scalar(0x1a88edu, g[ebp]);
            x[2] = scalar(0x1a88f2u, g[ebp] + 4u);
            x[0] = scalar(0x1a88f7u, g[ebp] + 8u);
            p.at(0x1a88fcu); g[ecx] = p.flags.plus(g[ecx], g[edx], 4u);
            p.at(0x1a88feu); p.flags.scalar_compare(x[4], x[3], false);
            g[edx] = p.read(0x1a8901u, g[ecx], 4u);
            p.store(0x1a8903u, g[esp] + 0x10u, 4u, g[edx]);
            g[edx] = p.read(0x1a8907u, g[ecx] + 4u, 4u);
            x[1] = _mm_sub_ss(x[1], scalar(0x1a890au, g[esp] + 0x10u));
            g[ecx] = p.read(0x1a8910u, g[ecx] + 8u, 4u);
            p.at(0x1a8913u); x[7] = x[1];
            p.at(0x1a8916u); x[7] = _mm_mul_ss(x[7], x[1]);
            p.store(0x1a891au, g[esp] + 0x14u, 4u, g[edx]);
            x[2] = _mm_sub_ss(x[2], scalar(0x1a891eu, g[esp] + 0x14u));
            p.store(0x1a8924u, g[esp] + 0x18u, 4u, g[ecx]);
            x[0] = _mm_sub_ss(x[0], scalar(0x1a8928u, g[esp] + 0x18u));
            p.at(0x1a892eu); x[0] = _mm_mul_ss(x[0], x[0]);
            p.at(0x1a8932u); x[1] = x[2];
            p.at(0x1a8935u); x[0] = _mm_add_ss(x[0], x[7]);
            p.at(0x1a8939u); x[1] = _mm_mul_ss(x[1], x[2]);
            p.at(0x1a893du); x[0] = _mm_add_ss(x[0], x[1]);
            p.at(0x1a8941u);
            if (!p.flags.cf) {
                p.at(0x1a8943u); p.flags.scalar_compare(x[0], x[5], false);
                p.at(0x1a8946u);
                if (!p.flags.cf && !p.flags.zf) return false;
            }
            x[1] = scalar(0x1a8948u, g[esp] + 0x24u);
            p.at(0x1a894eu); p.flags.scalar_compare(x[1], x[3], false);
            p.at(0x1a8951u);
            if (p.flags.cf || p.flags.zf) return true;
            auto &fp = state.fp;
            fp.push(ext(f(p.read(0x1a8953u, g[esi] + 8u, 4u))));
            fp.st(0) = sub(fp.st(0), ext(f(p.read(0x1a8956u, g[ebp] + 8u, 4u))));
            p.at(0x1a8959u); fp.st(0) = std::fabs(fp.st(0));
            fp.push(ext(f(p.read(0x1a895bu, g[esp] + 0x24u, 4u))));
            p.at(0x1a895fu); std::swap(fp.st(0), fp.st(1));
            p.at(0x1a8961u); state.compare_and_pop(fp.st(1));
            p.at(0x1a8963u); fp.pop();
            p.at(0x1a8965u);
            return p.flags.cf || p.flags.zf;
        };

        do {
            g[esi] = p.read(0x1a8890u, g[ebx] + 0x11cu, 4u);
            state.set(ecx, p.read(0x1a8896u, g[esp] + 0x28u, 2u), 2u);
            p.at(0x1a889bu); g[edx] = g[edi];
            p.at(0x1a889du); g[edx] = p.flags.shift(g[edx], 5u, 4u);
            p.at(0x1a88a0u); g[esi] = p.flags.plus(g[esi], g[edx], 4u);
            p.at(0x1a88a2u); p.flags.minus(g[ecx] & 0xffffu, 0xffffu, 2u);
            p.at(0x1a88a6u);
            bool matches = p.flags.zf;
            if (!matches) {
                p.flags.minus(g[ecx] & 0xffffu, p.read(0x1a88a8u, g[esi] + 0x10u, 2u), 2u);
                p.at(0x1a88acu);
                matches = p.flags.zf;
            }
            if (matches &&
                search_field(0x2cu, 0x12u, 0x1a88b2u, 0x1a88b7u, 0x1a88bbu, 0x1a88bdu, 0x1a88c1u) &&
                search_field(0x30u, 0x14u, 0x1a88c7u, 0x1a88ccu, 0x1a88d0u, 0x1a88d2u, 0x1a88d6u) &&
                within_range()) {
                p.flags.minus(g[eax], p.read(0x1a8967u, g[esp] + 0x34u, 4u), 4u);
                p.at(0x1a896bu);
                if (p.flags.sf != p.flags.of) {
                    g[edx] = p.read(0x1a896du, g[esp] + 0x38u, 4u);
                    p.store(0x1a8971u, g[edx] + g[eax] * 4u, 4u, g[edi]);
                    p.at(0x1a8974u); g[eax] = p.flags.increment(g[eax], 4u, false);
                    p.at(0x1a8975u);
                } else {
                    p.at(0x1a8977u); p.flags.minus(g[eax], 1u, 4u);
                    p.at(0x1a897au);
                    if (p.flags.zf) {
                        p.at(0x1a897cu); p.flags.scalar_compare(x[6], x[0], false);
                        p.at(0x1a897fu);
                        if (!p.flags.cf && !p.flags.zf) {
                            g[ecx] = p.read(0x1a8981u, g[esp] + 0x38u, 4u);
                            p.store(0x1a8985u, g[ecx], 4u, g[edi]);
                            p.at(0x1a8987u); x[6] = x[0];
                        }
                    }
                }
            }
            g[ecx] = p.read(0x1a898au, g[esp] + 0x20u, 4u);
            p.at(0x1a898eu); g[ecx] = p.flags.increment(g[ecx], 4u, false);
            p.at(0x1a898fu); g[edi] = sx16(g[ecx]);
            p.store(0x1a8992u, g[esp] + 0x20u, 4u, g[ecx]);
            p.flags.minus(g[edi], p.read(0x1a8996u, g[ebx] + 0x118u, 4u), 4u);
            p.at(0x1a899cu);
        } while (p.flags.sf != p.flags.of);
        g[esi] = p.pop(0x1a89a2u);
    }
    g[edi] = p.pop(0x1a89a3u);
    g[ebp] = p.pop(0x1a89a4u);
    g[ebx] = p.pop(0x1a89a5u);
    p.at(0x1a89a6u); g[esp] = p.flags.plus(g[esp], 12u, 4u);
    p.ret(0x1a89a9u, 28u);
}

} // namespace halo2::native_tu15_spatial_marker_filter
