#pragma once

#include "physics/runtime/native_tu15_frame_unit_flagged_weapon_slot.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_unit_flagged_weapon_slot {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame unit flagged weapon slot: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_UNIT_FLAGGED_WEAPON_SLOT", "HALO2_REFERENCE_UNIT_FLAGGED_WEAPON_SLOT",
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
        if (!native_motion_transfer::admit_depths(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 16u || (top & 3u) || top - 16u < owner_.low || top > owner_.high ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word tbl{}, data{}, unit_obj{}, tags{};
        const Word uidx = req.gp[1] & 0xffffu;
        if (!owner_.bank.try_write_extent(top - 16u, 16u) ||
            !try_u32(0x4ecbd0u, tbl) ||
            !try_u32(tbl + 0x44u, data) ||
            !try_u32(data + (uidx + uidx * 2u) * 4u + 8u, unit_obj) ||
            !try_u32(0x4f0414u, tags)) {
            if (stats) ++stats->policy;
            return false;
        }
        // Pre-validate the slot chain read-only before mutating state
        for (Word slot = 0; slot < 4u; ++slot) {
            Word wh{};
            if (!try_u32(unit_obj + 0x218u + slot * 4u, wh)) {
                if (stats) ++stats->policy;
                return false;
            }
            if (wh == 0xffffffffu) continue;
            const Word widx = wh & 0xffffu;
            Word wobj{}, wtag{}, wdef{}, wflags{};
            if (!try_u32(data + (widx + widx * 2u) * 4u + 8u, wobj) ||
                !try_u32(wobj, wtag) ||
                !try_u32(tags + ((wtag & 0xffffu) << 4u) + 8u, wdef) ||
                !try_u32(wdef + 0x12cu, wflags)) {
                if (stats) ++stats->policy;
                return false;
            }
            if ((wflags >> 3u) & 1u) break;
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
        s.gp[0] = tbl;
        s.gp[2] = data;
        s.gp[1] = s.flags.logic(s.gp[1] & 0xffffu, 4);
        s.push(0xd233eu, s.gp[5]);
        s.push(0xd233fu, s.gp[6]);
        s.gp[1] = s.gp[1] + s.gp[1] * 2u;
        s.gp[1] = unit_obj;
        s.push(0xd2347u, s.gp[7]);
        s.gp[7] = tags;
        s.gp[5] = s.flags.logic(s.gp[5] | 0xffffffffu, 4);
        s.gp[0] = s.flags.logic(0u, 4);
        s.gp[6] = s.gp[1] + 0x218u;
        for (;;) {
            s.gp[1] = physics_step_detail::r(s.memory, s.gp[6], 4);
            s.flags.minus(s.gp[1], 0xffffffffu, 4);
            if (!s.flags.zf) {
                s.gp[1] = s.flags.logic(s.gp[1] & 0xffffu, 4);
                s.gp[1] = s.gp[1] + s.gp[1] * 2u;
                s.gp[1] = physics_step_detail::r(s.memory, s.gp[2] + s.gp[1] * 4u + 8u, 4);
                s.gp[1] = physics_step_detail::r(s.memory, s.gp[1], 4);
                s.gp[1] = s.flags.logic(s.gp[1] & 0xffffu, 4);
                s.gp[1] = s.flags.shift(s.gp[1], 4u, 4);
                s.gp[1] = physics_step_detail::r(s.memory, s.gp[1] + s.gp[7] + 8u, 4);
                s.gp[1] = physics_step_detail::r(s.memory, s.gp[1] + 0x12cu, 4);
                s.gp[1] = s.flags.right(s.gp[1], 3u, 4, false);
                s.flags.logic(s.gp[1] & 1u, 1);
                if (!s.flags.zf) break;
            }
            s.gp[0] = s.flags.increment(s.gp[0], 4, false);
            s.gp[6] = s.flags.plus(s.gp[6], 4u, 4);
            s.flags.minus(s.gp[0], 4u, 4);
            if (s.flags.sf == s.flags.of) {
                s.set(0, s.reg(5, 2, 0), 2, 0);
                break;
            }
        }
        s.gp[7] = s.pop();
        s.gp[6] = s.pop();
        s.gp[5] = s.pop();
        s.pop();
        owner_.cursor = 0xd23a0u;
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
} // namespace halo2::native_frame_unit_flagged_weapon_slot
