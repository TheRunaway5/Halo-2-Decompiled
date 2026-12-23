#pragma once

#include "physics/runtime/native_tu15_frame_unit_controlling_player_lookup.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_unit_controlling_player_lookup {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame unit controlling player lookup: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_UNIT_CONTROLLING_PLAYER_LOOKUP",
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
    bool read_u8(Word addr, std::uint8_t &out) const {
        const auto v = owner_.bank.try_read_view(addr, 1u);
        if (!v) return false;
        out = std::to_integer<std::uint8_t>((*v)[0]);
        return true;
    }
    bool invoke(State &s, Request req) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const Word top = req.gp[4];
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 20u || (top & 3u) || top - 20u < owner_.low || top > owner_.high ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (!owner_.bank.try_write_extent(top - 20u, 20u) ||
            !owner_.unwatched(owner_.receipts, top - 20u, 20u)) {
            if (stats) ++stats->policy;
            return false;
        }
        // Pre-validate all reads for inlined 0xbcdf0(datum=eax, mask=3) and [obj+0x13c].
        const Word datum = req.gp[0];
        if (datum != 0xffffffffu) {
            Word tbl{}, limit{};
            if (!read_u32(0x4ecbd0u, tbl) || tbl > 0xffffffffu - 0x47u || !read_u32(tbl + 0x38u, limit)) {
                if (stats) ++stats->policy;
                return false;
            }
            const Word idx = datum & 0xffffu;
            if (std::int32_t(idx) < std::int32_t(limit)) {
                Word stride{}, base{};
                if (!read_u32(tbl + 0x24u, stride) || !read_u32(tbl + 0x44u, base)) {
                    if (stats) ++stats->policy;
                    return false;
                }
                const Word rec = Word(stride * idx + base);
                std::uint16_t salt{};
                if (!read_u16(rec, salt)) {
                    if (stats) ++stats->policy;
                    return false;
                }
                if (salt != 0u && std::int32_t(std::int16_t(salt)) == (std::int32_t(datum) >> 16)) {
                    std::uint8_t kind{};
                    if (rec > 0xffffffffu - 11u || !read_u8(rec + 3u, kind)) {
                        if (stats) ++stats->policy;
                        return false;
                    }
                    if (3u & (1u << (kind & 31u))) {
                        Word obj{}, tmp{};
                        if (!read_u32(rec + 8u, obj)) {
                            if (stats) ++stats->policy;
                            return false;
                        }
                        if (obj != 0u && (obj > 0xffffffffu - 0x13fu || !read_u32(obj + 0x13cu, tmp))) {
                            if (stats) ++stats->policy;
                            return false;
                        }
                    }
                }
            }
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
        s.push(0x1509b0u, 0x3u);
        s.push(0x1509b2u, 0x1509b7u);
        // Inline 0xbcdf0 (object body lookup with mask=3).
        s.push(0xbcdf0u, s.reg(6, 4, 0));
        s.push(0xbcdf1u, s.reg(7, 4, 0));
        s.set(6, s.reg(0, 4, 0), 4, 0);
        s.set(7, s.flags.logic(0u, 4), 4, 0);
        s.flags.minus(s.reg(6, 4, 0), 0xffffffffu, 4);
        if (!s.flags.zf) {
            s.set(2, r(s.memory, 0x4ecbd0u, 4), 4, 0);
            s.set(0, r(s.memory, 0x38u + s.gp[2], 4), 4, 0);
            s.set(1, s.reg(6, 4, 0), 4, 0);
            s.set(1, s.flags.logic(s.reg(1, 4, 0) & 0xffffu, 4), 4, 0);
            s.flags.minus(s.reg(1, 4, 0), s.reg(0, 4, 0), 4);
            if (s.flags.sf != s.flags.of) {
                s.set(0, r(s.memory, 0x24u + s.gp[2], 4), 4, 0);
                s.set(0, s.flags.product(s.reg(0, 4, 0), s.reg(1, 4, 0)), 4, 0);
                s.set(0, s.flags.plus(s.reg(0, 4, 0), r(s.memory, 0x44u + s.gp[2], 4), 4), 4, 0);
                s.set(1, r(s.memory, s.gp[0], 2), 2, 0);
                s.flags.logic(s.reg(1, 2, 0), 2);
                if (!s.flags.zf) {
                    s.set(1, Word(std::int32_t(std::int16_t(s.reg(1, 2, 0)))), 4, 0);
                    s.set(6, s.flags.right(s.reg(6, 4, 0), 16u, 4, true), 4, 0);
                    s.flags.minus(s.reg(1, 4, 0), s.reg(6, 4, 0), 4);
                    if (s.flags.zf) s.set(7, s.reg(0, 4, 0), 4, 0);
                }
            }
        }
        s.set(0, s.flags.logic(0u, 4), 4, 0);
        s.flags.logic(s.reg(7, 4, 0), 4);
        if (!s.flags.zf) {
            s.set(1, r(s.memory, 0x3u + s.gp[7], 1), 1, 0);
            s.set(2, 1u, 4, 0);
            s.set(2, s.flags.shift(s.reg(2, 4, 0), s.reg(1, 1, 0), 4), 4, 0);
            s.flags.logic(r(s.memory, 0xcu + s.gp[4], 4) & s.reg(2, 4, 0), 4);
            if (!s.flags.zf) s.set(0, r(s.memory, 0x8u + s.gp[7], 4), 4, 0);
        }
        s.set(7, s.pop(), 4, 0);
        s.set(6, s.pop(), 4, 0);
        s.pop();
        s.gp[4] += 4u;
        // Tail of 0x1509b0.
        s.set(1, s.flags.logic(s.reg(1, 4, 0) | 0xffffffffu, 4), 4, 0);
        s.flags.logic(s.reg(0, 4, 0), 4);
        Word exit_pc;
        if (!s.flags.zf) {
            s.set(0, r(s.memory, 0x13cu + s.gp[0], 4), 4, 0);
            exit_pc = 0x1509c4u;
        } else {
            s.set(0, s.reg(1, 4, 0), 4, 0);
            exit_pc = 0x1509c7u;
        }
        s.pop();
        owner_.cursor = exit_pc;
        s.fp.status = s.fp.word();
        if (stats) ++stats->direct;
        return true;
#else
        (void)s; (void)req; return false;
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
} // namespace halo2::native_frame_unit_controlling_player_lookup
