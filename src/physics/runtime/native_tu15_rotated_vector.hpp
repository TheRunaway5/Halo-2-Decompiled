#pragma once

#include "physics/runtime/native_tu15_motion_call.hpp"
#include "physics/runtime/native_tu15_packed_sse.hpp"
#include "physics/runtime/native_tu15_scalar_sse.hpp"

namespace halo2::native_object_motion_tail::transform {
// 2E5810 rotates v by (q,w). The first store of (2w²-1)v precedes
// the load of q.xyz, even when ECX aliases the quaternion. The dot
// and cross terms use the rounded stack spills and all four SSE lanes.
template<class Frame>
void rotate_components(Frame &frame) {
    using native_scalar_sse::add_scalar;
    namespace packed_math = native_packed_sse;
    auto &x = frame.s.xmm;
    auto &fp = frame.s.fp;
    auto &gp = frame.gp;
    frame.extend(0x2e5822, gp[eax] + 12);
    gp[edx] = gp[esp] + 12;
    frame.at(0x2e5829);
    fp.push(fp.st(0));
    fp.st(0) = physics_step_detail::mul(fp.st(0), fp.st(1));
    fp.st(0) = physics_step_detail::add(fp.st(0), fp.st(0));
    const auto one = physics_step_detail::ext(std::bit_cast<float>(frame.load(0x2e582f, 0x46a0d0)));
    fp.st(0) = physics_step_detail::sub(fp.st(0), one);
    frame.save_fp(0x2e5835, 12);
    fp.pop();
    x[0] = frame.scalar(0x2e5839, gp[edx]);
    x[2] = packed_math::multiply(_mm_shuffle_ps(x[0], x[0], 0), x[1]);
    frame.store_vector(0x2e5849, gp[ecx], x[2]);
    x[0] = frame.read_vector(0x2e584c, gp[eax]);
    frame.store_vector(0x2e584f, gp[esp] + 16, x[0]);
    frame.save(0x2e5854, 28, 0);
    x[3] = frame.read_vector(0x2e585c, gp[esp] + 16);
    x[0] = packed_math::multiply(x[3], x[1]);
    x[4] = add_scalar(_mm_shuffle_ps(x[0], x[0], 0x55), x[0]);
    x[5] = add_scalar(_mm_shuffle_ps(x[0], x[0], 0xaa), x[4]);
    frame.write_scalar(0x2e587d, gp[edx], x[5]);
    frame.extend(0x2e5881, gp[edx]);
    fp.st(0) = physics_step_detail::add(fp.st(0), fp.st(0));
    x[5] = _mm_shuffle_ps(x[1], x[1], 0xc9);
    x[6] = x[3];
    frame.save_fp(0x2e5891, 12);
    fp.pop();
    x[0] = frame.scalar(0x2e5895, gp[edx]);
    x[6] = packed_math::multiply(_mm_shuffle_ps(x[6], x[3], 0xd2), x[5]);
    fp.st(0) = physics_step_detail::add(fp.st(0), fp.st(0));
    x[5] = _mm_shuffle_ps(x[1], x[1], 0xd2);
    x[1] = x[3];
    frame.save_fp(0x2e58ae, 12);
    fp.pop();
    x[4] = frame.scalar(0x2e58b2, gp[edx]);
    x[1] = packed_math::multiply(_mm_shuffle_ps(x[1], x[3], 0xc9), x[5]);
    x[1] = packed_math::subtract(x[1], x[6]);
    x[5] = packed_math::multiply(_mm_shuffle_ps(x[4], x[4], 0), x[1]);
    x[1] = packed_math::multiply(_mm_shuffle_ps(x[0], x[0], 0), x[3]);
    x[2] = packed_math::add(packed_math::add(x[2], x[1]), x[5]);
    frame.store_vector(0x2e58dc, gp[ecx], x[2]);
}
} // namespace halo2::native_object_motion_tail::transform
