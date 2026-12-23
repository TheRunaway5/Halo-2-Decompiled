#pragma once

#include "physics/runtime/native_tu15_frame_object_hierarchy_root.hpp"
#include "rendering/native_tu15_object_hierarchy_root.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_object_hierarchy_root {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame object hierarchy root: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_OBJECT_HIERARCHY_ROOT",
                "HALO2_REFERENCE_OBJECT_HIERARCHY_ROOT",
                "HALO2_REFERENCE_UPDATE_COMMON", "HALO2_VERIFY_UPDATE_COMMON",
                "HALO2_REFERENCE_FRAME_WORDS", "HALO2_REFERENCE_WRITE_DISPATCH",
                "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES", "HALO2_REFERENCE_SCALAR_STACK_POPS",
                "HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS", "HALO2_REFERENCE_SCOPED_ACCESS",
                "HALO2_REFERENCE_EMPTY_FP_TRANSFER", "HALO2_REFERENCE_SCALAR_VECTOR_READS",
                "HALO2_REFERENCE_DIRECT_WRITE_FUSION", "HALO2_REFERENCE_WARM_SCALAR_STORE",
                "HALO2_CENSUS_NATIVE_BRIDGES", "HALO2_LIVE_DISPATCH_STATS"})
            if (std::getenv(key)) return true;
        return native_motion_transfer::reference() ||
               native_object_hierarchy_root_detail::reference();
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
    bool invoke(State &s, Request r) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const Word top = r.gp[4];
        if (!native_motion_transfer::admit(world_, owner_, live_, s, r.cursor) ||
            !native_object_hierarchy_root_detail::admitted(s) ||
            std::endian::native != std::endian::little ||
            top < 8u || (top & 3u) || top - 8u < owner_.low || top > owner_.high ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (!owner_.bank.try_write_extent(top - 8u, 8u)) {
            if (stats) ++stats->policy;
            return false;
        }
        const auto read_u = [&](Word addr, unsigned width, Word &out) -> bool {
            if (addr > 0xffffffffu - (width - 1u)) return false;
            if (const auto *p = owner_.bank.direct_page(addr, width)) {
                out = 0u;
                std::memcpy(&out, p->bytes + (addr & 4095u), width);
                return true;
            }
            const auto view = owner_.bank.try_read_view(addr, width);
            if (!view || view->size() != width) return false;
            out = 0u;
            std::memcpy(&out, view->data(), width);
            return true;
        };
        Word pool = 0u, headers = 0u;
        if (!read_u(0x4ecbd0u, 4u, pool) || pool > 0xffffffbbu || !read_u(pool + 0x44u, 4u, headers)) {
            if (stats) ++stats->policy;
            return false;
        }
        // Pre-validate the parent chain (bounded) so bridge() cannot throw mid-walk.
        Word obj = r.gp[1];
        bool ok = false;
        for (unsigned step = 0; step < 64u; ++step) {
            const Word row_off = (obj & 0xffffu) * 12u;
            if (headers > 0xffffffffu - row_off - 11u) break;
            Word hflags = 0u, body = 0u;
            if (!read_u(headers + row_off + 2u, 1u, hflags) ||
                !read_u(headers + row_off + 8u, 4u, body)) break;
            if (hflags & 0x10u) { ok = true; break; }
            if (body > 0xffffffebu) break;
            Word oflags = 0u;
            if (!read_u(body + 4u, 1u, oflags)) break;
            if (oflags & 1u) { ok = true; break; }
            if (!read_u(body + 0x14u, 4u, obj)) break;
            if (obj == 0xffffffffu) { ok = true; break; }
        }
        if (!ok) {
            if (stats) ++stats->policy;
            return false;
        }
        s.gp = r.gp;
        s.flags.cf = r.flags.cf;
        s.flags.pf = r.flags.pf;
        s.flags.af = r.flags.af;
        s.flags.zf = r.flags.zf;
        s.flags.sf = r.flags.sf;
        s.flags.of = r.flags.of;
        owner_.cursor = r.site;
        s.push(r.site, r.resume);
        if (!native_object_hierarchy_root_detail::bridge(s)) std::terminate();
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
} // namespace halo2::native_frame_object_hierarchy_root
