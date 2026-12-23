#pragma once

#include "physics/runtime/native_tu15_frame_crt_clearfp.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>

namespace halo2::native_frame_crt_clearfp {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame crt clearfp: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_CRT_CLEARFP",
                "HALO2_REFERENCE_WORLD_FLOAT_CONTROLS",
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
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 24u || (top & 3u) || top - 24u < owner_.low || top > owner_.high ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (!owner_.bank.try_write_extent(top - 24u, 24u) ||
            !owner_.unwatched(owner_.receipts, top - 24u, 24u)) {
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
        s.push(0x32b3c5u, s.gp[1]);
        w(s.memory, s.observe, 0x32b3c6u, s.gp[4], 2, s.fp.word());
        asm volatile("fnclex" ::: "memory");
        s.fp.status &= 0x7f00u;
        const Word arg = r(s.memory, s.gp[4], 4);
        s.push(0x32b3cbu, arg);
        s.push(0x32b3ceu, 0x32b3d3u);
        s.set(1, r(s.memory, s.gp[4] + 4u, 1), 1, 0);
        s.gp[0] = s.flags.logic(0u, 4);
        struct Map { Word mask, result; };
        static constexpr Map kMap[6] = {{1u, 0x10u}, {4u, 8u}, {8u, 4u}, {0x10u, 2u}, {0x20u, 1u}, {2u, 0x80000u}};
        for (const auto &m : kMap) {
            s.flags.logic(s.gp[1] & m.mask, 1);
            if (s.flags.zf) continue;
            if (m.result == 0x10u) {
                s.push(0x32b397u, 0x10u);
                s.gp[0] = s.pop();
            } else {
                s.gp[0] = s.flags.logic(s.gp[0] | m.result, 4);
            }
        }
        s.pop();
        s.gp[1] = s.pop();
        s.gp[1] = s.pop();
        s.pop();
        owner_.cursor = 0x32b3d5u;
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
} // namespace halo2::native_frame_crt_clearfp
