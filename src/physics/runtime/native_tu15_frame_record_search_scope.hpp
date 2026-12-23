#pragma once

#include "physics/runtime/native_tu15_frame_record_search.hpp"
#include "physics/runtime/native_tu15_record_search.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_record_search {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame record search: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_RECORD_SEARCH", "HALO2_REFERENCE_RECORD_SEARCH",
                "HALO2_REFERENCE_UPDATE_COMMON", "HALO2_VERIFY_UPDATE_COMMON",
                "HALO2_REFERENCE_FRAME_WORDS", "HALO2_REFERENCE_WRITE_DISPATCH",
                "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES", "HALO2_REFERENCE_SCALAR_STACK_POPS",
                "HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS", "HALO2_REFERENCE_SCOPED_ACCESS",
                "HALO2_REFERENCE_EMPTY_FP_TRANSFER", "HALO2_REFERENCE_SCALAR_VECTOR_READS",
                "HALO2_REFERENCE_DIRECT_WRITE_FUSION", "HALO2_REFERENCE_WARM_SCALAR_STORE",
                "HALO2_CENSUS_NATIVE_BRIDGES", "HALO2_LIVE_DISPATCH_STATS"})
            if (std::getenv(key)) return true;
        return native_motion_transfer::reference() ||
               native_record_search_detail::reference_mode();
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
            std::endian::native != std::endian::little ||
            top < 20u || (top & 3u) || top - 20u < owner_.low || top > owner_.high - 12u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        const auto read4 = [&](Word addr, Word &out) -> bool {
            if (addr > 0xfffffffcu) return false;
            if (const auto *p = owner_.bank.direct_page(addr, 4u)) {
                std::memcpy(&out, p->bytes + (addr & 4095u), 4u);
                return true;
            }
            const auto view = owner_.bank.try_read_view(addr, 4u);
            if (!view || view->size() != 4u) return false;
            std::memcpy(&out, view->data(), 4u);
            return true;
        };
        Word table = 0u, key = 0u, stride = 0u, count = 0u, records = 0u;
        if (!owner_.bank.try_write_extent(top - 20u, 32u) ||
            !read4(top, table) || !read4(top + 4u, key) || !read4(top + 8u, stride) ||
            table > 0xfffffff8u || !read4(table, count) || !read4(table + 4u, records)) {
            if (stats) ++stats->policy;
            return false;
        }
        // Reject table aliasing with the result slot [top, 4].
        if (table < top + 12u && top - 20u < table + 8u) {
            if (stats) ++stats->policy;
            return false;
        }
        // Dry-run the binary search (bounded <= 32 iterations) to guarantee every probe is readable.
        const auto signed_word = [](Word v) { return std::bit_cast<std::int32_t>(v); };
        Word low = 0u, high = count - 1u;
        bool endpoint = false;
        bool ok = true;
        unsigned steps = 0u;
        while (!endpoint && signed_word(low) <= signed_word(high)) {
            if (steps++ >= 32u) { ok = false; break; }
            endpoint = (low == high);
            const Word sum = high + low;
            const Word mid = (sum >> 1u) | (sum & 0x80000000u);
            const Word candidate = records + mid * stride;
            // Reject candidate aliasing the overwritten [top, 4] result cell.
            if (candidate < top + 4u && top < candidate + 4u) { ok = false; break; }
            Word value = 0u;
            if (!read4(candidate, value)) { ok = false; break; }
            if (value == key) break;
            if (signed_word(value) > signed_word(key)) high = mid - 1u;
            else if (signed_word(value) < signed_word(key)) low = mid + 1u;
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
        if (!native_record_search_detail::bridge(s)) std::terminate();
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
} // namespace halo2::native_frame_record_search
