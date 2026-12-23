#pragma once

#include "gameplay/native_tu15_x87_helpers.hpp"
#include "physics/runtime/native_tu15_frame_vector3_dominant_axis.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_vector3_dominant_axis {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame vector3 dominant axis: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_VECTOR3_DOMINANT_AXIS",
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
    bool invoke(State &s, Request req) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const Word top = req.gp[4];
        const Word vec = req.gp[0];
        if (!native_motion_transfer::admit_depths_upto<World, 6>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 16u || (top & 3u) || top - 16u < owner_.low || top > owner_.high ||
            vec > 0xffffffffu - 0xbu ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (!owner_.bank.try_write_extent(top - 16u, 16u) ||
            !owner_.unwatched(owner_.receipts, top - 16u, 16u) ||
            !owner_.bank.try_read_view(vec, 0xcu).has_value()) {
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
        s.gp[4] = s.flags.minus(s.gp[4], 0xcu, 4);
        s.fp.push(ext(f(r(s.memory, vec, 4)))); s.fp.status &= ~0x200u;
        s.fp.st(0) = std::fabs(s.fp.st(0)); s.fp.status &= ~0x200u;
        w(s.memory, s.observe, 0x123217u, 8u + s.gp[4], 4, native_tu15_x87::single_spill(s.fp.st(0), s.fp.status));
        s.fp.pop();
        s.fp.push(ext(f(r(s.memory, 4u + vec, 4)))); s.fp.status &= ~0x200u;
        s.xmm[0] = _mm_set_ss(f(r(s.memory, 8u + s.gp[4], 4)));
        s.fp.st(0) = std::fabs(s.fp.st(0)); s.fp.status &= ~0x200u;
        w(s.memory, s.observe, 0x123226u, 4u + s.gp[4], 4, native_tu15_x87::single_spill(s.fp.st(0), s.fp.status));
        s.fp.pop();
        s.fp.push(ext(f(r(s.memory, 8u + vec, 4)))); s.fp.status &= ~0x200u;
        s.fp.st(0) = std::fabs(s.fp.st(0)); s.fp.status &= ~0x200u;
        w(s.memory, s.observe, 0x12322fu, s.gp[4], 4, native_tu15_x87::single_spill(s.fp.st(0), s.fp.status));
        s.fp.pop();
        s.fp.push(ext(f(r(s.memory, 4u + s.gp[4], 4)))); s.fp.status &= ~0x200u;
        s.fp.push(ext(f(r(s.memory, s.gp[4], 4)))); s.fp.status &= ~0x200u;
        s.compare_and_pop(s.fp.st(1));
        s.fp.status &= ~0x200u;
        s.fp.pop();
        Word exit_pc{};
        bool check_y = s.flags.cf;
        if (!check_y) {
            s.xmm[1] = _mm_set_ss(f(r(s.memory, s.gp[4], 4)));
            s.flags.scalar_compare(s.xmm[1], s.xmm[0], false);
            if (!s.flags.cf) {
                s.set(0, 2u, 2, 0);
                exit_pc = 0x123250u;
            } else {
                check_y = true;
            }
        }
        if (check_y) {
            s.xmm[1] = _mm_set_ss(f(r(s.memory, 4u + s.gp[4], 4)));
            s.flags.scalar_compare(s.xmm[1], s.xmm[0], false);
            if (!s.flags.cf) {
                s.set(0, 1u, 2, 0);
                exit_pc = 0x123263u;
            } else {
                s.set(0, s.flags.logic(0u, 2), 2, 0);
                exit_pc = 0x12326au;
            }
        }
        s.gp[4] = s.flags.plus(s.gp[4], 0xcu, 4);
        s.pop();
        owner_.cursor = exit_pc;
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
} // namespace halo2::native_frame_vector3_dominant_axis
