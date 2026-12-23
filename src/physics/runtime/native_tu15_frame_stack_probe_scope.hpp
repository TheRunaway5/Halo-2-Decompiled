#pragma once

#include "physics/runtime/native_tu15_frame_stack_probe.hpp"
#include "physics/runtime/native_tu15_stack_probe_abi.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>

namespace halo2::native_frame_stack_probe {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame stack probe: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_STACK_PROBE", "HALO2_REFERENCE_STACK_PROBE",
                "HALO2_REFERENCE_UPDATE_COMMON", "HALO2_VERIFY_UPDATE_COMMON",
                "HALO2_REFERENCE_FRAME_WORDS", "HALO2_REFERENCE_WRITE_DISPATCH",
                "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES", "HALO2_REFERENCE_SCALAR_STACK_POPS",
                "HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS", "HALO2_REFERENCE_SCOPED_ACCESS",
                "HALO2_REFERENCE_EMPTY_FP_TRANSFER", "HALO2_REFERENCE_SCALAR_VECTOR_READS",
                "HALO2_REFERENCE_DIRECT_WRITE_FUSION", "HALO2_REFERENCE_WARM_SCALAR_STORE",
                "HALO2_CENSUS_NATIVE_BRIDGES", "HALO2_LIVE_DISPATCH_STATS"})
            if (std::getenv(key)) return true;
        return native_motion_transfer::reference() ||
               native_page_window_detail::reference_mode();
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
        const Word bytes = r.gp[0];
        if (!native_motion_transfer::admit(world_, owner_, live_, s, r.cursor) ||
            !native_partition_temporary_detail::admitted_census(s, 0x32a660u, 0x32a6a0u) ||
            std::endian::native != std::endian::little ||
            bytes > 65536u || top < 8u || (top & 3u) || top > owner_.high ||
            bytes > top - 4u || top - bytes - 4u < owner_.low ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (!owner_.bank.try_write_extent(top - 4u, 4u)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (bytes) {
            if (!owner_.bank.try_write_extent(top - bytes - 4u, 4u)) {
                if (stats) ++stats->policy;
                return false;
            }
            if (bytes < 4096u) {
                if (!owner_.bank.try_read_view(top - bytes, 4u)) {
                    if (stats) ++stats->policy;
                    return false;
                }
            } else {
                if (top - 8u < owner_.low || !owner_.bank.try_write_extent(top - 8u, 4u)) {
                    if (stats) ++stats->policy;
                    return false;
                }
                Word cur = top;
                Word rem = bytes;
                do {
                    cur -= 4096u;
                    rem -= 4096u;
                    if (!owner_.bank.try_read_view(cur, 4u)) {
                        if (stats) ++stats->policy;
                        return false;
                    }
                } while (rem >= 4096u);
                cur -= rem;
                if (!owner_.bank.try_read_view(cur, 4u)) {
                    if (stats) ++stats->policy;
                    return false;
                }
            }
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
        native_stack_probe_detail::run_admitted(s, native_page_window_detail::Noop{});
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
} // namespace halo2::native_frame_stack_probe
