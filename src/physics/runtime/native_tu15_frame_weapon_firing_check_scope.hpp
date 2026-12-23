#pragma once

#include "physics/runtime/native_tu15_frame_weapon_firing_check.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_weapon_firing_check {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame weapon firing check: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_WEAPON_FIRING_CHECK",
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
    bool try_u16(Word addr, std::uint16_t &out) const {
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
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 0x10u || (top & 3u) || top - 0x10u < owner_.low || top > owner_.high ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word pool{}, rows{}, obj{}, tag_datum{}, tags{}, tag{}, trig_count{};
        std::uint16_t tag_294{};
        const Word idx = req.gp[0] & 0xffffu;
        if (!owner_.bank.try_write_extent(top - 0x10u, 0x10u) ||
            !owner_.unwatched(owner_.receipts, top - 0x10u, 0x10u) ||
            !try_u32(0x4ecbd0u, pool) || !try_u32(pool + 0x44u, rows) ||
            !try_u32(rows + idx * 12u + 8u, obj) || !try_u32(obj, tag_datum) ||
            !try_u32(0x4f0414u, tags) ||
            !try_u32(tags + ((tag_datum & 0xffffu) << 4u) + 8u, tag) ||
            !try_u32(tag + 0x2c8u, trig_count) ||
            !try_u16(tag + 0x294u, tag_294)) {
            if (stats) ++stats->policy;
            return false;
        }
        const std::int32_t n = static_cast<std::int32_t>(trig_count);
        if (n > 0) {
            if (n > 16 || obj + 0x20cu > 0xffffffffu - static_cast<Word>(n) * 0xcu ||
                !owner_.bank.try_read_view(obj + 0x20cu, static_cast<std::size_t>(n) * 0xcu).has_value()) {
                if (stats) ++stats->policy;
                return false;
            }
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
        s.gp[0] = (tag_datum & 0xffffu) << 4u;
        s.gp[1] = obj;
        s.gp[2] = trig_count;
        s.push(0x106255u, s.gp[7]);
        s.gp[7] = tag;
        s.set(0, s.flags.logic(0u, 1), 1, 0);
        s.flags.logic(trig_count, 4);
        if (!s.flags.zf && (s.flags.sf == s.flags.of)) {
            s.push(0x106266u, s.gp[6]);
            s.gp[6] = obj + 0x20cu;
            for (;;) {
                const Word state_b = r(s.memory, s.gp[6], 1);
                s.set(1, state_b, 1, 0);
                s.flags.minus(state_b, 3u, 1);
                bool hit = s.flags.zf;
                if (!hit) { s.flags.minus(state_b, 7u, 1); hit = s.flags.zf; }
                if (!hit) { s.flags.minus(state_b, 5u, 1); hit = s.flags.zf; }
                if (!hit) { s.flags.minus(state_b, 6u, 1); hit = s.flags.zf; }
                if (!hit) {
                    s.flags.minus(state_b, 2u, 1);
                    if (s.flags.zf) {
                        s.flags.minus(tag_294, 0u, 2);
                        if (!s.flags.zf) hit = true;
                    }
                }
                if (hit) s.set(0, 1u, 1, 0);
                s.gp[6] = s.flags.plus(s.gp[6], 0xcu, 4);
                s.gp[2] = s.flags.increment(s.gp[2], 4, true);
                if (s.flags.zf) break;
            }
            s.gp[6] = s.pop();
        }
        s.gp[7] = s.pop();
        s.pop();
        owner_.cursor = 0x10629fu;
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
} // namespace halo2::native_frame_weapon_firing_check
