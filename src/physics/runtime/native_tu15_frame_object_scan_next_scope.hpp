#pragma once

#include "physics/runtime/native_tu15_frame_object_scan_next.hpp"
#include "physics/runtime/native_tu15_object_scan.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_object_scan_next {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame object scan next: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_OBJECT_SCAN_NEXT",
                "HALO2_REFERENCE_OBJECT_SCAN",
                "HALO2_REFERENCE_FRAME_WORDS", "HALO2_REFERENCE_WRITE_DISPATCH",
                "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES", "HALO2_REFERENCE_SCALAR_STACK_POPS",
                "HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS", "HALO2_REFERENCE_SCOPED_ACCESS",
                "HALO2_REFERENCE_EMPTY_FP_TRANSFER", "HALO2_REFERENCE_SCALAR_VECTOR_READS",
                "HALO2_REFERENCE_DIRECT_WRITE_FUSION", "HALO2_REFERENCE_WARM_SCALAR_STORE",
                "HALO2_CENSUS_NATIVE_BRIDGES", "HALO2_LIVE_DISPATCH_STATS"})
            if (std::getenv(key)) return true;
        return native_motion_transfer::reference() ||
               native_object_scan_detail::reference_mode();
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
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 24u || (top & 3u) || top - 24u < owner_.low || top > owner_.high - 4u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word scan_ptr{}, pool{}, rows{}, limit{};
        std::uint16_t cur_w{};
        if (!owner_.bank.try_write_extent(top - 20u, 20u) ||
            !owner_.unwatched(owner_.receipts, top - 20u, 20u) ||
            !read_u32(top, scan_ptr) || scan_ptr > 0xffffffffu - 0xbu ||
            !owner_.bank.try_write_extent(scan_ptr, 0xcu) ||
            !owner_.unwatched(owner_.receipts, scan_ptr, 0xcu) ||
            !read_u32(0x4ecbd0u, pool) || pool > 0xffffffffu - 0x47u ||
            !read_u32(pool + 0x44u, rows) || !read_u32(pool + 0x38u, limit) ||
            !read_u16(scan_ptr + 6u, cur_w)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (s.image != SourcePhysicsContactImage::TitleUpdate15 ||
            (s.instruction_cursor && [&] {
                for (const auto site : s.instruction_cursor->service_sites)
                    if (site >= 0xbcee0u && site <= 0xbcf65u) return true;
                return false;
            }())) {
            if (stats) ++stats->policy;
            return false;
        }
        if (limit > 0x10000u || (limit > 0u && (rows > 0xffffffffu - limit * 12u ||
            !owner_.bank.try_read_view(rows, limit * 12u).has_value()))) {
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
        if (!native_object_scan_detail::bridge(s)) std::terminate();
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
} // namespace halo2::native_frame_object_scan_next
