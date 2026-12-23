#pragma once

#include "physics/runtime/native_tu15_frame_player_spawn_ready_check.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_player_spawn_ready_check {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame player spawn ready check: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_PLAYER_SPAWN_READY_CHECK",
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
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 8u || (top & 3u) || top - 8u < owner_.low || top > owner_.high ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word g{}, cnt_w{};
        if (!owner_.bank.try_write_extent(top - 8u, 8u) ||
            !owner_.unwatched(owner_.receipts, top - 8u, 8u) ||
            !read_u32(0x4f3218u, g) || g > 0xffffffffu - 0x1bbu ||
            !read_u32(g + 0x1b8u, cnt_w)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (std::int32_t(cnt_w) > 0) {
            Word ptbl{}, parr{}, f2c{};
            if (!read_u32(0x4f54f4u, ptbl) || ptbl > 0xffffffffu - 0x47u ||
                !read_u32(ptbl + 0x44u, parr)) {
                if (stats) ++stats->policy;
                return false;
            }
            const Word off = (req.gp[1] & 0xffffu) * 0x21cu;
            const Word entry = Word(parr + off);
            if (entry > 0xffffffffu - 0x1adu || !read_u32(entry + 0x2cu, f2c)) {
                if (stats) ++stats->policy;
                return false;
            }
            if (f2c == 0xffffffffu && !owner_.bank.try_read_view(entry + 0x1acu, 2u)) {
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
        s.set(2, r(s.memory, 0x4f3218u, 4), 4, 0);
        s.push(0x160576u, s.reg(6, 4, 0));
        s.set(6, r(s.memory, 0x1b8u + s.gp[2], 4), 4, 0);
        s.set(0, s.flags.logic(0u, 1), 1, 0);
        s.flags.logic(s.reg(6, 4, 0), 4);
        if (!s.flags.zf && (s.flags.sf == s.flags.of)) {
            s.set(2, r(s.memory, 0x4f54f4u, 4), 4, 0);
            s.set(6, r(s.memory, 0x44u + s.gp[2], 4), 4, 0);
            s.set(1, s.flags.logic(s.reg(1, 4, 0) & 0xffffu, 4), 4, 0);
            s.set(1, s.flags.product(s.reg(1, 4, 0), 0x21cu), 4, 0);
            s.set(2, r(s.memory, 0x2cu + s.gp[1] + s.gp[6], 4), 4, 0);
            s.set(1, s.flags.plus(s.reg(1, 4, 0), s.reg(6, 4, 0), 4), 4, 0);
            s.flags.minus(s.reg(2, 4, 0), 0xffffffffu, 4);
            if (s.flags.zf) {
                s.flags.minus(r(s.memory, 0x1acu + s.gp[1], 2), 0u, 2);
                if (s.flags.zf) s.set(0, 1u, 1, 0);
            }
        }
        s.set(6, s.pop(), 4, 0);
        s.pop();
        owner_.cursor = 0x1605b0u;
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
} // namespace halo2::native_frame_player_spawn_ready_check
