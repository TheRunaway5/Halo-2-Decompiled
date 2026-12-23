#pragma once

#include "physics/runtime/native_tu15_frame_scenario_team_color_lookup.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_scenario_team_color_lookup {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame scenario team color lookup: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_SCENARIO_TEAM_COLOR_LOOKUP",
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
        const Word out = req.gp[0];
        const std::int32_t idx = static_cast<std::int32_t>(req.gp[1]);
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 16u || (top & 3u) || top - 16u < owner_.low || top > owner_.high ||
            out > 0xffffffffu - 0xbu ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word active{}, def_ptr{};
        if (!owner_.bank.try_write_extent(top - 16u, 16u) ||
            !owner_.unwatched(owner_.receipts, top - 16u, 16u) ||
            !owner_.bank.try_write_extent(out, 0xcu) ||
            !owner_.unwatched(owner_.receipts, out, 0xcu) ||
            !read_u32(0x4ecc20u, active) ||
            !read_u32(0x474c70u, def_ptr) || def_ptr > 0xffffffffu - 0xbu ||
            !owner_.bank.try_read_view(def_ptr, 0xcu).has_value()) {
            if (stats) ++stats->policy;
            return false;
        }
        if (active != 0u) {
            Word globals{}, count{}, base{};
            if (!read_u32(0x4ecc1cu, globals)) {
                if (stats) ++stats->policy;
                return false;
            }
            if (idx >= 0) {
                if (globals > 0xffffffffu - 0x167u || !read_u32(globals + 0x160u, count)) {
                    if (stats) ++stats->policy;
                    return false;
                }
                if (idx < static_cast<std::int32_t>(count)) {
                    if (!read_u32(globals + 0x164u, base)) {
                        if (stats) ++stats->policy;
                        return false;
                    }
                    const Word elem = base + static_cast<Word>(idx) * 12u;
                    if (elem > 0xffffffffu - 0xbu ||
                        !owner_.bank.try_read_view(elem, 0xcu).has_value()) {
                        if (stats) ++stats->policy;
                        return false;
                    }
                }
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
        s.push(0x1aa2b0u, s.gp[3]);
        s.gp[3] = active;
        s.flags.logic(s.gp[3], 4);
        s.push(0x1aa2b9u, s.gp[6]);
        s.push(0x1aa2bau, s.gp[7]);
        s.gp[7] = def_ptr;
        s.gp[2] = r(s.memory, def_ptr, 4);
        s.gp[6] = r(s.memory, def_ptr + 4u, 4);
        s.gp[7] = r(s.memory, def_ptr + 8u, 4);
        if (!s.flags.zf) {
            s.flags.logic(s.gp[1], 4);
            s.gp[3] = r(s.memory, 0x4ecc1cu, 4);
            if (s.flags.sf == s.flags.of) {
                s.flags.minus(s.gp[1], r(s.memory, 0x160u + s.gp[3], 4), 4);
                if (s.flags.sf != s.flags.of) {
                    s.gp[2] = r(s.memory, 0x164u + s.gp[3], 4);
                    s.gp[1] = s.gp[1] + s.gp[1] * 2u;
                    s.gp[1] = s.gp[2] + s.gp[1] * 4u;
                    s.gp[2] = r(s.memory, s.gp[1], 4);
                    s.gp[6] = r(s.memory, 4u + s.gp[1], 4);
                    s.gp[7] = r(s.memory, 8u + s.gp[1], 4);
                }
            }
        }
        s.gp[1] = s.gp[0];
        w(s.memory, s.observe, 0x1aa2f3u, s.gp[1], 4, s.gp[2]);
        w(s.memory, s.observe, 0x1aa2f5u, 4u + s.gp[1], 4, s.gp[6]);
        w(s.memory, s.observe, 0x1aa2f8u, 8u + s.gp[1], 4, s.gp[7]);
        s.gp[7] = s.pop();
        s.gp[6] = s.pop();
        s.gp[3] = s.pop();
        s.pop();
        owner_.cursor = 0x1aa2feu;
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
} // namespace halo2::native_frame_scenario_team_color_lookup
