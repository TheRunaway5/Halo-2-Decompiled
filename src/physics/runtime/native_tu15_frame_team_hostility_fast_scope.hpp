#pragma once

#include "physics/runtime/native_tu15_frame_team_hostility_fast.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_team_hostility_fast {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, busy{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame team hostility fast: calls=%llu direct=%llu busy=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_TEAM_HOSTILITY_FAST",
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
    bool invoke(State &s, Request req) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const Word top = req.gp[4];
        const std::int16_t t1 = static_cast<std::int16_t>(req.gp[1] & 0xffffu);
        const std::int16_t t2 = static_cast<std::int16_t>(req.gp[6] & 0xffffu);
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 0x10u || (top & 3u) || top - 0x10u < owner_.low || top > owner_.high ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (!owner_.bank.try_write_extent(top - 0x10u, 0x10u) ||
            !owner_.unwatched(owner_.receipts, top - 0x10u, 0x10u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word globals{}, mode{}, ai_globals{}, bitword{};
        if (t1 != -1 && t2 != -1) {
            if (!try_u32(0x4f3218u, globals) || !try_u32(globals + 8u, mode)) {
                if (stats) ++stats->policy;
                return false;
            }
            if (mode == 2u) {
                // MP team check calls 0x160a60 -> decline cleanly
                if (stats) ++stats->busy;
                return false;
            }
            if (mode == 1u && t1 >= 0 && t1 < 16 && t2 >= 0 && t2 < 16) {
                const Word bit_idx = (static_cast<Word>(t1) << 4u) + static_cast<Word>(t2);
                if (!try_u32(0x5020c4u, ai_globals) ||
                    !try_u32(ai_globals + 0xc4u + (bit_idx >> 5u) * 4u, bitword)) {
                    if (stats) ++stats->policy;
                    return false;
                }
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
        s.flags.minus(s.reg(1, 2, 0), 0xffffu, 2);
        s.set(0, 1u, 1, 0);
        Word exit_pc = 0x1e787cu;
        if (s.flags.zf) {
            s.set(0, 1u, 1, 0);
            goto done;
        }
        s.flags.minus(s.reg(6, 2, 0), 0xffffu, 2);
        if (s.flags.zf) {
            s.set(0, 1u, 1, 0);
            goto done;
        }
        s.gp[2] = mode;
        s.flags.minus(mode, 1u, 4);
        if (s.flags.zf) {
            s.flags.logic(s.reg(1, 2, 0), 2);
            if (s.flags.sf != s.flags.of) goto done;
            s.flags.minus(s.reg(1, 2, 0), 0x10u, 2);
            if (s.flags.sf == s.flags.of) goto done;
            s.flags.logic(s.reg(6, 2, 0), 2);
            if (s.flags.sf != s.flags.of) goto done;
            s.flags.minus(s.reg(6, 2, 0), 0x10u, 2);
            if (s.flags.sf == s.flags.of) goto done;
            s.gp[2] = static_cast<Word>(static_cast<std::int32_t>(t1));
            s.gp[1] = ai_globals;
            s.gp[0] = static_cast<Word>(static_cast<std::int32_t>(t2));
            s.gp[2] = s.flags.shift(s.gp[2], 4u, 4);
            s.gp[1] = s.flags.plus(s.gp[1], 0xc4u, 4);
            s.gp[2] = s.flags.plus(s.gp[2], s.gp[0], 4);
            s.push(0x1e7859u, s.gp[1]);
            s.push(0x1e785au, 0x1e785fu);
            // Inlined 0xc1e90
            const Word base_ptr = s.gp[1];
            s.gp[1] = s.flags.logic(s.gp[2] & 0x1fu, 4);
            s.gp[0] = s.flags.shift(1u, s.reg(1, 1, 0), 4);
            s.gp[1] = base_ptr;
            s.gp[2] = s.flags.right(s.gp[2], 5u, 4, true);
            s.gp[0] = s.flags.logic(s.gp[0] & bitword, 4);
            s.gp[0] = s.flags.minus(0u, s.gp[0], 4);
            s.gp[0] = s.flags.borrow(s.gp[0], s.gp[0], 4);
            s.gp[0] = s.flags.minus(0u, s.gp[0], 4);
            s.pop();
            s.gp[4] += 4u;
            // Post-call negation
            s.set(0, s.flags.minus(0u, s.reg(0, 1, 0), 1), 1, 0);
            s.set(0, s.flags.borrow(s.reg(0, 1, 0), s.reg(0, 1, 0), 1), 1, 0);
            s.set(0, s.flags.increment(s.reg(0, 1, 0), 1, false), 1, 0);
            exit_pc = 0x1e7865u;
            goto done;
        }
        s.flags.minus(mode, 2u, 4);
        // mode != 1 && mode != 2
        s.flags.minus(s.reg(1, 2, 0), s.reg(6, 2, 0), 2);
        s.set(0, !s.flags.zf, 1, 0);
        exit_pc = 0x1e7879u;
    done:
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
} // namespace halo2::native_frame_team_hostility_fast
