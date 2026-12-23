#pragma once

#include "physics/runtime/native_tu15_frame_camera_command_validate.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_camera_command_validate {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{}, invalid{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame camera command validate: calls=%llu direct=%llu policy=%llu invalid=%llu\n",
            calls, direct, policy, invalid);
    }
};
inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts counts;
    return &counts;
}
inline bool reference() {
    static const bool disabled = [] {
        for (const auto *key : {
                "HALO2_REFERENCE_FRAME_CAMERA_COMMAND_VALIDATE", "HALO2_REFERENCE_CAMERA_COMMAND_VALIDATE",
                "HALO2_REFERENCE_DIRECTOR_AIM", "HALO2_VERIFY_DIRECTOR_AIM",
                "HALO2_REFERENCE_FRAME_WORDS", "HALO2_REFERENCE_WRITE_DISPATCH",
                "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES", "HALO2_REFERENCE_SCALAR_STACK_POPS",
                "HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS", "HALO2_REFERENCE_SCOPED_ACCESS",
                "HALO2_REFERENCE_EMPTY_FP_TRANSFER", "HALO2_REFERENCE_SCALAR_VECTOR_READS",
                "HALO2_REFERENCE_DIRECT_WRITE_FUSION", "HALO2_REFERENCE_WARM_SCALAR_STORE",
                "HALO2_CENSUS_NATIVE_BRIDGES", "HALO2_LIVE_DISPATCH_STATS"})
            if (std::getenv(key)) return true;
        return native_motion_transfer::reference();
    }();
    return disabled;
}

