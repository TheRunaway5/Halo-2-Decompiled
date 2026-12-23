#pragma once

#include "physics/runtime/native_tu15_frame_simplex_face_refine.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/native_tu15_simplex_face_refine_source_owner.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>

namespace halo2::native_frame_simplex_face_refine {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame simplex face refine: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_SIMPLEX_FACE_REFINE",
                "HALO2_REFERENCE_SIMPLEX_FACE_REFINE",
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
        if (!native_motion_transfer::admit_depths_upto<World, 6>(world_, owner_, live_, s, req.cursor) ||
            !native_raw_x87_detail::supported(s) ||
            std::endian::native != std::endian::little ||
            top < 0x40u || (top & 3u) || top - 0x40u < owner_.low || top > owner_.high - 8u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        const Word ebp = top - 8u;
        const Word frame_low = (ebp & 0xfffffff0u) - 0x20u;
        Word scores_ptr{};
        if (!owner_.bank.try_write_extent(frame_low, top - frame_low) ||
            !owner_.unwatched(owner_.receipts, frame_low, top - frame_low)) {
            if (stats) ++stats->policy;
            return false;
        }
        const auto scv = owner_.bank.try_read_view(top + 4u, 4u);
        if (!scv) {
            if (stats) ++stats->policy;
            return false;
        }
        std::memcpy(&scores_ptr, scv->data(), 4u);
        if (scores_ptr > 0xffffffffu - 11u ||
            !owner_.bank.try_write_extent(scores_ptr, 12u) ||
            !owner_.unwatched(owner_.receipts, scores_ptr, 12u)) {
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
        native_simplex_face_refine_detail::run_private_owner(s);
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
} // namespace halo2::native_frame_simplex_face_refine
