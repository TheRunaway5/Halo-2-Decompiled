#pragma once

#include "physics/runtime/native_tu15_frame_havok_static_addr_check.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_havok_static_addr_check {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame havok static addr check: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_HAVOK_STATIC_ADDR_CHECK",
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
            top < 8u || (top & 3u) || top - 8u < owner_.low || top > owner_.high - 4u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word arg{}, limit_sz{};
        std::uint8_t active_b{};
        if (!owner_.bank.try_write_extent(top - 8u, 8u) ||
            !owner_.unwatched(owner_.receipts, top - 8u, 8u) ||
            !read_u32(top, arg)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (static_cast<std::int32_t>(arg) >= static_cast<std::int32_t>(0x80061000u)) {
            if (!read_u8(0x556588u, active_b) || !read_u32(0x5565acu, limit_sz)) {
                if (stats) ++stats->policy;
                return false;
            }
        }
        s.gp = req.gp;
        s.flags.cf = req.flags.cf;
        s.flags.pf = req.flags.pf;
        s.flags.af = req.flags.af;
        s.flags.zf = req.flags.zf;
        s.flags.sf = req.flags.sf;
        s.flags.of = req.flags.of;
        owner_.cursor = req.site;
        s.push(req.site, req.resume);
        s.push(0x283450u, s.gp[6]);
        s.gp[6] = arg;
        s.flags.minus(s.gp[6], 0x80061000u, 4);
        Word exit_pc{};
        if (s.flags.sf != s.flags.of) {
            s.gp[0] = 0x80061000u;
            s.gp[1] = s.flags.logic(0u, 4);
            s.flags.minus(s.gp[0], s.gp[6], 4);
            s.set(1, s.flags.zf, 1, 0);
            s.set(0, s.reg(1, 1, 0), 1, 0);
            s.gp[6] = s.pop();
            exit_pc = 0x28346cu;
        } else {
            s.set(0, active_b, 1, 0);
            s.gp[1] = limit_sz;
            s.set(2, s.reg(0, 1, 0), 1, 0);
            s.set(2, s.flags.minus(0u, s.reg(2, 1, 0), 1), 1, 0);
            s.gp[2] = s.flags.borrow(s.gp[2], s.gp[2], 4);
            s.gp[2] = s.flags.logic(s.gp[2] & s.gp[1], 4);
            s.gp[2] = s.flags.plus(s.gp[2], 0x80061000u, 4);
            s.flags.minus(s.gp[6], s.gp[2], 4);
            if (!s.flags.zf && (s.flags.sf == s.flags.of)) {
                s.set(0, s.flags.minus(0u, s.reg(0, 1, 0), 1), 1, 0);
                s.gp[0] = s.flags.borrow(s.gp[0], s.gp[0], 4);
                s.gp[0] = s.flags.logic(s.gp[0] & s.gp[1], 4);
                s.gp[0] = s.flags.plus(s.gp[0], 0x80061000u, 4);
                s.gp[1] = s.flags.logic(0u, 4);
                s.flags.minus(s.gp[0], s.gp[6], 4);
                s.set(1, s.flags.zf, 1, 0);
                s.set(0, s.reg(1, 1, 0), 1, 0);
                s.gp[6] = s.pop();
                exit_pc = 0x28349fu;
            } else {
                s.gp[0] = s.gp[6];
                s.gp[1] = s.flags.logic(0u, 4);
                s.flags.minus(s.gp[0], s.gp[6], 4);
                s.set(1, s.flags.zf, 1, 0);
                s.set(0, s.reg(1, 1, 0), 1, 0);
                s.gp[6] = s.pop();
                exit_pc = 0x2834acu;
            }
        }
        s.pop();
        owner_.cursor = exit_pc;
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
} // namespace halo2::native_frame_havok_static_addr_check
