#pragma once

#include "gameplay/native_tu15_x87_helpers.hpp"
#include "physics/runtime/native_tu15_frame_unpack_rgb888.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_unpack_rgb888 {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame unpack rgb888: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_UNPACK_RGB888",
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
    static float single_spill(long double v) {
#if defined(__x86_64__) && !defined(_MSC_VER)
        float out{};
        asm volatile("fldt %1; fstps %0" : "=m"(out) : "m"(v) : "st");
        return out;
#else
        return static_cast<float>(v);
#endif
    }
    bool invoke(State &s, Request req) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const Word top = req.gp[4];
        const Word dst = req.gp[0];
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 8u || (top & 3u) || top - 8u < owner_.low || top > owner_.high ||
            dst > 0xffffffffu - 0xbu ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (!owner_.bank.try_write_extent(top - 8u, 8u) ||
            !owner_.unwatched(owner_.receipts, top - 8u, 8u) ||
            !owner_.bank.try_write_extent(dst, 0xcu) ||
            !owner_.unwatched(owner_.receipts, dst, 0xcu) ||
            !owner_.bank.try_read_view(0x46a0c4u, 4u).has_value() ||
            !owner_.bank.try_read_view(0x46a0c8u, 4u).has_value()) {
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
        s.push(0x1346c0u, s.gp[1]);
        const long double inv255 = ext(f(r(s.memory, 0x46a0c4u, 4)));
        const long double fix_sign = ext(f(r(s.memory, 0x46a0c8u, 4)));
        // R
        s.gp[2] = s.flags.right(s.gp[1], 0x10u, 4, false);
        s.gp[2] = s.flags.logic(s.gp[2] & 0xffu, 4);
        s.flags.logic(s.gp[2], 4);
        w(s.memory, s.observe, 0x1346ceu, s.gp[4], 4, s.gp[2]);
        s.fp.push(static_cast<long double>(si(r(s.memory, s.gp[4], 4))));
        s.fp.status &= ~0x200u;
        if (s.flags.sf != s.flags.of) s.fp.st(0) = add(s.fp.st(0), fix_sign);
        s.fp.st(0) = mul(s.fp.st(0), inv255);
        // G
        s.gp[2] = s.flags.right(s.gp[1], 8u, 4, false);
        s.gp[2] = s.flags.logic(s.gp[2] & 0xffu, 4);
        s.flags.logic(s.gp[2], 4);
        w(s.memory, s.observe, 0x1346efu, dst, 4, native_tu15_x87::single_spill(s.fp.st(0), s.fp.status));
        s.fp.pop();
        w(s.memory, s.observe, 0x1346f1u, s.gp[4], 4, s.gp[2]);
        s.fp.push(static_cast<long double>(si(r(s.memory, s.gp[4], 4))));
        s.fp.status &= ~0x200u;
        if (s.flags.sf != s.flags.of) s.fp.st(0) = add(s.fp.st(0), fix_sign);
        s.fp.st(0) = mul(s.fp.st(0), inv255);
        // B
        s.gp[1] = s.flags.logic(s.gp[1] & 0xffu, 4);
        s.flags.logic(s.gp[1], 4);
        w(s.memory, s.observe, 0x13470du, s.gp[4], 4, s.gp[1]);
        w(s.memory, s.observe, 0x134710u, dst + 4u, 4, native_tu15_x87::single_spill(s.fp.st(0), s.fp.status));
        s.fp.pop();
        s.fp.push(static_cast<long double>(si(r(s.memory, s.gp[4], 4))));
        s.fp.status &= ~0x200u;
        if (s.flags.sf != s.flags.of) s.fp.st(0) = add(s.fp.st(0), fix_sign);
        s.fp.st(0) = mul(s.fp.st(0), inv255);
        w(s.memory, s.observe, 0x134724u, dst + 8u, 4, native_tu15_x87::single_spill(s.fp.st(0), s.fp.status));
        s.fp.pop();
        s.gp[1] = s.pop();
        s.pop();
        owner_.cursor = 0x134728u;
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
} // namespace halo2::native_frame_unpack_rgb888
