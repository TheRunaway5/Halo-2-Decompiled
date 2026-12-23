#pragma once

#include "physics/runtime/native_tu15_frame_unit_seat_weapon_ready.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_unit_seat_weapon_ready {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame unit seat weapon ready: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_UNIT_SEAT_WEAPON_READY",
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
            top < 12u || (top & 3u) || top - 12u < owner_.low || top > owner_.high - 4u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word tbl{}, arr{}, tags{}, obj{}, tag_h{}, tag{}, seats_base{}, tmp{};
        std::uint16_t seat_arg{}, idx16{};
        const Word slot_off = (req.gp[0] & 0xffffu) * 12u + 8u;
        if (!owner_.bank.try_write_extent(top - 12u, 12u) ||
            !owner_.unwatched(owner_.receipts, top - 12u, 12u) ||
            !read_u32(0x4ecbd0u, tbl) || tbl > 0xffffffffu - 0x47u ||
            !read_u32(tbl + 0x44u, arr) || !read_u32(0x4f0414u, tags) ||
            std::uint64_t(arr) + slot_off + 4ull > 0x100000000ull ||
            !read_u32(arr + slot_off, obj) || obj > 0xffffffffu - 0x187u ||
            !read_u32(obj, tag_h) || !read_u32(obj + 0x184u, tmp) ||
            !read_u32(0x46a0d0u, tmp) || !read_u16(top, seat_arg)) {
            if (stats) ++stats->policy;
            return false;
        }
        const Word tag_off = (tag_h & 0xffffu) * 16u + 8u;
        if (std::uint64_t(tags) + tag_off + 4ull > 0x100000000ull ||
            !read_u32(tags + tag_off, tag) || tag > 0xffffffffu - 0x2d3u ||
            !read_u32(tag + 0x2ccu, seats_base)) {
            if (stats) ++stats->policy;
            return false;
        }
        const Word seat_addr = Word(Word(std::int32_t(std::int16_t(seat_arg)) << 6) + seats_base);
        if (seat_addr > 0xffffffffu - 0xbu || !read_u16(seat_addr + 0xau, idx16)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (idx16 != 0xffffu) {
            Word lim{};
            if (!read_u32(tag + 0x2d0u, lim)) {
                if (stats) ++stats->policy;
                return false;
            }
            const std::int32_t sidx = std::int32_t(std::int16_t(idx16));
            if (sidx < std::int32_t(lim)) {
                const Word flag_addr = Word(Word(sidx * 0x34) + obj + 0x1a5u);
                std::uint8_t b{};
                if (!read_u8(flag_addr, b)) {
                    if (stats) ++stats->policy;
                    return false;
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
        s.set(1, r(s.memory, 0x4ecbd0u, 4), 4, 0);
        s.set(2, r(s.memory, 0x44u + s.gp[1], 4), 4, 0);
        s.set(1, r(s.memory, 0x4f0414u, 4), 4, 0);
        s.set(0, s.flags.logic(s.reg(0, 4, 0) & 0xffffu, 4), 4, 0);
        s.set(0, s.gp[0] + s.gp[0] * 2u, 4, 0);
        s.push(0x108b77u, s.reg(6, 4, 0));
        s.set(6, r(s.memory, 0x8u + s.gp[2] + s.gp[0] * 4u, 4), 4, 0);
        s.set(0, r(s.memory, s.gp[6], 4), 4, 0);
        s.set(0, s.flags.logic(s.reg(0, 4, 0) & 0xffffu, 4), 4, 0);
        s.set(0, s.flags.shift(s.reg(0, 4, 0), 4u, 4), 4, 0);
        s.set(2, r(s.memory, 0x8u + s.gp[0] + s.gp[1], 4), 4, 0);
        s.set(1, Word(std::int32_t(std::int16_t(r(s.memory, 0x8u + s.gp[4], 2)))), 4, 0);
        s.set(0, r(s.memory, 0x2ccu + s.gp[2], 4), 4, 0);
        s.set(1, s.flags.shift(s.reg(1, 4, 0), 6u, 4), 4, 0);
        s.set(1, s.flags.plus(s.reg(1, 4, 0), s.reg(0, 4, 0), 4), 4, 0);
        s.set(1, r(s.memory, 0xau + s.gp[1], 2), 2, 0);
        s.flags.minus(s.reg(1, 2, 0), 0xffffffffu, 2);
        s.set(0, 1u, 1, 0);
        if (!s.flags.zf) {
            s.push(0x108ba6u, s.reg(7, 4, 0));
            s.set(7, r(s.memory, 0x2d0u + s.gp[2], 4), 4, 0);
            s.set(1, Word(std::int32_t(std::int16_t(s.reg(1, 2, 0)))), 4, 0);
            s.flags.minus(s.reg(1, 4, 0), s.reg(7, 4, 0), 4);
            s.set(7, s.pop(), 4, 0);
            if (s.flags.sf != s.flags.of) {
                s.set(1, s.flags.product(s.reg(1, 4, 0), 0x34u), 4, 0);
                s.set(2, r(s.memory, 0x1a5u + s.gp[1] + s.gp[6], 1), 1, 0);
                s.flags.logic(s.reg(2, 1, 0), 1);
                if (!s.flags.zf) s.set(0, s.flags.logic(0u, 1), 1, 0);
            }
        }
        s.xmm[0] = _mm_set_ss(f(r(s.memory, 0x184u + s.gp[6], 4)));
        s.flags.scalar_compare(s.xmm[0], _mm_set_ss(f(r(s.memory, 0x46a0d0u, 4))), false);
        s.set(6, s.pop(), 4, 0);
        if (!s.flags.cf) s.set(0, s.flags.logic(0u, 1), 1, 0);
        s.pop();
        s.gp[4] += 4u;
        owner_.cursor = 0x108bd9u;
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
} // namespace halo2::native_frame_unit_seat_weapon_ready
