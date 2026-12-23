#pragma once

#include "physics/runtime/native_tu15_frame_body_constraint_find_fast.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_body_constraint_find_fast {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, busy{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame body constraint find fast: calls=%llu direct=%llu busy=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_BODY_CONSTRAINT_FIND_FAST",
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
    bool read_u32(Word addr, Word &out) const {
        if (addr > 0xffffffffu - 3u) return false;
        const auto v = owner_.bank.try_read_view(addr, 4u);
        if (!v) return false;
        std::memcpy(&out, v->data(), 4u);
        return true;
    }
    bool read_u16(Word addr, std::uint16_t &out) const {
        if (addr > 0xffffffffu - 1u) return false;
        const auto v = owner_.bank.try_read_view(addr, 2u);
        if (!v) return false;
        std::memcpy(&out, v->data(), 2u);
        return true;
    }
    bool invoke(State &s, Request req) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const Word top = req.gp[4];
        const Word body = req.gp[0];
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 24u || (top & 3u) || top - 24u < owner_.low || top > owner_.high - 4u ||
            body > 0xffffffffu - 0x23u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word list_h{}, tbl{}, arr{};
        std::uint16_t count_w{};
        if (!owner_.bank.try_write_extent(top - 24u, 24u) ||
            !owner_.unwatched(owner_.receipts, top - 24u, 24u) ||
            !read_u32(body + 0x20u, list_h)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (list_h != 0xffffffffu) {
            // TU15 remapped global: selected(0x526490u, TitleUpdate15)
            // Let's handle only the empty list_h == -1 fast path safely, unless verified!
            if (stats) ++stats->busy;
            return false;
        }
        (void)tbl; (void)arr; (void)count_w;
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
        s.push(0x1dd710u, s.gp[1]);
        s.push(0x1dd711u, s.gp[3]);
        s.push(0x1dd712u, s.gp[5]);
        s.gp[5] = list_h;
        s.push(0x1dd716u, s.gp[6]);
        s.gp[6] = s.gp[1];
        s.gp[1] = s.flags.logic(0u, 4);
        s.push(0x1dd71bu, s.gp[7]);
        w(s.memory, s.observe, 0x1dd71cu, s.gp[4] + 0x10u, 4, s.gp[1]);
        s.flags.minus(s.gp[5], 0xffffffffu, 4);
        s.gp[0] = s.flags.logic(0u, 4);
        s.flags.minus(s.gp[1], s.gp[0], 4);
        s.gp[7] = s.pop();
        s.gp[6] = s.pop();
        s.gp[5] = s.pop();
        s.gp[0] = s.flags.logic(s.gp[0] | 0xffffffffu, 4);
        s.gp[3] = s.pop();
        s.gp[1] = s.pop();
        s.pop();
        s.gp[4] += 4u;
        owner_.cursor = 0x1dd7a2u;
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
} // namespace halo2::native_frame_body_constraint_find_fast
