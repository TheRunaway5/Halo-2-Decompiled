#pragma once

#include "physics/runtime/native_tu15_frame_dirty_islands_fast.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>

namespace halo2::native_frame_dirty_islands_fast {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{}, busy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame dirty islands fast: calls=%llu direct=%llu policy=%llu busy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_DIRTY_ISLANDS_FAST", "HALO2_REFERENCE_DIRTY_ISLANDS_FAST",
                "HALO2_REFERENCE_FRAME_WORLD_UPDATE", "HALO2_REFERENCE_WORLD_UPDATE",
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
    bool invoke(State &s, Request req) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const Word top = req.gp[4];
        if (!native_motion_transfer::admit_depths(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 4u || (top & 3u) || top - 4u < owner_.low || top > owner_.high ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word pending{}, running{};
        if (!owner_.bank.try_write_extent(top - 4u, 4u) ||
            !try_u8(0x56dfccu, pending)) {
            if (stats) ++stats->policy;
            return false;
        }
        if ((pending & 0xffu) != 0u) {
            if (!try_u8(0x48b873u, running)) {
                if (stats) ++stats->policy;
                return false;
            }
            if ((running & 0xffu) == 0u) {
                // Dirty islands actually need collection: decline cleanly to full handler.
                if (stats) ++stats->busy;
                return false;
            }
        }
        s.gp = req.gp;
        s.flags.cf = req.flags.cf;
        s.flags.pf = req.flags.pf;
        s.flags.af = req.flags.af;
        s.flags.zf = req.flags.zf;
        s.flags.sf = req.flags.sf;
        s.flags.of = req.flags.of;
        owner_.cursor = req.site;
        s.push(req.site, req.resume);
        s.set(0, pending, 1, 0);
        s.gp[4] = s.flags.minus(s.gp[4], 0x424u, 4);
        s.flags.logic(s.reg(0, 1, 0), 1);
        if (!s.flags.zf) {
            s.set(0, running, 1, 0);
            s.flags.logic(s.reg(0, 1, 0), 1);
        }
        s.gp[4] = s.flags.plus(s.gp[4], 0x424u, 4);
        s.pop();
        owner_.cursor = 0x282fc9u;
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
} // namespace halo2::native_frame_dirty_islands_fast
