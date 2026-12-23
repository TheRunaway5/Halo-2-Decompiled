#pragma once

#include "gameplay/native_tu15_x87_helpers.hpp"
#include "physics/runtime/native_tu15_frame_sound_gain_to_db.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <utility>

namespace halo2::native_frame_sound_gain_to_db {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame sound gain to db: calls=%llu direct=%llu policy=%llu\n",
            calls, direct, policy);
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
                "HALO2_REFERENCE_FRAME_SOUND_GAIN_TO_DB",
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

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
inline long double fldlg2_hw() {
    long double value;
    asm volatile("fldlg2" : "=t"(value));
    return value;
}
inline long double fyl2x_hw(long double y, long double x, std::uint16_t &status) {
    long double result;
    asm volatile("fyl2x\n\tfnstsw %1" : "=t"(result), "=m"(status) : "0"(x), "u"(y) : "st(1)");
    return result;
}
#endif

template<class World> class Scope {
    const Owner owner_;
    const Services &live_;
    const World &world_;
    const Provider *previous_ = Provider::current;
    const Provider provider_{this, [](const void *p, State &s, Request r) {
        return static_cast<const Scope *>(p)->invoke(s, r);
    }};
    bool invoke(State &s, Request req) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const Word top = req.gp[4];
        if (!native_motion_transfer::admit_depths_upto<World, 6>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 8u || (top & 3u) || top - 8u < owner_.low || top > owner_.high ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (!owner_.bank.try_write_extent(top - 8u, 8u) ||
            !owner_.unwatched(owner_.receipts, top - 8u, 8u) ||
            !owner_.bank.try_read_view(0x46a0d0u, 4u) ||
            !owner_.bank.try_read_view(0x455b0cu, 4u) ||
            !owner_.bank.try_read_view(0x46a118u, 4u)) {
            if (stats) ++stats->policy;
            return false;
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
        s.push(0x220200u, s.reg(1, 4, 0));
        s.xmm[1] = _mm_xor_ps(s.xmm[1], s.xmm[1]);
        s.flags.scalar_compare(s.xmm[1], s.xmm[0], false);
        if (!s.flags.cf && !s.flags.zf) {
            w(s.memory, s.observe, 0x220209u, s.gp[4], 4, u(_mm_cvtss_f32(s.xmm[1])));
        } else {
            s.xmm[2] = _mm_set_ss(f(r(s.memory, 0x46a0d0u, 4)));
            s.flags.scalar_compare(s.xmm[0], s.xmm[2], false);
            w(s.memory, s.observe, 0x22021bu, s.gp[4], 4, u(_mm_cvtss_f32(s.xmm[2])));
            if (s.flags.cf || s.flags.zf) {
                w(s.memory, s.observe, 0x220222u, s.gp[4], 4, u(_mm_cvtss_f32(s.xmm[0])));
            }
        }
        s.flags.scalar_compare(s.xmm[0], s.xmm[1], false);
        s.xmm[2] = _mm_set_ss(f(r(s.memory, 0x455b0cu, 4)));
        bool use_floor = (s.flags.cf || s.flags.zf);
        if (!use_floor) {
            s.fp.push(ext(f(r(s.memory, s.gp[4], 4))));
            s.fp.status &= ~0x200u;
            s.fp.push(fldlg2_hw());
            s.fp.status &= ~0x200u;
            std::swap(s.fp.st(0), s.fp.st(1));
            s.fp.status &= ~0x200u;
            {
                std::uint16_t status{};
                s.fp.st(1) = fyl2x_hw(s.fp.st(1), s.fp.st(0), status);
                s.fp.pop();
                s.fp.status = std::uint16_t((s.fp.status & ~0x200u) | (status & 0x200u));
            }
            s.fp.st(0) = mul(s.fp.st(0), ext(f(r(s.memory, 0x46a118u, 4))));
            w(s.memory, s.observe, 0x220243u, s.gp[4], 4,
              native_tu15_x87::single_spill(s.fp.st(0), s.fp.status));
            s.fp.push(ext(f(r(s.memory, 0x455b0cu, 4))));
            s.fp.status &= ~0x200u;
            s.compare_and_pop(s.fp.st(1));
            s.fp.status &= ~0x200u;
            s.fp.pop();
            if (!s.flags.cf && !s.flags.zf) {
                use_floor = true;
            } else {
                s.xmm[0] = _mm_set_ss(f(r(s.memory, s.gp[4], 4)));
                s.flags.scalar_compare(s.xmm[0], s.xmm[1], false);
                if (!s.flags.cf && !s.flags.zf) s.xmm[0] = s.xmm[1];
            }
        }
        if (use_floor) s.xmm[0] = s.xmm[2];
        s.flags.scalar_compare(s.xmm[2], s.xmm[0], false);
        w(s.memory, s.observe, 0x220267u, s.gp[4], 4, u(_mm_cvtss_f32(s.xmm[0])));
        Word exit_pc;
        if (!s.flags.cf && !s.flags.zf) {
            s.set(0, 0xc2800000u, 4, 0);
            s.set(1, s.pop(), 4, 0);
            exit_pc = 0x220274u;
        } else {
            s.flags.scalar_compare(s.xmm[0], s.xmm[1], false);
            if (!s.flags.cf && !s.flags.zf) {
                s.set(0, s.flags.logic(0u, 4), 4, 0);
                s.set(1, s.pop(), 4, 0);
                exit_pc = 0x22027du;
            } else {
                s.set(0, r(s.memory, s.gp[4], 4), 4, 0);
                s.set(1, s.pop(), 4, 0);
                exit_pc = 0x220282u;
            }
        }
        s.pop();
        owner_.cursor = exit_pc;
        s.fp.status = s.fp.word();
        if (stats) ++stats->direct;
        return true;
#else
        (void)s; (void)req; return false;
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
} // namespace halo2::native_frame_sound_gain_to_db
