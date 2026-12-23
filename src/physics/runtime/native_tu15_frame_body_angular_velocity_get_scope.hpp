#pragma once

#include "physics/runtime/native_tu15_frame_body_angular_velocity_get.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_body_angular_velocity_get {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame body angular velocity get: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_BODY_ANGULAR_VELOCITY_GET",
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
        const Word dst = req.gp[1];
        const Word cont = req.gp[2];
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 4u || (top & 3u) || top - 4u < owner_.low || top > owner_.high ||
            dst > 0xffffffffu - 11u || cont > 0xffffffffu - 0x73u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word arr{}, body{};
        std::uint8_t flag{};
        const Word off = Word(Word(req.gp[0] * 3u) << 5u);
        if (!owner_.bank.try_write_extent(top - 4u, 4u) ||
            !owner_.unwatched(owner_.receipts, top - 4u, 4u) ||
            !owner_.bank.try_write_extent(dst, 12u) ||
            !owner_.unwatched(owner_.receipts, dst, 12u) ||
            !read_u32(cont + 0x70u, arr) ||
            !read_u32(Word(0x40u + off + arr), body) ||
            body > 0xffffffffu - 0x40u || !read_u8(body + 0x40u, flag)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (flag == 0u) {
            Word motion{};
            if (!read_u32(body + 0x3cu, motion) || motion > 0xffffffffu - 0x5bu ||
                !owner_.bank.try_read_view(motion + 0x50u, 12u)) {
                if (stats) ++stats->policy;
                return false;
            }
        } else {
            Word def{};
            if (!read_u32(0x474d04u, def) || def > 0xffffffffu - 11u ||
                !owner_.bank.try_read_view(def, 12u)) {
                if (stats) ++stats->policy;
                return false;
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
        s.set(2, r(s.memory, 0x70u + s.gp[2], 4), 4, 0);
        s.set(0, s.gp[0] + s.gp[0] * 2u, 4, 0);
        s.set(0, s.flags.shift(s.reg(0, 4, 0), 5u, 4), 4, 0);
        s.set(0, r(s.memory, 0x40u + s.gp[0] + s.gp[2], 4), 4, 0);
        s.set(2, r(s.memory, 0x40u + s.gp[0], 1), 1, 0);
        s.flags.logic(s.reg(2, 1, 0), 1);
        Word exit_pc;
        if (s.flags.zf) {
            s.set(0, r(s.memory, 0x3cu + s.gp[0], 4), 4, 0);
            s.xmm[0] = _mm_set_ss(f(r(s.memory, 0x58u + s.gp[0], 4)));
            s.xmm[1] = _mm_set_ss(f(r(s.memory, 0x54u + s.gp[0], 4)));
            s.set(0, s.flags.plus(s.reg(0, 4, 0), 0x50u, 4), 4, 0);
            s.set(0, r(s.memory, s.gp[0], 4), 4, 0);
            w(s.memory, s.observe, 0x1d8da6u, s.gp[1], 4, s.reg(0, 4, 0));
            w(s.memory, s.observe, 0x1d8da8u, 0x4u + s.gp[1], 4, u(_mm_cvtss_f32(s.xmm[1])));
            w(s.memory, s.observe, 0x1d8dadu, 0x8u + s.gp[1], 4, u(_mm_cvtss_f32(s.xmm[0])));
            exit_pc = 0x1d8db2u;
        } else {
            s.set(2, r(s.memory, 0x474d04u, 4), 4, 0);
            s.set(0, r(s.memory, s.gp[2], 4), 4, 0);
            w(s.memory, s.observe, 0x1d8dbbu, s.gp[1], 4, s.reg(0, 4, 0));
            s.set(0, r(s.memory, 0x4u + s.gp[2], 4), 4, 0);
            w(s.memory, s.observe, 0x1d8dc0u, 0x4u + s.gp[1], 4, s.reg(0, 4, 0));
            s.set(2, r(s.memory, 0x8u + s.gp[2], 4), 4, 0);
            w(s.memory, s.observe, 0x1d8dc6u, 0x8u + s.gp[1], 4, s.reg(2, 4, 0));
            exit_pc = 0x1d8dc9u;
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
} // namespace halo2::native_frame_body_angular_velocity_get
