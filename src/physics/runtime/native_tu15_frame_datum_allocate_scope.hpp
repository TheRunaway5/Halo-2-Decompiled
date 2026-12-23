#pragma once

#include "physics/runtime/native_tu15_frame_datum_allocate.hpp"
#include "gameplay/weapons/native_tu15_effect_datum_allocate.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_datum_allocate {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame datum allocate: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_DATUM_ALLOCATE", "HALO2_REFERENCE_DATUM_ALLOCATE",
                "HALO2_REFERENCE_EFFECT_DATUM_ALLOCATE", "HALO2_REFERENCE_UPDATE_COMMON",
                "HALO2_VERIFY_UPDATE_COMMON", "HALO2_REFERENCE_FRAME_WORDS",
                "HALO2_REFERENCE_WRITE_DISPATCH", "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES",
                "HALO2_REFERENCE_SCALAR_STACK_POPS", "HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS",
                "HALO2_REFERENCE_SCOPED_ACCESS", "HALO2_REFERENCE_EMPTY_FP_TRANSFER",
                "HALO2_REFERENCE_SCALAR_VECTOR_READS", "HALO2_REFERENCE_DIRECT_WRITE_FUSION",
                "HALO2_REFERENCE_WARM_SCALAR_STORE", "HALO2_CENSUS_NATIVE_BRIDGES",
                "HALO2_LIVE_DISPATCH_STATS"})
            if (std::getenv(key)) return true;
        return native_motion_transfer::reference() ||
               native_effect_datum_allocate_detail::reference_mode();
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
        const Word pool = r.gp[2];
        if (!native_motion_transfer::admit(world_, owner_, live_, s, r.cursor) ||
            !native_effect_slot_scan_detail::admitted_protocol(s.services, s.observe) ||
            std::endian::native != std::endian::little ||
            (s.other_flags & 0x400u) ||
            top < 20u || (top & 3u) || top - 20u < owner_.low || top > owner_.high ||
            pool > 0xffffffffu - 0x4bu ||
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
        if (!owner_.bank.try_write_extent(top - 20u, 20u) ||
            !owner_.bank.try_write_extent(pool, 0x4cu)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word cap = 0u, stride = 0u, cursor = 0u, extent = 0u, rows = 0u, bitmap = 0u;
        if (!read4(pool + 0x20u, cap) || !read4(pool + 0x24u, stride) ||
            !read4(pool + 0x34u, cursor) || !read4(pool + 0x38u, extent) ||
            !read4(pool + 0x44u, rows) || !read4(pool + 0x48u, bitmap)) {
            if (stats) ++stats->policy;
            return false;
        }
        const auto s32 = [](Word v) { return std::bit_cast<std::int32_t>(v); };
        const auto overlaps = [](Word a, Word asz, Word b, Word bsz) {
            return std::uint64_t(a) < std::uint64_t(b) + bsz && std::uint64_t(b) < std::uint64_t(a) + asz;
        };
        if (overlaps(top - 20u, 20u, pool, 0x4cu)) {
            if (stats) ++stats->policy;
            return false;
        }
        // Pre-validate free-slot scan (bounded <= 64 slots) and target writes.
        Word chosen = 0xffffffffu;
        bool found = false;
        if (s32(cursor) < s32(extent)) {
            if (s32(cursor) < 0) {
                if (stats) ++stats->policy;
                return false;
            }
            Word idx = cursor;
            unsigned steps = 0u;
            while (s32(idx) < s32(extent)) {
                if (steps++ >= 64u) {
                    if (stats) ++stats->policy;
                    return false;
                }
                const Word word_off = (idx >> 5) * 4u;
                Word bits_val = 0u;
                if (bitmap > 0xffffffffu - word_off - 3u || !read4(bitmap + word_off, bits_val)) {
                    if (stats) ++stats->policy;
                    return false;
                }
                if (!(bits_val & (1u << (idx & 31u)))) {
                    chosen = idx;
                    found = (idx != 0xffffffffu);
                    break;
                }
                ++idx;
            }
        }
        if (!found) {
            if (s32(extent) < s32(cap) && extent != 0xffffffffu) {
                if (s32(extent) < 0) {
                    if (stats) ++stats->policy;
                    return false;
                }
                chosen = extent;
                found = true;
            }
        }
        if (found) {
            if (stride < 2u || stride > 65536u ||
                std::uint64_t(stride) * chosen + stride > 0x100000000ull - rows) {
                if (stats) ++stats->policy;
                return false;
            }
            const Word record = Word(rows + std::uint64_t(stride) * chosen);
            const Word bword_off = (chosen >> 5) * 4u;
            if (bitmap > 0xffffffffu - bword_off - 3u) {
                if (stats) ++stats->policy;
                return false;
            }
            const Word bword = bitmap + bword_off;
            if (!owner_.bank.try_write_extent(record, stride) ||
                !owner_.bank.try_write_extent(bword, 4u) ||
                overlaps(top - 20u, 20u, record, stride) ||
                overlaps(top - 20u, 20u, bword, 4u) ||
                overlaps(pool, 0x4cu, record, stride) ||
                overlaps(pool, 0x4cu, bword, 4u)) {
                if (stats) ++stats->policy;
                return false;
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
        Word flags = s.other_flags | s.flags.bits();
        if (!native_effect_datum_allocate_detail::try_native<true>(
                s.memory, s.gp, flags, s.services, s.observe))
            std::terminate();
        s.other_flags = flags & ~0x8d5u;
        s.flags.load(flags);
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
} // namespace halo2::native_frame_datum_allocate
