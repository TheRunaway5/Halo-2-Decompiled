#pragma once

#include "physics/runtime/native_tu15_frame_memory_pressure_fast.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_memory_pressure_fast {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{}, busy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame memory pressure fast: calls=%llu direct=%llu policy=%llu busy=%llu\n",
            calls, direct, policy, busy);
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
                "HALO2_REFERENCE_FRAME_MEMORY_PRESSURE_FAST", "HALO2_REFERENCE_MEMORY_PRESSURE_FAST",
                "HALO2_REFERENCE_WORLD_COMMAND", "HALO2_REFERENCE_FRAME_WORDS",
                "HALO2_REFERENCE_WRITE_DISPATCH", "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES",
                "HALO2_REFERENCE_SCALAR_STACK_POPS", "HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS",
                "HALO2_REFERENCE_SCOPED_ACCESS", "HALO2_REFERENCE_EMPTY_FP_TRANSFER",
                "HALO2_REFERENCE_SCALAR_VECTOR_READS", "HALO2_REFERENCE_DIRECT_WRITE_FUSION",
                "HALO2_REFERENCE_WARM_SCALAR_STORE", "HALO2_CENSUS_NATIVE_BRIDGES",
                "HALO2_LIVE_DISPATCH_STATS"})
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
    bool invoke(State &s, Request req) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const Word top = req.gp[4];
        if (!native_motion_transfer::admit_depths(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 72u || (top & 3u) || top - 72u < owner_.low || top > owner_.high ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word draining{};
        if (!owner_.bank.try_write_extent(top - 72u, 72u) ||
            !try_u8(0x48b873u, draining)) {
            if (stats) ++stats->policy;
            return false;
        }
        // Fast path A: already draining -> immediate return without touching 0x48b873.
        if ((draining & 0xffu) != 0u) {
            s.gp = req.gp;
            s.flags.cf = req.flags.cf;
            s.flags.pf = req.flags.pf;
            s.flags.af = req.flags.af;
            s.flags.zf = req.flags.zf;
            s.flags.sf = req.flags.sf;
            s.flags.of = req.flags.of;
            owner_.cursor = req.site;
            s.push(req.site, req.resume);
            s.set(0, draining, 1, 0);
            s.gp[4] = s.flags.minus(s.gp[4], 0x18u, 4);
            s.flags.logic(s.reg(0, 1, 0), 1);
            s.gp[4] = s.flags.plus(s.gp[4], 0x18u, 4);
            s.pop();
            owner_.cursor = 0x149897u;
            s.fp.status = s.fp.word();
            if (stats) ++stats->direct;
            return true;
        }
        // Fast path B: draining == 0 -> preflight pressure level (0x149ad0 + optional 0x2335b0).
        // If pressure >= 2, decline cleanly with zero mutation so full reclamation runs.
        Word p_a{}, p_b{}, p_c{}, prev_tick{};
        if (!owner_.bank.try_write_extent(0x48b873u, 1u) ||
            !try_u32(0x486074u, p_a) || !try_u32(0x486070u, p_b) ||
            !try_u32(0x48606cu, p_c) || !try_u32(0x486058u, prev_tick)) {
            if (stats) ++stats->policy;
            return false;
        }
        std::int32_t lvl_a = 0, lvl_b = 0, lvl_c = 0;
        if (p_a != 0u) {
            Word v{};
            if (!try_u32(p_a + 0x20u, v)) {
                if (stats) ++stats->policy;
                return false;
            }
            if (std::bit_cast<std::int32_t>(v) > 0) lvl_a = 3;
        }
        if (p_b != 0u) {
            Word v{};
            if (!try_u32(p_b + 0x20u, v)) {
                if (stats) ++stats->policy;
                return false;
            }
            if (std::bit_cast<std::int32_t>(v) > 0) lvl_b = 3;
        }
        if (lvl_a >= 2 || lvl_b >= 2) {
            if (stats) ++stats->busy;
            return false;
        }
        Word c_cnt{}, k_scale{}, k_thresh3{}, k_t2{}, k_t1{}, k_t0{}, k_s2{};
        bool run_2335b0 = false;
        if (p_c != 0u) {
            if (!try_u32(p_c + 0xf0340u, c_cnt) ||
                !try_u32(0x46a144u, k_scale) ||
                !try_u32(0x456910u, k_thresh3)) {
                if (stats) ++stats->policy;
                return false;
            }
            __m128 x0 = _mm_mul_ss(_mm_cvtsi32_ss(_mm_setzero_ps(), std::bit_cast<std::int32_t>(c_cnt)),
                                   _mm_set_ss(physics_step_detail::f(k_scale)));
            __m128 x1 = _mm_set_ss(physics_step_detail::f(k_thresh3));
            physics_world_runtime_detail::Flags fl{};
            fl.scalar_compare(x1, x0, false);
            if (fl.cf || fl.zf) {
                lvl_c = 3;
            } else {
                run_2335b0 = true;
                if (!try_u32(0x46a134u, k_s2) ||
                    !try_u32(0x46a140u, k_t2) ||
                    !try_u32(0x46a13cu, k_t1) ||
                    !try_u32(0x46a138u, k_t0)) {
                    if (stats) ++stats->policy;
                    return false;
                }
                Word sum = 0u;
                Word cur = p_c + 0xf0384u;
                for (unsigned i = 0; i < 16u; ++i) {
                    Word a{}, b{}, mulv{};
                    if (!try_u32(cur, a) || !try_u32(cur + 0x44u, b) ||
                        !try_u32(cur + 0xfff0fd24u, mulv)) {
                        if (stats) ++stats->policy;
                        return false;
                    }
                    sum += (a - b) * mulv;
                    cur -= 4u;
                }
                __m128 y0 = _mm_mul_ss(_mm_cvtsi32_ss(_mm_setzero_ps(), std::bit_cast<std::int32_t>(sum)),
                                       _mm_set_ss(physics_step_detail::f(k_s2)));
                fl.scalar_compare(_mm_set_ss(physics_step_detail::f(k_t2)), y0, false);
                if (fl.cf || fl.zf) {
                    lvl_c = 3;
                } else {
                    fl.scalar_compare(_mm_set_ss(physics_step_detail::f(k_t1)), y0, false);
                    if (fl.cf || fl.zf) {
                        lvl_c = 2;
                    } else {
                        fl.scalar_compare(_mm_set_ss(physics_step_detail::f(k_t0)), y0, false);
                        lvl_c = (fl.cf || fl.zf) ? 1 : 0;
                    }
                }
            }
        }
        if (lvl_c >= 2) {
            if (stats) ++stats->busy;
            return false;
        }
        // Guaranteed pressure < 2 and all memory backed! Execute exact TU1.5 0x1496f0 fast path.
        s.gp = req.gp;
        s.flags.cf = req.flags.cf;
        s.flags.pf = req.flags.pf;
        s.flags.af = req.flags.af;
        s.flags.zf = req.flags.zf;
        s.flags.sf = req.flags.sf;
        s.flags.of = req.flags.of;
        owner_.cursor = req.site;
        s.push(req.site, req.resume);
        using physics_step_detail::f;
        using physics_step_detail::r;
        using physics_step_detail::si;
        using physics_step_detail::w;
        s.set(0, draining, 1, 0);
        s.gp[4] = s.flags.minus(s.gp[4], 0x18u, 4);
        s.flags.logic(s.reg(0, 1, 0), 1);
        s.push(0x149700u, s.gp[3]);
        s.push(0x149701u, s.gp[5]);
        s.push(0x149702u, s.gp[6]);
        s.push(0x149703u, s.gp[7]);
        // Inner call 0x149ad0 (level)
        s.push(0x149704u, 0x149709u);
        {
            s.gp[0] = p_a;
            s.push(0x149ad5u, s.gp[3]);
            s.push(0x149ad6u, s.gp[7]);
            s.gp[7] = s.flags.logic(0u, 4);
            s.flags.logic(s.gp[0], 4);
            if (!s.flags.zf) {
                s.gp[1] = r(s.memory, s.gp[0] + 0x20u, 4);
                s.flags.logic(s.gp[1], 4);
                if (!s.flags.zf && (s.flags.sf == s.flags.of)) s.gp[7] = 3u;
            }
            s.gp[0] = p_b;
            s.gp[3] = s.flags.logic(0u, 4);
            s.flags.logic(s.gp[0], 4);
            if (!s.flags.zf) {
                s.gp[1] = r(s.memory, s.gp[0] + 0x20u, 4);
                s.flags.logic(s.gp[1], 4);
                if (!s.flags.zf && (s.flags.sf == s.flags.of)) s.gp[3] = 3u;
            }
            s.gp[0] = p_c;
            s.flags.logic(s.gp[0], 4);
            if (s.flags.zf) {
                s.gp[0] = s.flags.logic(0u, 4);
            } else {
                s.xmm[0] = _mm_cvtsi32_ss(s.xmm[0], si(c_cnt));
                s.xmm[0] = _mm_mul_ss(s.xmm[0], _mm_set_ss(f(k_scale)));
                s.xmm[1] = _mm_set_ss(f(k_thresh3));
                s.flags.scalar_compare(s.xmm[1], s.xmm[0], false);
                s.push(0x149b24u, s.gp[6]);
                s.gp[6] = 3u;
                if (run_2335b0) {
                    // Inner call 0x2335b0
                    s.push(0x149b2cu, 0x149b31u);
                    {
                        s.push(0x2335b0u, s.gp[6]);
                        s.gp[1] = s.flags.logic(0u, 4);
                        s.gp[0] = s.flags.plus(s.gp[0], 0xf0384u, 4);
                        s.gp[2] = 0x10u;
                        do {
                            s.gp[6] = r(s.memory, s.gp[0], 4);
                            s.gp[6] = s.flags.minus(s.gp[6], r(s.memory, s.gp[0] + 0x44u, 4), 4);
                            s.gp[6] = s.flags.product(s.gp[6], r(s.memory, s.gp[0] + 0xfff0fd24u, 4));
                            s.gp[1] = s.flags.plus(s.gp[1], s.gp[6], 4);
                            s.gp[0] = s.flags.minus(s.gp[0], 4u, 4);
                            s.gp[2] = s.flags.increment(s.gp[2], 4, true);
                        } while (!s.flags.zf);
                        s.xmm[0] = _mm_cvtsi32_ss(s.xmm[0], si(s.gp[1]));
                        s.xmm[0] = _mm_mul_ss(s.xmm[0], _mm_set_ss(f(k_s2)));
                        s.gp[6] = s.pop();
                        s.pop();
                    }
                    s.xmm[1] = _mm_set_ss(f(k_t2));
                    s.flags.scalar_compare(s.xmm[1], s.xmm[0], false);
                    if (!s.flags.cf && !s.flags.zf) {
                        s.xmm[1] = _mm_set_ss(f(k_t1));
                        s.flags.scalar_compare(s.xmm[1], s.xmm[0], false);
                        s.gp[6] = 2u;
                        if (!s.flags.cf && !s.flags.zf) {
                            s.xmm[1] = _mm_set_ss(f(k_t0));
                            s.flags.scalar_compare(s.xmm[1], s.xmm[0], false);
                            s.gp[6] = 1u;
                            if (!s.flags.cf && !s.flags.zf) {
                                s.gp[6] = s.flags.logic(0u, 4);
                            }
                        }
                    }
                }
                s.gp[0] = s.gp[6];
                s.gp[6] = s.pop();
            }
            s.flags.minus(s.gp[0], s.gp[7], 4);
            s.gp[1] = s.gp[0];
            if (s.flags.zf || (s.flags.sf != s.flags.of)) s.gp[1] = s.gp[7];
            s.flags.minus(s.gp[3], s.gp[1], 4);
            if (!s.flags.zf && (s.flags.sf == s.flags.of)) {
                s.gp[7] = s.pop();
                s.gp[0] = s.gp[3];
                s.gp[3] = s.pop();
            } else {
                s.flags.minus(s.gp[0], s.gp[7], 4);
                if (s.flags.zf || (s.flags.sf != s.flags.of)) s.gp[0] = s.gp[7];
                s.gp[7] = s.pop();
                s.gp[3] = s.pop();
            }
            s.pop();
        }
        s.gp[6] = prev_tick;
        s.gp[7] = s.gp[0];
        w(s.memory, s.observe, 0x149711u, 0x48b873u, 1, 1u);
        w(s.memory, s.observe, 0x149718u, s.gp[4] + 0x18u, 4, 0u);
        s.flags.minus(s.gp[7], 2u, 4);
        // Guaranteed sf != of since pressure < 2
        s.gp[7] = s.pop();
        s.gp[6] = s.pop();
        s.gp[5] = s.pop();
        w(s.memory, s.observe, 0x14988cu, 0x48b873u, 1, 0u);
        s.gp[3] = s.pop();
        s.gp[4] = s.flags.plus(s.gp[4], 0x18u, 4);
        s.pop();
        owner_.cursor = 0x149897u;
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
} // namespace halo2::native_frame_memory_pressure_fast
