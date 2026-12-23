#pragma once

#include "physics/runtime/native_tu15_frame_mp_round_timer_fast.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_mp_round_timer_fast {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, busy{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame MP round timer fast: calls=%llu direct=%llu busy=%llu policy=%llu\n",
            calls, direct, busy, policy);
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
                "HALO2_REFERENCE_FRAME_MP_ROUND_TIMER_FAST",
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
    bool try_u32(Word addr, Word &out) const {
        if (addr > 0xffffffffu - 3u) return false;
        const auto v = owner_.bank.try_read_view(addr, 4u);
        if (!v) return false;
        std::memcpy(&out, v->data(), 4u);
        return true;
    }
    bool try_u8(Word addr, std::uint8_t &out) const {
        const auto v = owner_.bank.try_read_view(addr, 1u);
        if (!v) return false;
        out = std::to_integer<std::uint8_t>((*v)[0]);
        return true;
    }
    bool invoke(State &s, Request req) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const Word top = req.gp[4];
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 4u || (top & 3u) || top - 4u < owner_.low || top > owner_.high ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word globals{}, timer{}, time_globals{}, thresh_bits{}, dt_bits{};
        std::uint8_t active{}, done_flag{};
        if (!owner_.bank.try_write_extent(top - 4u, 4u) ||
            !owner_.unwatched(owner_.receipts, top - 4u, 4u) ||
            !try_u32(0x4f3218u, globals) ||
            !try_u8(globals + 0x1128u, active)) {
            if (stats) ++stats->policy;
            return false;
        }
        int stage = 0; // 0: !active, 1: timer <= 0, 2: dec + done_flag != 0, 3: dec + done_flag == 0 && thresh < rem
        if (active != 0u) {
            if (!try_u32(globals + 0x112cu, timer)) {
                if (stats) ++stats->policy;
                return false;
            }
            if (static_cast<std::int32_t>(timer) <= 0) {
                stage = 1;
            } else {
                if (!try_u8(globals + 0x1129u, done_flag) ||
                    !owner_.bank.try_write_extent(globals + 0x112cu, 4u) ||
                    !owner_.unwatched(owner_.receipts, globals + 0x112cu, 4u)) {
                    if (stats) ++stats->policy;
                    return false;
                }
                if (done_flag != 0u) {
                    stage = 2;
                } else {
                    if (!try_u32(0x51df54u, time_globals) ||
                        !try_u32(0x46a11cu, thresh_bits) ||
                        !try_u32(time_globals + 4u, dt_bits)) {
                        if (stats) ++stats->policy;
                        return false;
                    }
                    const float rem = static_cast<float>(static_cast<std::int32_t>(timer - 1u)) * std::bit_cast<float>(dt_bits);
                    const float thr = std::bit_cast<float>(thresh_bits);
                    // Need CF=1 from COMISS(thr, rem) -> thr < rem (and not NaN -> wait: NaN sets CF=1 in COMISS!)
                    __m128 v_thr = _mm_set_ss(thr);
                    __m128 v_rem = _mm_set_ss(rem);
                    physics_contact_runtime_detail::Flags test_fl{};
                    test_fl.scalar_compare(v_thr, v_rem, false);
                    if (!test_fl.cf) {
                        if (stats) ++stats->busy;
                        return false;
                    }
                    stage = 3;
                }
            }
        }
        using namespace physics_step_detail;
        s.gp = req.gp;
        s.flags.cf = req.flags.cf;
        s.flags.pf = req.flags.pf;
        s.flags.af = req.flags.af;
        s.flags.zf = req.flags.zf;
        s.flags.sf = req.flags.sf;
        s.flags.of = req.flags.of;
        owner_.cursor = req.site;
        s.push(req.site, req.resume);
        s.gp[0] = globals;
        s.set(1, active, 1, 0);
        s.flags.logic(active, 1);
        if (stage >= 1) {
            s.gp[1] = timer;
            s.flags.logic(timer, 4);
            if (stage >= 2) {
                s.set(2, done_flag, 1, 0);
                s.gp[1] = s.flags.increment(s.gp[1], 4, true);
                s.flags.logic(done_flag, 1);
                w(s.memory, s.observe, 0x13b9b2u, globals + 0x112cu, 4, s.gp[1]);
                if (stage == 3) {
                    s.gp[0] = time_globals;
                    s.xmm[1] = _mm_set_ss(f(thresh_bits));
                    s.xmm[0] = _mm_cvtsi32_ss(s.xmm[0], si(s.gp[1]));
                    s.xmm[0] = _mm_mul_ss(s.xmm[0], _mm_set_ss(f(dt_bits)));
                    s.flags.scalar_compare(s.xmm[1], s.xmm[0], false);
                }
            }
        }
        s.pop();
        owner_.cursor = 0x13b9e7u;
        s.fp.status = s.fp.word();
        if (stats) ++stats->direct;
        return true;
#else
        (void)s; (void)req;
        return false;
#endif
    }
public:
    Scope(Owner owner, const Services &live, const World &world)
        : owner_(owner), live_(live), world_(world) {
        if (!reference()) Provider::current = &provider_;
    }
    ~Scope() { Provider::current = previous_; }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
};
} // namespace halo2::native_frame_mp_round_timer_fast
