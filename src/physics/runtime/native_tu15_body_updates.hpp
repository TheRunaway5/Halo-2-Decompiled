#pragma once

#include "physics/runtime/native_tu15_body_velocity_frame.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_scalar_sse.hpp"
#include <cstdlib>

namespace halo2::native_body_updates {
using namespace physics_world_runtime_detail;
using Word = std::uint32_t;

inline bool admitted(SourcePhysicsContactImage image) {
    static const bool reference = std::getenv("HALO2_REFERENCE_BODY_UPDATES") != nullptr;
    return image == SourcePhysicsContactImage::TitleUpdate15 && !reference;
}

// 2E5760: normalize all four components by the length of XYZ. The source
// and destination may be the same. Read W for the original x87 test only
// after both writes. All temporary spills are visible to source observers.
template<class State, class Estimate> void normalize(State &s, Estimate estimate) {
    using native_scalar_sse::add_scalar;
    using native_scalar_sse::mul_scalar;
    using native_tu15_leaves::ordered_mul_ps;
    auto &x = s.xmm;
    auto &in = s.gp[1], &out = s.gp[2], &sp = s.gp[4], &bp = s.gp[5];
    auto &flags = s.flags;
    auto at = [&](Word site) { s.instruction_literal(site); };
    const auto spill = [&](Word site, Word address, Word value) {
        at(site);
        w(s.memory, s.observe, site, address, 4, value);
    };
    const auto store = [&](Word site, Word address, __m128 value) {
        at(site);
        vw(s.memory, s.observe, site, address, value);
    };
    at(0x2e5760u); s.push(0x2e5760u, bp);
    at(0x2e5761u); bp = sp;
    at(0x2e5763u); sp = flags.logic(sp & 0xfffffff0u, 4);
    at(0x2e5766u); sp = flags.minus(sp, 0x20u, 4);
    at(0x2e5769u); x[1] = v(s.memory, in);
    at(0x2e576cu); out = r(s.memory, bp + 8, 4);

    at(0x2e576fu); x[0] = x[1];
    at(0x2e5772u); x[0] = ordered_mul_ps(x[0], x[1]);
    at(0x2e5775u); x[2] = x[0];
    at(0x2e5778u); x[2] = _mm_shuffle_ps(x[2], x[0], 0x55);
    at(0x2e577cu); x[2] = add_scalar(x[2], x[0]);
    at(0x2e5780u); x[3] = x[0];
    at(0x2e5783u); x[3] = _mm_shuffle_ps(x[3], x[0], 0xaa);
    at(0x2e5787u); x[0] = x[3];
    at(0x2e578au); x[0] = add_scalar(x[0], x[2]);

    // The original estimate service owns the reciprocal approximation.
    // Preserve the intermediate precision and destination lanes of refinement.
    store(0x2e578eu, sp + 16, x[0]);
    at(0x2e5793u);
    const auto bits = estimate(s, u(_mm_cvtss_f32(x[0])));
    x[2] = _mm_move_ss(x[2], _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(bits))));
    spill(0x2e5797u, sp + 16, u(_mm_cvtss_f32(x[2])));
    at(0x2e579du); x[2] = v(s.memory, sp + 16);
    at(0x2e57a2u); x[0] = mul_scalar(x[0], x[2]);
    at(0x2e57a6u); x[0] = mul_scalar(x[0], x[2]);
    spill(0x2e57aau, sp + 12, 0x40400000u);
    at(0x2e57b2u); x[3] = _mm_set_ss(f(r(s.memory, sp + 12, 4)));
    at(0x2e57b8u); x[3] = _mm_sub_ss(x[3], x[0]);
    spill(0x2e57bcu, sp + 12, 0x3f000000u);
    at(0x2e57c4u); x[0] = _mm_set_ss(f(r(s.memory, sp + 12, 4)));
    at(0x2e57cau); x[0] = mul_scalar(x[0], x[2]);
    at(0x2e57ceu); x[0] = mul_scalar(x[0], x[3]);
    at(0x2e57d2u); x[2] = x[0];
    at(0x2e57d5u); x[2] = _mm_shuffle_ps(x[2], x[0], 0);
    store(0x2e57d9u, out, x[1]);
    at(0x2e57dcu); x[0] = x[2];
    at(0x2e57dfu); x[0] = ordered_mul_ps(x[0], x[1]);
    store(0x2e57e2u, out, x[0]);

    at(0x2e57e5u); s.fp.push(ext(f(r(s.memory, in + 12, 4))));
    s.fp.status &= ~0x200u;
    at(0x2e57e8u); s.fp.comparison(ext(f(r(s.memory, 0x46a0e8u, 4))), 1);
    at(0x2e57eeu); s.set(0, s.fp.word(), 2);
    at(0x2e57f0u); flags.logic(s.reg(0, 1, 8) & 5u, 1);
    at(0x2e57f3u);
    if (!flags.pf) {
        at(0x2e57f5u); x[1] = v(s.memory, 0x461960u);
        at(0x2e57fcu); x[0] = _mm_xor_ps(x[0], x[1]);
        store(0x2e57ffu, out, x[0]);
    }
    at(0x2e5802u); sp = bp;
    at(0x2e5804u); bp = s.pop();
    at(0x2e5805u); s.pop(); sp += 4;
}

// 2E5F00 forwards a three-argument request to the live component. Load the
// virtual slot after staging the arguments and honor the child's returned ESI.
template<class State, class Dispatch> void forward(State &s, Dispatch dispatch) {
    auto &ax = s.gp[0], &cx = s.gp[1], &dx = s.gp[2], &sp = s.gp[4], &src = s.gp[6];
    auto at = [&](Word site) { s.instruction_literal(site); };
    at(0x2e5f00u); dx = r(s.memory, sp + 12, 4);
    at(0x2e5f04u); cx = r(s.memory, cx + 0x30, 4);
    at(0x2e5f07u); ax = r(s.memory, cx, 4);
    at(0x2e5f09u); s.push(0x2e5f09u, src);
    at(0x2e5f0au); src = r(s.memory, sp + 8, 4);
    at(0x2e5f0eu); s.push(0x2e5f0eu, dx);
    at(0x2e5f0fu); dx = r(s.memory, sp + 16, 4);
    at(0x2e5f13u); s.push(0x2e5f13u, dx);
    at(0x2e5f14u); s.push(0x2e5f14u, src);
    at(0x2e5f15u);
    const auto target = r(s.memory, ax + 0x20, 4);
    s.push(0x2e5f15u, 0x2e5f18u);
    dispatch(s, target, 0x2e5f15u, false);
    at(0x2e5f18u); ax = src;
    at(0x2e5f1au); src = s.pop();
    at(0x2e5f1bu); s.pop(); sp += 12;
}
} // namespace halo2::native_body_updates
