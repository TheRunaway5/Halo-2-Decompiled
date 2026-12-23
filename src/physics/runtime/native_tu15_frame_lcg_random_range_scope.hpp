#pragma once

#include "physics/runtime/native_tu15_frame_lcg_random_range.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_lcg_random_range {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame lcg random range: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_LCG_RANDOM_RANGE",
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
        const Word seed_ptr = req.gp[1];
        if (!native_motion_transfer::admit_depths_upto<World, 6>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 8u || (top & 3u) || top - 8u < owner_.low || top > owner_.high - 8u ||
            seed_ptr > 0xffffffffu - 3u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (!owner_.bank.try_write_extent(top - 8u, 8u) ||
            !owner_.unwatched(owner_.receipts, top - 8u, 8u) ||
            !owner_.bank.try_read_view(top, 8u).has_value() ||
            !owner_.bank.try_write_extent(seed_ptr, 4u) ||
            !owner_.unwatched(owner_.receipts, seed_ptr, 4u) ||
            !owner_.bank.try_read_view(0x46a0c8u, 4u).has_value() ||
            !owner_.bank.try_read_view(0x46a160u, 4u).has_value()) {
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
        s.push(0x259b0u, s.gp[1]);
        s.gp[0] = r(s.memory, seed_ptr, 4);
        s.gp[0] = s.flags.product(s.gp[0], 0x19660du);
        s.gp[0] = s.flags.plus(s.gp[0], 0x3c6ef35fu, 4);
        w(s.memory, s.observe, 0x259beu, seed_ptr, 4, s.gp[0]);
        s.gp[0] = s.flags.right(s.gp[0], 0x10u, 4, false);
        s.flags.logic(s.gp[0], 4);
        w(s.memory, s.observe, 0x259c5u, s.gp[4], 4, s.gp[0]);
        s.fp.push(static_cast<long double>(si(r(s.memory, s.gp[4], 4))));
        s.fp.status &= ~0x200u;
        if (s.flags.sf != s.flags.of)
            s.fp.st(0) = add(s.fp.st(0), ext(f(r(s.memory, 0x46a0c8u, 4))));
        s.fp.st(0) = mul(s.fp.st(0), ext(f(r(s.memory, 0x46a160u, 4))));
        s.fp.push(ext(f(r(s.memory, s.gp[4] + 0xcu, 4))));
        s.fp.status &= ~0x200u;
        s.fp.st(0) = sub(s.fp.st(0), ext(f(r(s.memory, s.gp[4] + 8u, 4))));
        s.fp.st(1) = mul(s.fp.st(1), s.fp.st(0));
        s.fp.pop();
        s.fp.st(0) = add(s.fp.st(0), ext(f(r(s.memory, s.gp[4] + 8u, 4))));
        s.gp[1] = s.pop();
        s.pop();
        s.gp[4] += 8u;
        owner_.cursor = 0x259e8u;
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
} // namespace halo2::native_frame_lcg_random_range
