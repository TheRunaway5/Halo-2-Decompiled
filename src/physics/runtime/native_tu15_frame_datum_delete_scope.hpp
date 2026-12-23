#pragma once

#include "physics/runtime/native_tu15_frame_datum_delete.hpp"
#include "physics/runtime/native_observed_datum_delete.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_datum_delete {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame datum delete: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_DATUM_DELETE", "HALO2_REFERENCE_DATUM_DELETE",
                "HALO2_REFERENCE_UPDATE_COMMON", "HALO2_VERIFY_UPDATE_COMMON",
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
    bool invoke(State &s, Request r) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const Word top = r.gp[4];
        const Word pool = r.gp[2];
        if (!native_motion_transfer::admit(world_, owner_, live_, s, r.cursor) ||
            std::endian::native != std::endian::little ||
            top < 20u || (top & 3u) || top - 20u < owner_.low || top > owner_.high ||
            pool > 0xffffffffu - 0x4bu ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        const auto read_u = [&](Word addr, unsigned width, Word &out) -> bool {
            if (addr > 0xffffffffu - (width - 1u)) return false;
            const auto view = owner_.bank.try_read_view(addr, width);
            if (!view || view->size() != width) return false;
            out = 0u;
            std::memcpy(&out, view->data(), width);
            return true;
        };
        if (!owner_.bank.try_write_extent(top - 20u, 20u) ||
            !owner_.bank.try_write_extent(pool, 0x4cu)) {
            if (stats) ++stats->policy;
            return false;
        }
        using native_object_update::DataArray;
        Word data = 0u, stride = 0u, flags_byte = 0u, bits = 0u, first_unalloc = 0u;
        if (!read_u(pool + offsetof(DataArray, data), 4u, data) ||
            !read_u(pool + offsetof(DataArray, datum_size), 4u, stride) ||
            !read_u(pool + 0x2au, 1u, flags_byte) ||
            !read_u(pool + offsetof(DataArray, in_use_bits), 4u, bits) ||
            !read_u(pool + offsetof(DataArray, first_unallocated), 4u, first_unalloc) ||
            stride < 2u || stride > 65536u) {
            if (stats) ++stats->policy;
            return false;
        }
        const Word idx = r.gp[0] & 0xffffu;
        const std::uint64_t off = std::uint64_t(stride) * idx;
        if (off + stride > 0x100000000ull - data) {
            if (stats) ++stats->policy;
            return false;
        }
        const Word record = Word(data + off);
        const bool poison = ((flags_byte >> 3) & 1u) != 0u;
        if (poison && (s.other_flags & 0x400u)) {
            if (stats) ++stats->policy;
            return false;
        }
        const Word bitmap_addr = bits + (idx >> 5) * 4u;
        if (bits > 0xffffffffu - (idx >> 5) * 4u - 3u ||
            !owner_.bank.try_write_extent(record, poison ? stride : 2u) ||
            !owner_.bank.try_write_extent(bitmap_addr, 4u)) {
            if (stats) ++stats->policy;
            return false;
        }
        const auto overlaps = [](Word a, Word asz, Word b, Word bsz) {
            return std::uint64_t(a) < std::uint64_t(b) + bsz && std::uint64_t(b) < std::uint64_t(a) + asz;
        };
        const Word rec_sz = poison ? stride : 2u;
        if (overlaps(top - 20u, 20u, pool, 0x4cu) ||
            overlaps(top - 20u, 20u, record, rec_sz) ||
            overlaps(top - 20u, 20u, bitmap_addr, 4u) ||
            overlaps(pool, 0x4cu, record, rec_sz) ||
            overlaps(pool, 0x4cu, bitmap_addr, 4u)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (idx + 1u == first_unalloc) {
            Word cur_unalloc = first_unalloc;
            Word cur_rec = record;
            bool bounded = false;
            for (unsigned steps = 0; steps < 64u; ++steps) {
                cur_rec -= stride;
                --cur_unalloc;
                if (std::bit_cast<std::int32_t>(cur_unalloc) <= 0) {
                    bounded = true;
                    break;
                }
                Word header_salt = 0u;
                if (!read_u(cur_rec, 2u, header_salt)) break;
                if (header_salt != 0u) {
                    bounded = true;
                    break;
                }
            }
            if (!bounded) {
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
        native_observed_datum_delete::erase<true, SourcePhysicsContactImage::TitleUpdate15>(s);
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
} // namespace halo2::native_frame_datum_delete
