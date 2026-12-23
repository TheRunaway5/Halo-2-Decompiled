#pragma once

#include "gameplay/native_tu15_x87_helpers.hpp"
#include "physics/runtime/native_tu15_frame_crt_ftol2.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <array>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_crt_ftol2 {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame crt ftol2: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_CRT_FTOL2",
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

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
inline std::uint64_t integer_spill64_hw(long double x, std::uint16_t &status) {
    std::int64_t result;
    std::uint16_t actual;
    asm volatile("fldt %2\n\tfistpq %0\n\tfnstsw %1"
                 : "=m"(result), "=m"(actual) : "m"(x) : "st");
    status = std::uint16_t((status & ~0x200u) | (actual & 0x200u));
    return std::bit_cast<std::uint64_t>(result);
}
#endif

template<class World> class Scope {
    const Owner owner_;
    const Services &live_;
    const World &world_;
    const Provider *previous_ = Provider::current;
    const Provider provider_{this, [](const void *p, State &s, Request r) {
        return static_cast<const Scope *>(p)->invoke(s, r);
    }};
    bool invoke(State &s, Request req) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const Word top = req.gp[4];
        // Site 0x2a357d has an observer intercept in physics_live_world_tu15.cpp.
        if (req.site == 0x2a357du ||
            s.fp.count < 1u ||
            !native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 0x40u || (top & 3u) || top - 0x40u < owner_.low || top > owner_.high ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (!owner_.bank.try_write_extent(top - 0x40u, 0x40u) ||
            !owner_.unwatched(owner_.receipts, top - 0x40u, 0x40u)) {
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
        s.push(0x32cc0cu, s.reg(5, 4, 0));
        s.set(5, s.reg(4, 4, 0), 4, 0);
        s.set(4, s.flags.minus(s.reg(4, 4, 0), 0x20u, 4), 4, 0);
        s.set(4, s.flags.logic(s.reg(4, 4, 0) & 0xfffffff0u, 4), 4, 0);
        s.fp.push(s.fp.st(0));
        s.fp.status &= ~0x200u;
        w(s.memory, s.observe, 0x32cc17u, 0x18u + s.gp[4], 4,
          native_tu15_x87::single_spill(s.fp.st(0), s.fp.status));
        {
            const std::uint64_t q = integer_spill64_hw(s.fp.st(0), s.fp.status);
            w(s.memory, s.observe, 0x32cc1bu, 0x10u + s.gp[4], 4, Word(q & 0xffffffffu));
            w(s.memory, s.observe, 0x32cc1bu, 0x14u + s.gp[4], 4, Word(q >> 32));
            s.fp.pop();
        }
        {
            std::array<std::byte, 8> qb{};
            s.memory.read(0x10u + s.gp[4], qb);
            std::int64_t qi{};
            std::memcpy(&qi, qb.data(), 8u);
            s.fp.push(static_cast<long double>(qi));
            s.fp.status &= ~0x200u;
        }
        s.set(2, r(s.memory, 0x18u + s.gp[4], 4), 4, 0);
        s.set(0, r(s.memory, 0x10u + s.gp[4], 4), 4, 0);
        s.flags.logic(s.reg(0, 4, 0), 4);
        bool do_adjust = !s.flags.zf;
        if (!do_adjust) {
            s.set(2, r(s.memory, 0x14u + s.gp[4], 4), 4, 0);
            s.flags.logic(s.reg(2, 4, 0) & 0x7fffffffu, 4);
            if (!s.flags.zf) {
                do_adjust = true;
            } else {
                w(s.memory, s.observe, 0x32cc77u, 0x18u + s.gp[4], 4,
                  native_tu15_x87::single_spill(s.fp.st(0), s.fp.status));
                s.fp.pop();
                w(s.memory, s.observe, 0x32cc7bu, 0x18u + s.gp[4], 4,
                  native_tu15_x87::single_spill(s.fp.st(0), s.fp.status));
                s.fp.pop();
            }
        }
        if (do_adjust) {
            s.fp.st(1) = sub(s.fp.st(1), s.fp.st(0));
            s.fp.pop();
            s.flags.logic(s.reg(2, 4, 0), 4);
            auto adc0 = [&](unsigned reg) {
                const Word a = s.reg(reg, 4, 0);
                const std::uint64_t full = std::uint64_t(a) + unsigned(s.flags.cf);
                const Word x = Word(full);
                s.flags.cf = full > 0xffffffffull;
                s.flags.of = ((~a & (a ^ x)) & 0x80000000u) != 0;
                s.flags.af = ((a ^ x) & 16u) != 0;
                s.flags.result(x, 4);
                s.set(reg, x, 4, 0);
            };
            if (s.flags.sf) {
                w(s.memory, s.observe, 0x32cc35u, s.gp[4], 4,
                  native_tu15_x87::single_spill(s.fp.st(0), s.fp.status));
                s.fp.pop();
                s.set(1, r(s.memory, s.gp[4], 4), 4, 0);
                s.set(1, s.flags.logic(s.reg(1, 4, 0) ^ 0x80000000u, 4), 4, 0);
                s.set(1, s.flags.plus(s.reg(1, 4, 0), 0x7fffffffu, 4), 4, 0);
                adc0(0);
                s.set(2, r(s.memory, 0x14u + s.gp[4], 4), 4, 0);
                adc0(2);
            } else {
                w(s.memory, s.observe, 0x32cc53u, s.gp[4], 4,
                  native_tu15_x87::single_spill(s.fp.st(0), s.fp.status));
                s.fp.pop();
                s.set(1, r(s.memory, s.gp[4], 4), 4, 0);
                s.set(1, s.flags.plus(s.reg(1, 4, 0), 0x7fffffffu, 4), 4, 0);
                s.set(0, s.flags.borrow(s.reg(0, 4, 0), 0u, 4), 4, 0);
                s.set(2, r(s.memory, 0x14u + s.gp[4], 4), 4, 0);
                s.set(2, s.flags.borrow(s.reg(2, 4, 0), 0u, 4), 4, 0);
            }
        }
        s.gp[4] = s.gp[5];
        s.gp[5] = s.pop();
        s.pop();
        owner_.cursor = 0x32cc80u;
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
} // namespace halo2::native_frame_crt_ftol2
