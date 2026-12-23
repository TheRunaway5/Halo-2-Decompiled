#pragma once

#include "physics/runtime/native_tu15_frame_mp_variant_property.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_mp_variant_property {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame mp variant property: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_MP_VARIANT_PROPERTY",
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
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 12u || (top & 3u) || top - 12u < owner_.low || top > owner_.high ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word globals{}, idx{}, engine{}, count{};
        if (!owner_.bank.try_write_extent(top - 12u, 12u) ||
            !owner_.unwatched(owner_.receipts, top - 12u, 12u) ||
            !read_u32(0x4f63b8u, globals) || globals > 0xffffffffu - 0xc1fu ||
            !read_u32(globals + 0xc14u, idx) ||
            idx > 0x3fffffffu || (0x56dfa0u + idx * 4u) < 0x56dfa0u ||
            !read_u32(0x56dfa0u + idx * 4u, engine)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (engine != 0u) {
            if (!read_u32(globals + 0xc18u, count)) {
                if (stats) ++stats->policy;
                return false;
            }
            const std::int32_t cnt_s = static_cast<std::int32_t>(count);
            if (cnt_s > 0) {
                if (cnt_s > 0x10000 || globals > 0xffffffffu - 0xc20u - static_cast<Word>(cnt_s) * 16u ||
                    !owner_.bank.try_read_view(globals + 0xc20u, static_cast<Word>(cnt_s) * 16u).has_value()) {
                    if (stats) ++stats->policy;
                    return false;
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
        s.push(0x160e50u, s.gp[7]);
        s.gp[7] = globals;
        s.gp[1] = idx;
        s.gp[2] = engine;
        s.gp[0] = s.flags.logic(0u, 4);
        s.flags.logic(s.gp[2], 4);
        Word exit_pc = 0x160e9cu;
        if (!s.flags.zf) {
            s.push(0x160e6au, s.gp[6]);
            s.gp[6] = count;
            s.gp[1] = s.flags.logic(0u, 4);
            s.flags.logic(s.gp[6], 4);
            if (!s.flags.zf && (s.flags.sf == s.flags.of)) {
                s.gp[2] = s.gp[7] + 0xc20u;
                bool hit = false;
                for (;;) {
                    s.flags.minus(r(s.memory, s.gp[2], 2), s.reg(3, 2, 0), 2);
                    if (s.flags.zf) { hit = true; break; }
                    s.gp[1] = s.flags.increment(s.gp[1], 4, false);
                    s.gp[2] = s.flags.plus(s.gp[2], 0x10u, 4);
                    s.flags.minus(s.gp[1], s.gp[6], 4);
                    if (s.flags.sf == s.flags.of) break;
                }
                if (hit) {
                    s.gp[1] = s.flags.shift(s.gp[1], 4u, 4);
                    s.gp[0] = 0xc1cu + s.gp[1] + s.gp[7];
                } else {
                    exit_pc = 0x160e8fu;
                }
            }
            s.gp[6] = s.pop();
        }
        s.gp[7] = s.pop();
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
} // namespace halo2::native_frame_mp_variant_property
