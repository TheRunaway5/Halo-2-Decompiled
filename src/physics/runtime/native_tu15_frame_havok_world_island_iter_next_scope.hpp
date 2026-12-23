#pragma once

#include "physics/runtime/native_tu15_frame_havok_world_island_iter_next.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_havok_world_island_iter_next {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame havok world island iter next: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_HAVOK_WORLD_ISLAND_ITER_NEXT",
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
        const Word it = req.gp[1];
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 20u || (top & 3u) || top - 20u < owner_.low || top > owner_.high ||
            it > 0xffffffffu - 0x13u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word island_idx{}, body_idx{}, world_ptr{}, mode{};
        std::uint8_t phase{};
        if (!writable(top - 20u, 20u) ||
            !writable(it + 1u, 1u) || !writable(it + 4u, 8u) ||
            !read_u8(it + 1u, phase) || !read_u32(it + 4u, island_idx) ||
            !read_u32(it + 8u, body_idx) || !read_u32(it + 0xcu, world_ptr) ||
            !read_u32(it + 0x10u, mode)) {
            if (stats) ++stats->policy;
            return false;
        }
        // Read-only pre-validation of island/body scans (bounded at 4096 islands).
        Word sim_island = island_idx;
        Word sim_body = body_idx;
        std::uint8_t sim_phase = phase;
        if (sim_island == 0xffffffffu) {
            sim_island = 0u;
            sim_body = 0u;
            if (mode == 1u) sim_phase = 1u;
        } else {
            sim_body = sim_body + 1u;
        }
        bool found_active = false;
        if (sim_phase == 0u) {
            Word active_cnt{}, active_arr{};
            if (world_ptr > 0xffffffffu - 0x1bu || !read_u32(world_ptr + 0xcu, active_cnt)) {
                if (stats) ++stats->policy;
                return false;
            }
            if (std::int32_t(sim_island) < std::int32_t(active_cnt)) {
                unsigned steps = 0u;
                while (std::int32_t(sim_island) < std::int32_t(active_cnt)) {
                    if (++steps > 4096u || !read_u32(world_ptr + 8u, active_arr)) {
                        if (stats) ++stats->policy;
                        return false;
                    }
                    const std::uint64_t entry = std::uint64_t(active_arr) + std::uint64_t(sim_island) * 4ull;
                    Word isl{}, bcnt{};
                    if (entry + 4ull > 0x100000000ull || !read_u32(Word(entry), isl) ||
                        isl > 0xffffffffu - 0x43u || !read_u32(isl + 0x40u, bcnt)) {
                        if (stats) ++stats->policy;
                        return false;
                    }
                    if (std::int32_t(sim_body) < std::int32_t(bcnt)) {
                        found_active = true;
                        break;
                    }
                    ++sim_island;
                    sim_body = 0u;
                }
            }
            if (!found_active) {
                sim_phase = 1u;
                sim_island = 0u;
                sim_body = 0u;
            }
        }
        if (!found_active && sim_phase != 0u && (mode == 2u || mode == 1u)) {
            Word inact_cnt{}, inact_arr{};
            if (world_ptr > 0xffffffffu - 0x1bu || !read_u32(world_ptr + 0x18u, inact_cnt)) {
                if (stats) ++stats->policy;
                return false;
            }
            unsigned steps = 0u;
            while (std::int32_t(sim_island) < std::int32_t(inact_cnt)) {
                if (++steps > 4096u || !read_u32(world_ptr + 0x14u, inact_arr)) {
                    if (stats) ++stats->policy;
                    return false;
                }
                const std::uint64_t entry = std::uint64_t(inact_arr) + std::uint64_t(sim_island) * 4ull;
                Word isl{}, bcnt{};
                if (entry + 4ull > 0x100000000ull || !read_u32(Word(entry), isl) ||
                    isl > 0xffffffffu - 0x43u || !read_u32(isl + 0x40u, bcnt)) {
                    if (stats) ++stats->policy;
                    return false;
                }
                if (std::int32_t(sim_body) < std::int32_t(bcnt)) break;
                ++sim_island;
                sim_body = 0u;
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
        s.set(2, r(s.memory, 0x4u + s.gp[1], 4), 4, 0);
        s.push(0x2834b3u, s.reg(3, 4, 0));
        s.push(0x2834b4u, s.reg(5, 4, 0));
        s.push(0x2834b5u, s.reg(6, 4, 0));
        s.set(3, s.flags.logic(0u, 4), 4, 0);
        s.set(0, s.flags.logic(0u, 1), 1, 0);
        s.flags.minus(s.reg(2, 4, 0), 0xffffffffu, 4);
        s.push(0x2834bdu, s.reg(7, 4, 0));
        if (s.flags.zf) {
            s.flags.minus(r(s.memory, 0x10u + s.gp[1], 4), 1u, 4);
            w(s.memory, s.observe, 0x2834c4u, 0x4u + s.gp[1], 4, s.reg(3, 4, 0));
            w(s.memory, s.observe, 0x2834c7u, 0x8u + s.gp[1], 4, s.reg(3, 4, 0));
            if (s.flags.zf) w(s.memory, s.observe, 0x2834ccu, 0x1u + s.gp[1], 1, 1u);
        } else {
            w(s.memory, s.observe, 0x2834d2u, 0x8u + s.gp[1], 4,
              s.flags.increment(r(s.memory, 0x8u + s.gp[1], 4), 4, false));
        }
        Word exit_pc = 0x283562u;
        bool check_inactive = true;
        s.flags.minus(r(s.memory, 0x1u + s.gp[1], 1), s.reg(3, 1, 0), 1);
        if (s.flags.zf) {
            s.set(6, r(s.memory, 0xcu + s.gp[1], 4), 4, 0);
            s.set(2, r(s.memory, 0x4u + s.gp[1], 4), 4, 0);
            s.flags.minus(s.reg(2, 4, 0), r(s.memory, 0xcu + s.gp[6], 4), 4);
            bool hit = false;
            if (s.flags.sf != s.flags.of) {
                for (;;) {
                    s.set(2, r(s.memory, 0x4u + s.gp[1], 4), 4, 0);
                    s.set(7, r(s.memory, 0x8u + s.gp[6], 4), 4, 0);
                    s.set(7, r(s.memory, s.gp[7] + s.gp[2] * 4u, 4), 4, 0);
                    s.set(5, r(s.memory, 0x8u + s.gp[1], 4), 4, 0);
                    s.flags.minus(s.reg(5, 4, 0), r(s.memory, 0x40u + s.gp[7], 4), 4);
                    if (s.flags.sf != s.flags.of) { hit = true; break; }
                    s.set(2, s.flags.increment(s.reg(2, 4, 0), 4, false), 4, 0);
                    w(s.memory, s.observe, 0x2834f7u, 0x4u + s.gp[1], 4, s.reg(2, 4, 0));
                    w(s.memory, s.observe, 0x2834fau, 0x8u + s.gp[1], 4, s.reg(3, 4, 0));
                    s.set(2, r(s.memory, 0xcu + s.gp[1], 4), 4, 0);
                    s.set(7, r(s.memory, 0x4u + s.gp[1], 4), 4, 0);
                    s.flags.minus(s.reg(7, 4, 0), r(s.memory, 0xcu + s.gp[2], 4), 4);
                    if (s.flags.sf == s.flags.of) break;
                }
            }
            if (hit) {
                s.set(0, 1u, 1, 0);
            } else {
                w(s.memory, s.observe, 0x283508u, 0x1u + s.gp[1], 1, 1u);
                w(s.memory, s.observe, 0x28350cu, 0x4u + s.gp[1], 4, s.reg(3, 4, 0));
                w(s.memory, s.observe, 0x28350fu, 0x8u + s.gp[1], 4, s.reg(3, 4, 0));
            }
            s.flags.minus(r(s.memory, 0x1u + s.gp[1], 1), s.reg(3, 1, 0), 1);
            if (s.flags.zf) check_inactive = false;
        }
        if (check_inactive) {
            s.set(2, r(s.memory, 0x10u + s.gp[1], 4), 4, 0);
            s.flags.minus(s.reg(2, 4, 0), 2u, 4);
            bool ok = s.flags.zf;
            if (!ok) {
                s.flags.minus(s.reg(2, 4, 0), 1u, 4);
                ok = s.flags.zf;
            }
            if (ok) {
                s.set(6, r(s.memory, 0xcu + s.gp[1], 4), 4, 0);
                s.set(2, r(s.memory, 0x4u + s.gp[1], 4), 4, 0);
                s.flags.minus(s.reg(2, 4, 0), r(s.memory, 0x18u + s.gp[6], 4), 4);
                if (s.flags.sf != s.flags.of) {
                    bool hit = false;
                    for (;;) {
                        s.set(2, r(s.memory, 0x4u + s.gp[1], 4), 4, 0);
                        s.set(7, r(s.memory, 0x14u + s.gp[6], 4), 4, 0);
                        s.set(7, r(s.memory, s.gp[7] + s.gp[2] * 4u, 4), 4, 0);
                        s.set(5, r(s.memory, 0x8u + s.gp[1], 4), 4, 0);
                        s.flags.minus(s.reg(5, 4, 0), r(s.memory, 0x40u + s.gp[7], 4), 4);
                        if (s.flags.sf != s.flags.of) { hit = true; break; }
                        s.set(2, s.flags.increment(s.reg(2, 4, 0), 4, false), 4, 0);
                        w(s.memory, s.observe, 0x283542u, 0x4u + s.gp[1], 4, s.reg(2, 4, 0));
                        w(s.memory, s.observe, 0x283545u, 0x8u + s.gp[1], 4, s.reg(3, 4, 0));
                        s.set(2, r(s.memory, 0xcu + s.gp[1], 4), 4, 0);
                        s.set(7, r(s.memory, 0x4u + s.gp[1], 4), 4, 0);
                        s.flags.minus(s.reg(7, 4, 0), r(s.memory, 0x18u + s.gp[2], 4), 4);
                        if (s.flags.sf == s.flags.of) { exit_pc = 0x283557u; break; }
                    }
                    if (hit) s.set(0, 1u, 1, 0);
                }
            }
        }
        s.set(7, s.pop(), 4, 0);
        s.set(6, s.pop(), 4, 0);
        s.set(5, s.pop(), 4, 0);
        s.set(3, s.pop(), 4, 0);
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
} // namespace halo2::native_frame_havok_world_island_iter_next
