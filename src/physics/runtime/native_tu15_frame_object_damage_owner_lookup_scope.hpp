#pragma once

#include "physics/runtime/native_tu15_frame_object_damage_owner_lookup.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_object_damage_owner_lookup {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame object damage owner lookup: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_OBJECT_DAMAGE_OWNER_LOOKUP",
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
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 8u || (top & 3u) || top - 8u < owner_.low || top > owner_.high - 8u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word cur{}, out_ptr{};
        if (!writable(top - 8u, 8u) || !read_u32(top, cur) || !read_u32(top + 4u, out_ptr)) {
            if (stats) ++stats->policy;
            return false;
        }
        // Read-only pre-validation of the parent walk and output extents (max 64 hops).
        unsigned hops = 0u;
        bool valid = false;
        for (;;) {
            if (cur == 0xffffffffu) {
                Word def_ptr{}, tmp{};
                if (read_u32(0x473980u, def_ptr) && def_ptr <= 0xffffffffu - 11u &&
                    read_u32(def_ptr, tmp) && read_u32(def_ptr + 4u, tmp) && read_u32(def_ptr + 8u, tmp) &&
                    writable(out_ptr, 12u)) {
                    valid = true;
                }
                break;
            }
            Word tbl{}, arr{}, obj{};
            std::uint8_t kind{};
            if (!read_u32(0x4ecbd0u, tbl) || tbl > 0xffffffffu - 0x47u || !read_u32(tbl + 0x44u, arr)) break;
            const Word slot_off = (cur & 0xffffu) * 12u + 8u;
            if (std::uint64_t(arr) + slot_off + 4ull > 0x100000000ull ||
                !read_u32(arr + slot_off, obj) || obj > 0xffffffffu - 0x24bu ||
                !read_u8(obj + 0xaau, kind)) break;
            const Word bit = 1u << (kind & 31u);
            if (bit & 3u) {
                Word parent{};
                if (!read_u32(obj + 0x248u, parent)) break;
                if (parent != 0xffffffffu) {
                    if (hops == 0u && !writable(top, 4u)) break;
                    if (++hops >= 64u) break;
                    cur = parent;
                    continue;
                }
                Word f12c{}, f13c{}, ftmp{};
                std::uint16_t f16{};
                if (!read_u32(obj + 0x12cu, f12c) || !read_u32(obj + 0x13cu, f13c)) break;
                if (f12c != 0xffffffffu || f13c != 0xffffffffu) {
                    if (read_u16(obj + 0x138u, f16) && writable(out_ptr, 10u)) valid = true;
                } else {
                    if (read_u32(obj + 0xc8u, ftmp) && read_u32(obj + 0xc4u, ftmp) &&
                        read_u16(obj + 0xc2u, f16) && writable(out_ptr, 10u)) valid = true;
                }
                break;
            }
            Word ftmp{};
            std::uint16_t f16{};
            if (read_u32(obj + 0xc8u, ftmp) && read_u32(obj + 0xc4u, ftmp) &&
                read_u16(obj + 0xc2u, f16) && writable(out_ptr, 10u)) valid = true;
            break;
        }
        if (!valid) {
            if (stats) ++stats->policy;
            return false;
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
        Word exit_pc = 0xd8c99u;
        for (;;) {
            s.push(0xd8c20u, s.reg(6, 4, 0));
            s.set(6, r(s.memory, 0x8u + s.gp[4], 4), 4, 0);
            s.flags.minus(s.reg(6, 4, 0), 0xffffffffu, 4);
            if (s.flags.zf) {
                s.set(1, r(s.memory, 0x473980u, 4), 4, 0);
                s.set(0, r(s.memory, s.gp[1], 4), 4, 0);
                s.set(2, r(s.memory, 0xcu + s.gp[4], 4), 4, 0);
                w(s.memory, s.observe, 0xd8cccu, s.gp[2], 4, s.reg(0, 4, 0));
                s.set(0, r(s.memory, 0x4u + s.gp[1], 4), 4, 0);
                w(s.memory, s.observe, 0xd8cd1u, 0x4u + s.gp[2], 4, s.reg(0, 4, 0));
                s.set(1, r(s.memory, 0x8u + s.gp[1], 4), 4, 0);
                w(s.memory, s.observe, 0xd8cd7u, 0x8u + s.gp[2], 4, s.reg(1, 4, 0));
                s.set(6, s.pop(), 4, 0);
                exit_pc = 0xd8cdbu;
                break;
            }
            s.set(1, r(s.memory, 0x4ecbd0u, 4), 4, 0);
            s.set(2, r(s.memory, 0x44u + s.gp[1], 4), 4, 0);
            s.set(0, s.reg(6, 4, 0), 4, 0);
            s.set(0, s.flags.logic(s.reg(0, 4, 0) & 0xffffu, 4), 4, 0);
            s.set(0, s.gp[0] + s.gp[0] * 2u, 4, 0);
            s.set(0, r(s.memory, 0x8u + s.gp[2] + s.gp[0] * 4u, 4), 4, 0);
            s.set(1, r(s.memory, 0xaau + s.gp[0], 1), 1, 0);
            s.set(2, 0x1u, 4, 0);
            s.set(2, s.flags.shift(s.reg(2, 4, 0), s.reg(1, 1, 0), 4), 4, 0);
            s.flags.logic(s.reg(2, 1, 0) & 0x3u, 1);
            bool use_fallback = s.flags.zf;
            if (!use_fallback) {
                s.set(1, r(s.memory, 0x248u + s.gp[0], 4), 4, 0);
                s.flags.minus(s.reg(1, 4, 0), 0xffffffffu, 4);
                if (!s.flags.zf) {
                    s.set(6, s.pop(), 4, 0);
                    w(s.memory, s.observe, 0xd8c63u, 0x4u + s.gp[4], 4, s.reg(1, 4, 0));
                    continue;
                }
                s.flags.minus(r(s.memory, 0x12cu + s.gp[0], 4), 0xffffffffu, 4);
                if (s.flags.zf) {
                    s.flags.minus(r(s.memory, 0x13cu + s.gp[0], 4), 0xffffffffu, 4);
                    if (s.flags.zf) use_fallback = true;
                }
            }
            if (!use_fallback) {
                s.set(1, r(s.memory, 0xcu + s.gp[4], 4), 4, 0);
                w(s.memory, s.observe, 0xd8c82u, 0x4u + s.gp[1], 4, s.reg(6, 4, 0));
                s.set(2, r(s.memory, 0x13cu + s.gp[0], 4), 4, 0);
                w(s.memory, s.observe, 0xd8c8bu, s.gp[1], 4, s.reg(2, 4, 0));
                s.set(0, r(s.memory, 0x138u + s.gp[0], 2), 2, 0);
                w(s.memory, s.observe, 0xd8c94u, 0x8u + s.gp[1], 2, s.reg(0, 2, 0));
                s.set(6, s.pop(), 4, 0);
                exit_pc = 0xd8c99u;
            } else {
                s.set(2, r(s.memory, 0xc8u + s.gp[0], 4), 4, 0);
                s.set(1, r(s.memory, 0xcu + s.gp[4], 4), 4, 0);
                w(s.memory, s.observe, 0xd8ca6u, 0x4u + s.gp[1], 4, s.reg(2, 4, 0));
                s.set(2, r(s.memory, 0xc4u + s.gp[0], 4), 4, 0);
                w(s.memory, s.observe, 0xd8cafu, s.gp[1], 4, s.reg(2, 4, 0));
                s.set(0, r(s.memory, 0xc2u + s.gp[0], 2), 2, 0);
                w(s.memory, s.observe, 0xd8cb8u, 0x8u + s.gp[1], 2, s.reg(0, 2, 0));
                s.set(6, s.pop(), 4, 0);
                exit_pc = 0xd8cbdu;
            }
            break;
        }
        s.pop();
        s.gp[4] += 8u;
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
} // namespace halo2::native_frame_object_damage_owner_lookup
