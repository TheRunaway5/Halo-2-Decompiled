#pragma once

#include "physics/runtime/native_tu15_frame_lens_resource.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_lens_resource {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame lens resource: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_LENS_RESOURCE", "HALO2_REFERENCE_LENS_RESOURCE",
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
        // MCC canonical_cache intercepts at 0xd5506u and 0x1185f3u must never be bypassed.
        if (req.site == 0xd5506u || req.site == 0x1185f3u ||
            !native_motion_transfer::admit_depths(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 8u || (top & 3u) || top - 8u < owner_.low || top > owner_.high ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word tags{}, def{}, count{}, arr{};
        const Word tidx = req.gp[0] & 0xffffu;
        if (!owner_.bank.try_write_extent(top - 8u, 8u) ||
            !owner_.unwatched(owner_.receipts, top - 8u, 8u) ||
            !try_u32(0x4f0414u, tags) ||
            !try_u32(tags + (tidx << 4u) + 8u, def)) {
            if (stats) ++stats->policy;
            return false;
        }
        const std::int16_t slot = static_cast<std::int16_t>(req.gp[1] & 0xffffu);
        if (def != 0u && slot >= 0) {
            if (!try_u32(def + 0x44u, count)) {
                if (stats) ++stats->policy;
                return false;
            }
            if (static_cast<std::int32_t>(slot) < std::bit_cast<std::int32_t>(count)) {
                if (!try_u32(def + 0x48u, arr)) {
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
        s.gp[0] = s.flags.logic(s.gp[0] & 0xffffu, 4);
        s.gp[0] = s.flags.shift(s.gp[0], 4u, 4);
        s.gp[2] = def;
        s.gp[0] = s.flags.logic(0u, 4);
        s.flags.logic(s.gp[2], 4);
        if (!s.flags.zf) {
            s.flags.logic(s.reg(1, 2, 0), 2);
            if (s.flags.sf == s.flags.of) {
                s.push(0x13a04du, s.gp[6]);
                s.gp[6] = count;
                s.gp[1] = static_cast<Word>(static_cast<std::int32_t>(slot));
                s.flags.minus(s.gp[1], s.gp[6], 4);
                s.gp[6] = s.pop();
                if (s.flags.sf != s.flags.of) {
                    s.gp[0] = arr;
                    s.gp[1] = s.flags.product(s.gp[1], 0x74u);
                    s.gp[1] = s.flags.plus(s.gp[1], s.gp[0], 4);
                    s.gp[0] = s.gp[1];
                }
            }
        }
        s.pop();
        owner_.cursor = 0x13a063u;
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
} // namespace halo2::native_frame_lens_resource
