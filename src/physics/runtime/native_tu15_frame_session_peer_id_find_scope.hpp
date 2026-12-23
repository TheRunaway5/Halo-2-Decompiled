#pragma once

#include "physics/runtime/native_tu15_frame_session_peer_id_find.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_session_peer_id_find {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame session peer id find: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_SESSION_PEER_ID_FIND",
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
    bool invoke(State &s, Request req) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const Word top = req.gp[4];
        // Decline if direction flag (DF, bit 10) is set.
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 20u || (top & 3u) || top - 20u < owner_.low || top > owner_.high - 4u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u) || (s.other_flags & 1024u)) {
            if (stats) ++stats->policy;
            return false;
        }
        const Word base = req.gp[2] + 0xdc24u;
        Word needle{};
        if (!owner_.bank.try_write_extent(top - 20u, 20u) ||
            !owner_.unwatched(owner_.receipts, top - 20u, 20u) ||
            base > 0xffffffffu - 175u || !owner_.bank.try_read_view(base, 176u) ||
            !read_u32(top, needle)) {
            if (stats) ++stats->policy;
            return false;
        }
        // Check needle readable if any of the 16 entries is active.
        const auto entries = owner_.bank.try_read_view(base, 176u);
        bool any_active = false;
        for (Word i = 0; i < 16u; ++i) {
            if (std::to_integer<std::uint8_t>((*entries)[i * 11u + 6u]) != 0u) {
                any_active = true;
                break;
            }
        }
        if (any_active && (needle > 0xffffffffu - 5u || !owner_.bank.try_read_view(needle, 6u))) {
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
        s.push(0x19dc50u, s.reg(3, 4, 0));
        s.push(0x19dc51u, s.reg(5, 4, 0));
        s.push(0x19dc52u, s.reg(6, 4, 0));
        s.set(0, s.flags.logic(s.reg(0, 4, 0) | 0xffffffffu, 4), 4, 0);
        s.set(3, s.flags.logic(0u, 4), 4, 0);
        s.push(0x19dc58u, s.reg(7, 4, 0));
        s.set(2, s.flags.plus(s.reg(2, 4, 0), 0xdc24u, 4), 4, 0);
        for (;;) {
            s.flags.minus(s.reg(0, 4, 0), 0xffffffffu, 4);
            if (!s.flags.zf) break;
            s.set(1, r(s.memory, 0x6u + s.gp[2], 1), 1, 0);
            s.flags.logic(s.reg(1, 1, 0), 1);
            if (!s.flags.zf) {
                s.set(7, r(s.memory, 0x14u + s.gp[4], 4), 4, 0);
                s.set(1, 3u, 4, 0);
                s.set(6, s.reg(2, 4, 0), 4, 0);
                s.set(5, s.flags.logic(0u, 4), 4, 0);
                while (s.gp[1]) {
                    s.flags.minus(r(s.memory, s.gp[6], 2), r(s.memory, s.gp[7], 2), 2);
                    s.gp[6] += 2u;
                    s.gp[7] += 2u;
                    --s.gp[1];
                    if (!s.flags.zf) break;
                }
                if (s.flags.zf) s.set(0, s.reg(3, 4, 0), 4, 0);
            }
            s.set(3, s.flags.increment(s.reg(3, 4, 0), 4, false), 4, 0);
            s.set(2, s.flags.plus(s.reg(2, 4, 0), 0xbu, 4), 4, 0);
            s.flags.minus(s.reg(3, 4, 0), 0x10u, 4);
            if (!s.flags.cf) break;
        }
        s.set(7, s.pop(), 4, 0);
        s.set(6, s.pop(), 4, 0);
        s.set(5, s.pop(), 4, 0);
        s.set(3, s.pop(), 4, 0);
        s.pop();
        s.gp[4] += 4u;
        owner_.cursor = 0x19dc8du;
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
} // namespace halo2::native_frame_session_peer_id_find
