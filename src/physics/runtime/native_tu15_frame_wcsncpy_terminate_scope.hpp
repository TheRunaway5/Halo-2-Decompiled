#pragma once

#include "physics/runtime/native_tu15_frame_wcsncpy_crt_scope.hpp"
#include "physics/runtime/native_tu15_frame_wcsncpy_terminate.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_wcsncpy_terminate {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame wcsncpy terminate: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_WCSNCPY_TERMINATE",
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
        const Word cap = req.gp[6];
        const Word src = req.gp[1];
        const Word dst = req.gp[7];
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 28u || (top & 3u) || top - 28u < owner_.low || top > owner_.high ||
            cap == 0u || cap > 0x4000u ||
            s.fp.top > 7 || (s.other_flags & (0xcd5u | 1024u))) {
            if (stats) ++stats->policy;
            return false;
        }
        const Word bytes = cap * 2u;
        if (!owner_.bank.try_write_extent(top - 28u, 28u) ||
            !owner_.unwatched(owner_.receipts, top - 28u, 28u) ||
            dst > 0xffffffffu - (bytes - 1u) ||
            !owner_.bank.try_write_extent(dst, bytes) ||
            !owner_.unwatched(owner_.receipts, dst, bytes)) {
            if (stats) ++stats->policy;
            return false;
        }
        const Word count = cap - 1u;
        for (Word i = 0; i < count; ++i) {
            std::uint16_t ch{};
            if (!read_u16(src + i * 2u, ch)) {
                if (stats) ++stats->policy;
                return false;
            }
            if (ch == 0u) break;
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
        s.gp[0] = cap - 1u;
        s.push(0x1425a3u, s.gp[0]);
        s.push(0x1425a4u, s.gp[1]);
        s.push(0x1425a5u, s.gp[7]);
        s.push(0x1425a6u, 0x1425abu);
        native_frame_wcsncpy_crt::execute_wcsncpy(s);
        s.gp[4] = s.flags.plus(s.gp[4], 0xcu, 4);
        w(s.memory, s.observe, 0x1425aeu, 0xfffffffeu + s.gp[7] + s.gp[6] * 2u, 2, 0u);
        s.pop();
        owner_.cursor = 0x1425b5u;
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
} // namespace halo2::native_frame_wcsncpy_terminate
