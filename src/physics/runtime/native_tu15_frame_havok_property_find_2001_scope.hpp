#pragma once

#include "physics/runtime/native_tu15_frame_havok_property_find_2001.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_havok_property_find_2001 {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame havok property find 2001: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_HAVOK_PROPERTY_FIND_2001",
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
    bool invoke(State &s, Request req) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const Word top = req.gp[4];
        const Word self = req.gp[1];
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 8u || (top & 3u) || top - 8u < owner_.low || top > owner_.high ||
            self > 0xffffffffu - 0x37u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word cnt_w{};
        if (!owner_.bank.try_write_extent(top - 8u, 8u) ||
            !owner_.unwatched(owner_.receipts, top - 8u, 8u) ||
            !read_u32(self + 0x34u, cnt_w)) {
            if (stats) ++stats->policy;
            return false;
        }
        const std::int32_t cnt = std::int32_t(cnt_w);
        if (cnt > 0) {
            Word arr{};
            if (cnt > 4096 || !read_u32(self + 0x30u, arr) ||
                std::uint64_t(arr) + std::uint64_t(cnt) * 8ull > 0x100000000ull ||
                !owner_.bank.try_read_view(arr, std::size_t(cnt) * 8u)) {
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
        s.set(2, r(s.memory, 0x34u + s.gp[1], 4), 4, 0);
        s.push(0x1d7533u, s.reg(6, 4, 0));
        s.set(0, s.flags.logic(0u, 4), 4, 0);
        s.flags.logic(s.reg(2, 4, 0), 4);
        bool found = false;
        if (!s.flags.zf && (s.flags.sf == s.flags.of)) {
            s.set(6, r(s.memory, 0x30u + s.gp[1], 4), 4, 0);
            s.set(1, s.reg(6, 4, 0), 4, 0);
            do {
                s.flags.minus(r(s.memory, s.gp[1], 4), 0x2001u, 4);
                if (s.flags.zf) { found = true; break; }
                s.set(0, s.flags.increment(s.reg(0, 4, 0), 4, false), 4, 0);
                s.set(1, s.flags.plus(s.reg(1, 4, 0), 8u, 4), 4, 0);
                s.flags.minus(s.reg(0, 4, 0), s.reg(2, 4, 0), 4);
            } while (s.flags.sf != s.flags.of);
        }
        Word exit_pc;
        if (found) {
            s.set(0, r(s.memory, 0x4u + s.gp[6] + s.gp[0] * 8u, 4), 4, 0);
            s.set(6, s.pop(), 4, 0);
            exit_pc = 0x1d7559u;
        } else {
            s.set(0, s.flags.logic(0u, 4), 4, 0);
            s.set(6, s.pop(), 4, 0);
            exit_pc = 0x1d7553u;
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
} // namespace halo2::native_frame_havok_property_find_2001
