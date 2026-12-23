#pragma once

#include "halo2/source_combat_action_tu15.hpp"
#include "physics/runtime/native_tu15_frame_cache_bitmap_view.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_cache_bitmap_view {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame cache bitmap view: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_CACHE_BITMAP_VIEW",
                "HALO2_REFERENCE_CACHE_BITMAP_VIEW",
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
    bool invoke(State &s, Request req) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const Word top = req.gp[4];
        const Word sp = top - 4u;
        const Word texture = req.gp[7];
        const Word output = req.gp[6];
        const Word level = req.gp[3];
        if (req.site != 0x1d2eau || req.resume != 0x1d2efu) {
            if (stats) ++stats->policy;
            return false;
        }
        if (!native_motion_transfer::admit_depths(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 0x100u || (top & 3u) || top - 0x100u < owner_.low || top > owner_.high ||
            output != sp + 0x24u || level != 0u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        const auto tv = owner_.bank.try_read_view(texture, 4u);
        Word tex_hdr{};
        if (!tv) {
            if (stats) ++stats->policy;
            return false;
        }
        std::memcpy(&tex_hdr, tv->data(), 4u);
        if ((tex_hdr & 0x70000u) != 0x40000u ||
            !owner_.bank.try_write_extent(top - 0x100u, 0x100u) ||
            !owner_.unwatched(owner_.receipts, top - 0x100u, 0x100u) ||
            !owner_.bank.try_write_extent(output, 0x1cu) ||
            !owner_.unwatched(owner_.receipts, output, 0x1cu)) {
            if (stats) ++stats->policy;
            return false;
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
        auto abi = s.save();
        source_native_cache_bitmap_view_tu15(
            s.memory, abi, SourcePhysicsFactoryFloatingPoint{0x27f, 0x1f80}, s.services, s.observe);
        s.load(abi);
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
} // namespace halo2::native_frame_cache_bitmap_view
