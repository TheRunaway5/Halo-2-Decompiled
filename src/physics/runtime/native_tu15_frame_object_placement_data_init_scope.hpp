#pragma once

#include "physics/runtime/native_tu15_frame_object_placement_data_init.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_object_placement_data_init {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame object placement data init: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_OBJECT_PLACEMENT_DATA_INIT",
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
    bool writable(Word addr, Word size) const {
        return addr <= 0xffffffffu - (size - 1u) &&
               owner_.bank.try_write_extent(addr, size) &&
               owner_.unwatched(owner_.receipts, addr, size);
    }
    bool invoke(State &s, Request req) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const Word top = req.gp[4];
        const Word dst = req.gp[6];
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 32u || (top & 3u) || top - 32u < owner_.low || top > owner_.high - 12u ||
            dst > 0xffffffffu - 0xc3u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u) || (s.other_flags & 1024u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word fwd_ptr{}, up_ptr{}, tag_id{}, owner_h{}, pos_ptr{}, tmp{};
        if (!writable(top - 32u, 32u) || !writable(dst, 0xc4u) ||
            !read_u32(0x474d08u, fwd_ptr) || fwd_ptr > 0xffffffffu - 11u || !owner_.bank.try_read_view(fwd_ptr, 12u) ||
            !read_u32(0x474d10u, up_ptr) || up_ptr > 0xffffffffu - 11u || !owner_.bank.try_read_view(up_ptr, 12u) ||
            !read_u32(0x46a0d0u, tmp) ||
            !read_u32(top, tag_id) || !read_u32(top + 4u, owner_h) || !read_u32(top + 8u, pos_ptr)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (pos_ptr != 0u && (pos_ptr > 0xffffffffu - 11u || !owner_.bank.try_read_view(pos_ptr, 12u))) {
            if (stats) ++stats->policy;
            return false;
        }
        // Precheck inlined 0xbcdf0(owner_h, 0xffffffffu) and object fields.
        if (owner_h != 0xffffffffu) {
            Word tbl{}, limit{};
            if (!read_u32(0x4ecbd0u, tbl) || tbl > 0xffffffffu - 0x47u || !read_u32(tbl + 0x38u, limit)) {
                if (stats) ++stats->policy;
                return false;
            }
            const Word idx = owner_h & 0xffffu;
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
                if (salt != 0u && std::int32_t(std::int16_t(salt)) == (std::int32_t(owner_h) >> 16)) {
                    std::uint8_t kind{};
                    Word obj{};
                    if (rec > 0xffffffffu - 11u || !read_u8(rec + 3u, kind) || !read_u32(rec + 8u, obj)) {
                        if (stats) ++stats->policy;
                        return false;
                    }
                    if (obj != 0u) {
                        std::uint8_t b{};
                        std::uint16_t w16{};
                        if (obj > 0xffffffffu - 0x13fu || !read_u8(obj + 0xc0u, b) || !read_u8(obj + 0xaau, b) ||
                            !read_u32(obj + 0x13cu, tmp) || !read_u16(obj + 0x138u, w16)) {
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
        s.set(2, r(s.memory, 0x474d08u, 4), 4, 0);
        s.push(0xb9966u, s.reg(3, 4, 0));
        s.set(0, s.flags.logic(0u, 4), 4, 0);
        s.xmm[0] = _mm_set_ss(f(r(s.memory, 0x46a0d0u, 4)));
        s.push(0xb9971u, s.reg(5, 4, 0));
        s.set(5, r(s.memory, 0x10u + s.gp[4], 4), 4, 0);
        s.push(0xb9976u, s.reg(7, 4, 0));
        s.set(1, 0x31u, 4, 0);
        s.set(7, s.reg(6, 4, 0), 4, 0);
        while (s.gp[1]) {
            w(s.memory, s.observe, 0xb997eu, s.gp[7], 4, s.gp[0]);
            s.gp[7] += 4u;
            --s.gp[1];
        }
        s.set(0, r(s.memory, 0x10u + s.gp[4], 4), 4, 0);
        w(s.memory, s.observe, 0xb9984u, s.gp[6], 4, s.reg(0, 4, 0));
        s.set(7, s.flags.logic(0u, 4), 4, 0);
        w(s.memory, s.observe, 0xb9988u, 0xcu + s.gp[6], 4, s.reg(7, 4, 0));
        w(s.memory, s.observe, 0xb998bu, 0x18u + s.gp[6], 4, s.reg(7, 4, 0));
        s.set(0, r(s.memory, s.gp[2], 4), 4, 0);
        s.set(1, 0x28u + s.gp[6], 4, 0);
        w(s.memory, s.observe, 0xb9993u, s.gp[1], 4, s.reg(0, 4, 0));
        s.set(0, r(s.memory, 0x4u + s.gp[2], 4), 4, 0);
        w(s.memory, s.observe, 0xb9998u, 0x4u + s.gp[1], 4, s.reg(0, 4, 0));
        s.set(2, r(s.memory, 0x8u + s.gp[2], 4), 4, 0);
        w(s.memory, s.observe, 0xb999eu, 0x8u + s.gp[1], 4, s.reg(2, 4, 0));
        s.set(1, r(s.memory, 0x474d10u, 4), 4, 0);
        s.set(2, r(s.memory, s.gp[1], 4), 4, 0);
        s.set(0, 0x34u + s.gp[6], 4, 0);
        w(s.memory, s.observe, 0xb99acu, s.gp[0], 4, s.reg(2, 4, 0));
        s.set(2, r(s.memory, 0x4u + s.gp[1], 4), 4, 0);
        w(s.memory, s.observe, 0xb99b1u, 0x4u + s.gp[0], 4, s.reg(2, 4, 0));
        s.set(1, r(s.memory, 0x8u + s.gp[1], 4), 4, 0);
        w(s.memory, s.observe, 0xb99b7u, 0x8u + s.gp[0], 4, s.reg(1, 4, 0));
        s.set(3, s.flags.logic(s.reg(3, 4, 0) | 0xffffffffu, 4), 4, 0);
        w(s.memory, s.observe, 0xb99bdu, 0x58u + s.gp[6], 4, u(_mm_cvtss_f32(s.xmm[0])));
        w(s.memory, s.observe, 0xb99c2u, 0x74u + s.gp[6], 4, s.reg(7, 4, 0));
        w(s.memory, s.observe, 0xb99c5u, 0xb4u + s.gp[6], 2, s.reg(3, 2, 0));
        s.push(0xb99ccu, s.reg(3, 4, 0));
        s.set(0, s.reg(5, 4, 0), 4, 0);
        w(s.memory, s.observe, 0xb99cfu, 0x14u + s.gp[6], 1, 0u);
        s.push(0xb99d3u, 0xb99d8u);
        // Inline 0xbcdf0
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
        // Tail of 0xb9960
        s.flags.minus(s.reg(0, 4, 0), s.reg(7, 4, 0), 4);
        w(s.memory, s.observe, 0xb99dau, 0x64u + s.gp[6], 4, s.reg(3, 4, 0));
        w(s.memory, s.observe, 0xb99ddu, 0x5cu + s.gp[6], 4, s.reg(3, 4, 0));
        if (!s.flags.zf) {
            s.set(1, r(s.memory, 0x18u + s.gp[6], 4), 4, 0);
            w(s.memory, s.observe, 0xb99e5u, 0x60u + s.gp[6], 4, s.reg(5, 4, 0));
            s.set(2, r(s.memory, 0xc0u + s.gp[0], 1), 1, 0);
            s.set(2, s.flags.right(s.reg(2, 1, 0), 2u, 1, false), 1, 0);
            s.flags.logic(s.reg(2, 1, 0) & 1u, 1);
            if (!s.flags.zf) s.set(1, s.flags.logic(s.reg(1, 4, 0) | 0x20u, 4), 4, 0);
            else s.set(1, s.flags.logic(s.reg(1, 4, 0) & 0xffffffdfu, 4), 4, 0);
            w(s.memory, s.observe, 0xb99feu, 0x18u + s.gp[6], 4, s.reg(1, 4, 0));
            s.set(1, r(s.memory, 0xaau + s.gp[0], 1), 1, 0);
            s.set(2, 1u, 4, 0);
            s.set(2, s.flags.shift(s.reg(2, 4, 0), s.reg(1, 1, 0), 4), 4, 0);
            s.flags.logic(s.reg(2, 1, 0) & 3u, 1);
            if (!s.flags.zf) {
                s.set(1, r(s.memory, 0x13cu + s.gp[0], 4), 4, 0);
                w(s.memory, s.observe, 0xb9a19u, 0x5cu + s.gp[6], 4, s.reg(1, 4, 0));
                s.set(2, Word(std::int32_t(std::int16_t(r(s.memory, 0x138u + s.gp[0], 2)))), 4, 0);
                w(s.memory, s.observe, 0xb9a23u, 0x64u + s.gp[6], 4, s.reg(2, 4, 0));
            }
        } else {
            w(s.memory, s.observe, 0xb9a28u, 0x60u + s.gp[6], 4, s.reg(3, 4, 0));
        }
        s.set(0, r(s.memory, 0x18u + s.gp[4], 4), 4, 0);
        s.flags.logic(s.reg(0, 4, 0), 4);
        if (!s.flags.zf) {
            s.set(2, r(s.memory, s.gp[0], 4), 4, 0);
            s.set(1, 0x68u + s.gp[6], 4, 0);
            w(s.memory, s.observe, 0xb9a38u, s.gp[1], 4, s.reg(2, 4, 0));
            s.set(2, r(s.memory, 0x4u + s.gp[0], 4), 4, 0);
            w(s.memory, s.observe, 0xb9a3du, 0x4u + s.gp[1], 4, s.reg(2, 4, 0));
            s.set(0, r(s.memory, 0x8u + s.gp[0], 4), 4, 0);
            w(s.memory, s.observe, 0xb9a43u, 0x8u + s.gp[1], 4, s.reg(0, 4, 0));
        } else {
            w(s.memory, s.observe, 0xb9a48u, 0x6cu + s.gp[6], 4, s.reg(3, 4, 0));
            w(s.memory, s.observe, 0xb9a4bu, 0x68u + s.gp[6], 4, s.reg(3, 4, 0));
            w(s.memory, s.observe, 0xb9a4eu, 0x70u + s.gp[6], 2, s.reg(3, 2, 0));
        }
        s.set(7, s.pop(), 4, 0);
        w(s.memory, s.observe, 0xb9a53u, 0xau + s.gp[6], 1, s.reg(3, 1, 0));
        w(s.memory, s.observe, 0xb9a56u, 0xbu + s.gp[6], 1, s.reg(3, 1, 0));
        w(s.memory, s.observe, 0xb9a59u, 0x8u + s.gp[6], 2, s.reg(3, 2, 0));
        w(s.memory, s.observe, 0xb9a5du, 0x4u + s.gp[6], 4, s.reg(3, 4, 0));
        s.set(5, s.pop(), 4, 0);
        w(s.memory, s.observe, 0xb9a61u, 0x10u + s.gp[6], 4, s.reg(3, 4, 0));
        w(s.memory, s.observe, 0xb9a64u, 0xb8u + s.gp[6], 1, 0u);
        s.set(3, s.pop(), 4, 0);
        s.pop();
        s.gp[4] += 12u;
        owner_.cursor = 0xb9a6cu;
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
} // namespace halo2::native_frame_object_placement_data_init