template<class World> class Scope {
    const Owner owner_;
    const Services &live_;
    const World &world_;
    const Provider *previous_ = Provider::current;
    const Provider provider_{this, [](const void *p, State &s, Request r) {
        return static_cast<const Scope *>(p)->invoke(s, r);
    }};
    bool try_u8(Word addr, Word &out) const {
        const auto v = owner_.bank.try_read_view(addr, 1u);
        if (!v) return false;
        out = std::to_integer<Word>((*v)[0]);
        return true;
    }
    bool try_u32(Word addr, Word &out) const {
        if (addr > 0xffffffffu - 3u) return false;
        const auto v = owner_.bank.try_read_view(addr, 4u);
        if (!v) return false;
        std::memcpy(&out, v->data(), 4u);
        return true;
    }
    static bool x87_abs_lt(float val, float eps) {
        long double a = std::fabs(static_cast<long double>(val));
        long double b = static_cast<long double>(eps);
        // matches: fld val; fabs; fld eps; fcomip st(1); jbe fail -> passes iff eps > fabs(val)
        return b > a;
    }
    static bool check_unit_vec(const float v[3], float one, float eps) {
        __m128 x0 = _mm_set_ss(v[0]);
        __m128 x1 = _mm_set_ss(v[2]);
        __m128 x2 = _mm_set_ss(v[1]);
        __m128 x3 = _mm_mul_ss(x2, x2);
        x0 = _mm_add_ss(_mm_mul_ss(x0, x0), x3);
        x0 = _mm_add_ss(x0, _mm_mul_ss(x1, x1));
        x0 = _mm_sub_ss(x0, _mm_set_ss(one));
        const Word bits = physics_step_detail::u(_mm_cvtss_f32(x0));
        if ((bits & 0x7f800000u) == 0x7f800000u) return false;
        return x87_abs_lt(_mm_cvtss_f32(x0), eps);
    }
    static bool check_finite_range(float val, float lo, float hi) {
        const Word bits = physics_step_detail::u(val);
        if ((bits & 0x7f800000u) == 0x7f800000u) return false;
        physics_world_runtime_detail::Flags fl{};
        __m128 x0 = _mm_set_ss(val);
        fl.scalar_compare(x0, _mm_set_ss(lo), false);
        if (fl.cf) return false;
        fl.scalar_compare(_mm_set_ss(hi), x0, false);
        if (fl.cf) return false;
        return true;
    }
    static void exec_aa200(State &s) {
        using namespace physics_step_detail;
        s.gp[4] = s.flags.minus(s.gp[4], 8u, 4);
        s.xmm[2] = _mm_set_ss(f(r(s.memory, s.gp[0] + 4u, 4)));
        s.xmm[1] = _mm_set_ss(f(r(s.memory, s.gp[0] + 8u, 4)));
        s.xmm[0] = _mm_set_ss(f(r(s.memory, s.gp[0], 4)));
        s.xmm[3] = _mm_mul_ss(s.xmm[2], s.xmm[2]);
        s.xmm[0] = _mm_mul_ss(s.xmm[0], s.xmm[0]);
        s.xmm[0] = _mm_add_ss(s.xmm[0], s.xmm[3]);
        s.xmm[2] = _mm_mul_ss(s.xmm[1], s.xmm[1]);
        s.xmm[0] = _mm_add_ss(s.xmm[0], s.xmm[2]);
        s.xmm[0] = _mm_sub_ss(s.xmm[0], _mm_set_ss(f(r(s.memory, 0x46a0d0u, 4))));
        w(s.memory, s.observe, 0xaa233u, s.gp[4], 4, u(_mm_cvtss_f32(s.xmm[0])));
        s.gp[0] = r(s.memory, s.gp[4], 4);
        s.gp[0] = s.flags.logic(s.gp[0] & 0x7f800000u, 4);
        s.flags.minus(s.gp[0], 0x7f800000u, 4);
        w(s.memory, s.observe, 0xaa245u, s.gp[4] + 4u, 4, u(_mm_cvtss_f32(s.xmm[0])));
        if (!s.flags.zf) {
            s.fp.push(ext(f(r(s.memory, s.gp[4] + 4u, 4))));
            s.fp.status &= ~0x200u;
            s.fp.st(0) = std::fabs(s.fp.st(0));
            s.fp.status &= ~0x200u;
            s.fp.push(ext(f(r(s.memory, 0x46a180u, 4))));
            s.fp.status &= ~0x200u;
            s.compare_and_pop(s.fp.st(1));
            s.fp.status &= ~0x200u;
            s.fp.pop();
            if (!s.flags.cf && !s.flags.zf) {
                s.gp[0] = 1u;
                s.gp[4] = s.flags.plus(s.gp[4], 8u, 4);
                s.pop();
                return;
            }
        }
        s.gp[0] = s.flags.logic(0u, 4);
        s.gp[4] = s.flags.plus(s.gp[4], 8u, 4);
        s.pop();
    }
    static void exec_aa270(State &s) {
        using namespace physics_step_detail;
        s.push(0xaa270u, s.gp[1]);
        s.xmm[0] = _mm_sub_ss(s.xmm[0], _mm_set_ss(f(r(s.memory, s.gp[4] + 8u, 4))));
        w(s.memory, s.observe, 0xaa277u, s.gp[4] + 8u, 4, u(_mm_cvtss_f32(s.xmm[0])));
        s.gp[0] = r(s.memory, s.gp[4] + 8u, 4);
        s.gp[0] = s.flags.logic(s.gp[0] & 0x7f800000u, 4);
        s.flags.minus(s.gp[0], 0x7f800000u, 4);
        w(s.memory, s.observe, 0xaa28bu, s.gp[4], 4, u(_mm_cvtss_f32(s.xmm[0])));
        if (!s.flags.zf) {
            s.fp.push(ext(f(r(s.memory, s.gp[4], 4))));
            s.fp.status &= ~0x200u;
            s.fp.st(0) = std::fabs(s.fp.st(0));
            s.fp.status &= ~0x200u;
            s.fp.push(ext(f(r(s.memory, 0x46a180u, 4))));
            s.fp.status &= ~0x200u;
            s.compare_and_pop(s.fp.st(1));
            s.fp.status &= ~0x200u;
            s.fp.pop();
            if (!s.flags.cf && !s.flags.zf) {
                s.gp[0] = 1u;
                s.gp[1] = s.pop();
                s.pop();
                s.gp[4] += 4u;
                return;
            }
        }
        s.gp[0] = s.flags.logic(0u, 4);
        s.gp[1] = s.pop();
        s.pop();
        s.gp[4] += 4u;
    }
    static void exec_b1720(State &s) {
        using namespace physics_step_detail;
        s.gp[4] = s.flags.minus(s.gp[4], 8u, 4);
        s.xmm[2] = _mm_set_ss(f(r(s.memory, s.gp[6] + 4u, 4)));
        s.xmm[1] = _mm_set_ss(f(r(s.memory, s.gp[6] + 8u, 4)));
        s.xmm[0] = _mm_set_ss(f(r(s.memory, s.gp[6], 4)));
        s.xmm[3] = _mm_mul_ss(s.xmm[2], s.xmm[2]);
        s.xmm[0] = _mm_mul_ss(s.xmm[0], s.xmm[0]);
        s.xmm[0] = _mm_add_ss(s.xmm[0], s.xmm[3]);
        s.xmm[2] = _mm_mul_ss(s.xmm[1], s.xmm[1]);
        s.xmm[0] = _mm_add_ss(s.xmm[0], s.xmm[2]);
        s.xmm[0] = _mm_sub_ss(s.xmm[0], _mm_set_ss(f(r(s.memory, 0x46a0d0u, 4))));
        w(s.memory, s.observe, 0xb1753u, s.gp[4], 4, u(_mm_cvtss_f32(s.xmm[0])));
        s.gp[0] = r(s.memory, s.gp[4], 4);
        s.gp[0] = s.flags.logic(s.gp[0] & 0x7f800000u, 4);
        s.flags.minus(s.gp[0], 0x7f800000u, 4);
        w(s.memory, s.observe, 0xb1765u, s.gp[4] + 4u, 4, u(_mm_cvtss_f32(s.xmm[0])));
        if (!s.flags.zf) {
            s.fp.push(ext(f(r(s.memory, s.gp[4] + 4u, 4))));
            s.fp.status &= ~0x200u;
            s.fp.st(0) = std::fabs(s.fp.st(0));
            s.fp.status &= ~0x200u;
            s.fp.push(ext(f(r(s.memory, 0x46a180u, 4))));
            s.fp.status &= ~0x200u;
            s.compare_and_pop(s.fp.st(1));
            s.fp.status &= ~0x200u;
            s.fp.pop();
            if (!s.flags.cf && !s.flags.zf) {
                s.gp[0] = s.gp[7];
                s.push(0xb1781u, 0xb1786u);
                exec_aa200(s);
                s.flags.logic(s.reg(0, 1, 0), 1);
                if (!s.flags.zf) {
                    s.xmm[0] = _mm_set_ss(f(r(s.memory, s.gp[7] + 8u, 4)));
                    s.xmm[0] = _mm_mul_ss(s.xmm[0], _mm_set_ss(f(r(s.memory, s.gp[6] + 8u, 4))));
                    s.xmm[1] = _mm_set_ss(f(r(s.memory, s.gp[7] + 4u, 4)));
                    s.xmm[1] = _mm_mul_ss(s.xmm[1], _mm_set_ss(f(r(s.memory, s.gp[6] + 4u, 4))));
                    s.xmm[0] = _mm_add_ss(s.xmm[0], s.xmm[1]);
                    s.xmm[1] = _mm_set_ss(f(r(s.memory, s.gp[6], 4)));
                    s.xmm[1] = _mm_mul_ss(s.xmm[1], _mm_set_ss(f(r(s.memory, s.gp[7], 4))));
                    s.push(0xb17aau, 0u);
                    s.xmm[0] = _mm_add_ss(s.xmm[0], s.xmm[1]);
                    s.push(0xb17b0u, 0xb17b5u);
                    exec_aa270(s);
                    s.flags.logic(s.reg(0, 1, 0), 1);
                    if (!s.flags.zf) {
                        s.gp[0] = 1u;
                        s.gp[4] = s.flags.plus(s.gp[4], 8u, 4);
                        s.pop();
                        return;
                    }
                }
            }
        }
        s.gp[0] = s.flags.logic(0u, 4);
        s.gp[4] = s.flags.plus(s.gp[4], 8u, 4);
        s.pop();
    }
    static void exec_1751b0(State &s) {
        using namespace physics_step_detail;
        s.push(0x1751b0u, s.gp[1]);
        s.xmm[0] = _mm_set_ss(f(r(s.memory, s.gp[0], 4)));
        w(s.memory, s.observe, 0x1751b5u, s.gp[4], 4, u(_mm_cvtss_f32(s.xmm[0])));
        s.gp[1] = s.flags.logic(r(s.memory, s.gp[4], 4) & 0x7f800000u, 4);
        s.flags.minus(s.gp[1], 0x7f800000u, 4);
        if (!s.flags.zf) {
            s.xmm[2] = _mm_set_ss(f(r(s.memory, 0x44ea9cu, 4)));
            s.flags.scalar_compare(s.xmm[0], s.xmm[2], false);
            if (!s.flags.cf) {
                s.xmm[1] = _mm_set_ss(f(r(s.memory, 0x44eaa0u, 4)));
                s.flags.scalar_compare(s.xmm[1], s.xmm[0], false);
                if (!s.flags.cf) {
                    s.xmm[0] = _mm_set_ss(f(r(s.memory, s.gp[0] + 4u, 4)));
                    w(s.memory, s.observe, 0x1751eau, s.gp[4], 4, u(_mm_cvtss_f32(s.xmm[0])));
                    s.gp[2] = s.flags.logic(r(s.memory, s.gp[4], 4) & 0x7f800000u, 4);
                    s.flags.minus(s.gp[2], 0x7f800000u, 4);
                    if (!s.flags.zf) {
                        s.flags.scalar_compare(s.xmm[0], s.xmm[2], false);
                        if (!s.flags.cf) {
                            s.flags.scalar_compare(s.xmm[1], s.xmm[0], false);
                            if (!s.flags.cf) {
                                s.xmm[0] = _mm_set_ss(f(r(s.memory, s.gp[0] + 8u, 4)));
                                w(s.memory, s.observe, 0x17520fu, s.gp[4], 4, u(_mm_cvtss_f32(s.xmm[0])));
                                s.gp[0] = s.flags.logic(r(s.memory, s.gp[4], 4) & 0x7f800000u, 4);
                                s.flags.minus(s.gp[0], 0x7f800000u, 4);
                                if (!s.flags.zf) {
                                    s.flags.scalar_compare(s.xmm[0], s.xmm[2], false);
                                    if (!s.flags.cf) {
                                        s.flags.scalar_compare(s.xmm[1], s.xmm[0], false);
                                        if (!s.flags.cf) {
                                            s.set(0, 1u, 1, 0);
                                            s.gp[1] = s.pop();
                                            s.pop();
                                            return;
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
        s.set(0, s.flags.logic(0u, 1), 1, 0);
        s.gp[1] = s.pop();
        s.pop();
    }
    static void exec_b16c0(State &s) {
        using namespace physics_step_detail;
        s.push(0xb16c0u, s.gp[1]);
        s.xmm[0] = _mm_set_ss(f(r(s.memory, s.gp[0], 4)));
        w(s.memory, s.observe, 0xb16c5u, s.gp[4], 4, u(_mm_cvtss_f32(s.xmm[0])));
        s.gp[1] = s.flags.logic(r(s.memory, s.gp[4], 4) & 0x7f800000u, 4);
        s.flags.minus(s.gp[1], 0x7f800000u, 4);
        if (!s.flags.zf) {
            s.xmm[0] = _mm_set_ss(f(r(s.memory, s.gp[0] + 4u, 4)));
            w(s.memory, s.observe, 0xb16e0u, s.gp[4], 4, u(_mm_cvtss_f32(s.xmm[0])));
            s.gp[2] = s.flags.logic(r(s.memory, s.gp[4], 4) & 0x7f800000u, 4);
            s.flags.minus(s.gp[2], 0x7f800000u, 4);
            if (!s.flags.zf) {
                s.xmm[0] = _mm_set_ss(f(r(s.memory, s.gp[0] + 8u, 4)));
                w(s.memory, s.observe, 0xb16fbu, s.gp[4], 4, u(_mm_cvtss_f32(s.xmm[0])));
                s.gp[0] = s.flags.logic(r(s.memory, s.gp[4], 4) & 0x7f800000u, 4);
                s.flags.minus(s.gp[0], 0x7f800000u, 4);
                if (!s.flags.zf) {
                    s.gp[0] = 1u;
                    s.gp[1] = s.pop();
                    s.pop();
                    return;
                }
            }
        }
        s.gp[0] = s.flags.logic(0u, 4);
        s.gp[1] = s.pop();
        s.pop();
    }
    static void exec_scalar_range(State &s, Word site_w, Word lo_addr, Word hi_addr) {
        using namespace physics_step_detail;
        s.push(site_w - 1u, s.gp[1]);
        w(s.memory, s.observe, site_w, s.gp[4], 4, u(_mm_cvtss_f32(s.xmm[0])));
        s.gp[0] = s.flags.logic(r(s.memory, s.gp[4], 4) & 0x7f800000u, 4);
        s.flags.minus(s.gp[0], 0x7f800000u, 4);
        if (!s.flags.zf) {
            s.flags.scalar_compare(s.xmm[0], _mm_set_ss(f(r(s.memory, lo_addr, 4))), false);
            if (!s.flags.cf) {
                s.xmm[1] = _mm_set_ss(f(r(s.memory, hi_addr, 4)));
                s.flags.scalar_compare(s.xmm[1], s.xmm[0], false);
                if (!s.flags.cf) {
                    s.set(0, 1u, 1, 0);
                    s.gp[1] = s.pop();
                    s.pop();
                    return;
                }
            }
        }
        s.set(0, s.flags.logic(0u, 1), 1, 0);
        s.gp[1] = s.pop();
        s.pop();
    }
    bool invoke(State &s, Request req) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const Word top = req.gp[4];
        const Word cmd = req.gp[0];
        if (!native_motion_transfer::admit_depths(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 48u || (top & 3u) || top - 48u < owner_.low || top > owner_.high ||
            s.fp.top > 7 || s.fp.count != 0 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (!owner_.bank.try_write_extent(top - 48u, 48u)) {
            if (stats) ++stats->policy;
            return false;
        }
        // If cmd == 0, run_175300 returns 0 -> invalid path; decline cleanly.
        if (cmd == 0u || cmd > 0xffffffffu - 0x8cu) {
            if (stats) ++stats->invalid;
            return false;
        }
        Word flag0{};
        if (!try_u8(cmd, flag0)) {
            if (stats) ++stats->policy;
            return false;
        }
        const bool active = (flag0 & 1u) != 0u;
        if (active) {
            // Preflight all reads and check whether run_175300 will return 1.
            Word c_one{}, c_eps{}, c_minp{}, c_maxp{}, c_zero{}, c_max24{}, c_min28{}, c_max28{}, c_max88{};
            if (!try_u32(0x46a0d0u, c_one) || !try_u32(0x46a180u, c_eps) ||
                !try_u32(0x44ea9cu, c_minp) || !try_u32(0x44eaa0u, c_maxp) ||
                !try_u32(0x46a0e8u, c_zero) || !try_u32(0x55d6f0u, c_max24) ||
                !try_u32(0x55d6e8u, c_min28) || !try_u32(0x55d6ecu, c_max28) ||
                !try_u32(0x44eaacu, c_max88)) {
                if (stats) ++stats->policy;
                return false;
            }
            auto read_vec3 = [&](Word base, float out[3]) -> bool {
                Word w0{}, w1{}, w2{};
                if (!try_u32(base, w0) || !try_u32(base + 4u, w1) || !try_u32(base + 8u, w2)) return false;
                out[0] = physics_step_detail::f(w0);
                out[1] = physics_step_detail::f(w1);
                out[2] = physics_step_detail::f(w2);
                return true;
            };
            float fwd[3]{}, up[3]{}, p1[3]{}, p2[3]{}, vel[3]{};
            Word w24{}, w28{}, w88{};
            if (!read_vec3(cmd + 0x2cu, fwd) || !read_vec3(cmd + 0x38u, up) ||
                !read_vec3(cmd + 4u, p1) || !read_vec3(cmd + 0x10u, p2) ||
                !read_vec3(cmd + 0x44u, vel) ||
                !try_u32(cmd + 0x24u, w24) || !try_u32(cmd + 0x28u, w28) || !try_u32(cmd + 0x88u, w88)) {
                if (stats) ++stats->policy;
                return false;
            }
            const float one = physics_step_detail::f(c_one), eps = physics_step_detail::f(c_eps);
            const float minp = physics_step_detail::f(c_minp), maxp = physics_step_detail::f(c_maxp);
            if (!check_unit_vec(fwd, one, eps) || !check_unit_vec(up, one, eps)) {
                if (stats) ++stats->invalid;
                return false;
            }
            __m128 d0 = _mm_mul_ss(_mm_set_ss(up[2]), _mm_set_ss(fwd[2]));
            __m128 d1 = _mm_mul_ss(_mm_set_ss(up[1]), _mm_set_ss(fwd[1]));
            d0 = _mm_add_ss(d0, d1);
            d0 = _mm_add_ss(d0, _mm_mul_ss(_mm_set_ss(fwd[0]), _mm_set_ss(up[0])));
            d0 = _mm_sub_ss(d0, _mm_set_ss(0.0f));
            const float dot = _mm_cvtss_f32(d0);
            if ((physics_step_detail::u(dot) & 0x7f800000u) == 0x7f800000u || !x87_abs_lt(dot, eps)) {
                if (stats) ++stats->invalid;
                return false;
            }
            for (int k = 0; k < 3; ++k) {
                if (!check_finite_range(p1[k], minp, maxp) || !check_finite_range(p2[k], minp, maxp) ||
                    (physics_step_detail::u(vel[k]) & 0x7f800000u) == 0x7f800000u) {
                    if (stats) ++stats->invalid;
                    return false;
                }
            }
            if (!check_finite_range(physics_step_detail::f(w24), physics_step_detail::f(c_zero), physics_step_detail::f(c_max24)) ||
                !check_finite_range(physics_step_detail::f(w28), physics_step_detail::f(c_min28), physics_step_detail::f(c_max28)) ||
                !check_finite_range(physics_step_detail::f(w88), physics_step_detail::f(c_zero), physics_step_detail::f(c_max88))) {
                if (stats) ++stats->invalid;
                return false;
            }
        }
        // Guaranteed run_175300 returns 1 -> execute exact 0x175380 + 0x175300 valid fast path!
        s.gp = req.gp;
        s.flags.cf = req.flags.cf;
        s.flags.pf = req.flags.pf;
        s.flags.af = req.flags.af;
        s.flags.zf = req.flags.zf;
        s.flags.sf = req.flags.sf;
        s.flags.of = req.flags.of;
        owner_.cursor = req.site;
        s.push(req.site, req.resume);
        using namespace physics_step_detail;
        s.push(0x175380u, s.gp[3]);
        s.gp[3] = s.gp[0];
        s.push(0x175383u, 0x175388u);
        {
            s.flags.logic(s.gp[3], 4);
            s.flags.logic(flag0 & 1u, 1);
            if (!s.flags.zf) {
                s.push(0x175309u, s.gp[6]);
                s.push(0x17530au, s.gp[7]);
                s.gp[7] = s.gp[3] + 0x38u;
                s.gp[6] = s.gp[3] + 0x2cu;
                s.push(0x175311u, 0x175316u);
                exec_b1720(s);
                s.flags.logic(s.reg(0, 1, 0), 1);
                s.gp[7] = s.pop();
                s.gp[6] = s.pop();
                s.gp[0] = s.gp[3] + 4u;
                s.push(0x17531fu, 0x175324u);
                exec_1751b0(s);
                s.flags.logic(s.reg(0, 1, 0), 1);
                s.gp[0] = s.gp[3] + 0x10u;
                s.push(0x17532bu, 0x175330u);
                exec_1751b0(s);
                s.flags.logic(s.reg(0, 1, 0), 1);
                s.gp[0] = s.gp[3] + 0x44u;
                s.push(0x175337u, 0x17533cu);
                exec_b16c0(s);
                s.flags.logic(s.reg(0, 1, 0), 1);
                s.xmm[0] = _mm_set_ss(f(r(s.memory, s.gp[3] + 0x24u, 4)));
                s.push(0x175345u, 0x17534au);
                exec_scalar_range(s, 0x175281u, 0x46a0e8u, 0x55d6f0u);
                s.flags.logic(s.reg(0, 1, 0), 1);
                s.xmm[0] = _mm_set_ss(f(r(s.memory, s.gp[3] + 0x28u, 4)));
                s.push(0x175353u, 0x175358u);
                exec_scalar_range(s, 0x175241u, 0x55d6e8u, 0x55d6ecu);
                s.flags.logic(s.reg(0, 1, 0), 1);
                s.xmm[0] = _mm_set_ss(f(r(s.memory, s.gp[3] + 0x88u, 4)));
                s.push(0x175364u, 0x175369u);
                exec_scalar_range(s, 0x1752c1u, 0x46a0e8u, 0x44eaacu);
                s.flags.logic(s.reg(0, 1, 0), 1);
            }
            s.set(0, 1u, 1, 0);
            s.pop();
        }
        s.flags.logic(s.reg(0, 1, 0), 1);
        s.gp[3] = s.pop();
        s.pop();
        owner_.cursor = 0x175526u;
        s.fp.status = s.fp.word();
        if (stats) ++stats->direct;
        return true;
#else
        return false;
#endif
    }
public:
    Scope(Owner owner, const Services &live, const World &world)
        : owner_(owner), live_(live), world_(world) {
        Provider::current = previous_ ? previous_ : (reference() ? nullptr : &provider_);
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    ~Scope() { Provider::current = previous_; }
};
} // namespace halo2::native_frame_camera_command_validate
