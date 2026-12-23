#pragma once

#include "physics/runtime/native_tu15_frame_game_stat_add.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_game_stat_add {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame game stat add: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_GAME_STAT_ADD",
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
            top < 12u || (top & 3u) || top - 12u < owner_.low || top > owner_.high ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        std::uint8_t en0{}, en1{};
        if (!owner_.bank.try_write_extent(top - 12u, 12u) ||
            !owner_.unwatched(owner_.receipts, top - 12u, 12u) ||
            !read_u8(0x51dfa0u, en0)) {
            if (stats) ++stats->policy;
            return false;
        }
        const bool active = (en0 != 0u);
        if (active && !read_u8(0x51dfa1u, en1)) {
            if (stats) ++stats->policy;
            return false;
        }
        const bool do_add = active && (en1 == 0u);
        std::uint16_t lo_w{}, hi_w{}, cur_w{};
        Word slot_addr{};
        if (do_add) {
            const Word idx = req.gp[1] * 0x1b5u + req.gp[0];
            const Word tbl_off = req.gp[0] << 4u;
            slot_addr = 0x51ef4eu + idx * 2u;
            if (!read_u16(0x47a6e8u + tbl_off, lo_w) || !read_u16(0x47a6eau + tbl_off, hi_w) ||
                !read_u16(slot_addr, cur_w) ||
                !owner_.bank.try_write_extent(slot_addr, 2u) ||
                !owner_.unwatched(owner_.receipts, slot_addr, 2u)) {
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
        s.set(2, en0, 1, 0);
        s.flags.logic(s.reg(2, 1, 0), 1);
        Word exit_pc = 0x19bb14u;
        if (!s.flags.zf) {
            s.set(2, en1, 1, 0);
            s.flags.logic(s.reg(2, 1, 0), 1);
            if (s.flags.zf) {
                s.gp[1] = s.flags.product(s.gp[1], 0x1b5u);
                s.gp[1] = s.flags.plus(s.gp[1], s.gp[0], 4);
                s.gp[0] = s.flags.shift(s.gp[0], 4u, 4);
                s.gp[2] = lo_w;
                s.push(0x19bac6u, s.gp[6]);
                s.gp[6] = slot_addr;
                s.push(0x19baceu, s.gp[7]);
                s.gp[7] = hi_w;
                s.gp[0] = s.flags.logic(0u, 4);
                s.set(0, cur_w, 2, 0);
                s.gp[1] = s.flags.logic(s.gp[0] & 0x7fffu, 4);
                s.gp[1] = s.flags.plus(s.gp[1], s.gp[3], 4);
                s.flags.minus(s.gp[1], s.gp[2], 4);
                if (s.flags.sf != s.flags.of) {
                    s.gp[1] = s.gp[2];
                    s.gp[2] = s.flags.logic(s.gp[0] ^ s.gp[1], 4);
                    s.gp[2] = s.flags.logic(s.gp[2] & 0x7fffu, 4);
                    s.gp[2] = s.flags.logic(s.gp[2] ^ s.gp[0], 4);
                    s.gp[7] = s.pop();
                    w(s.memory, s.observe, 0x19baf8u, s.gp[6], 2, s.reg(2, 2, 0));
                    s.gp[6] = s.pop();
                    exit_pc = 0x19bafcu;
                } else {
                    s.flags.minus(s.gp[1], s.gp[7], 4);
                    if (!s.flags.zf && (s.flags.sf == s.flags.of)) s.gp[1] = s.gp[7];
                    s.gp[2] = s.flags.logic(s.gp[0] ^ s.gp[1], 4);
                    s.gp[2] = s.flags.logic(s.gp[2] & 0x7fffu, 4);
                    s.gp[2] = s.flags.logic(s.gp[2] ^ s.gp[0], 4);
                    s.gp[7] = s.pop();
                    w(s.memory, s.observe, 0x19bb10u, s.gp[6], 2, s.reg(2, 2, 0));
                    s.gp[6] = s.pop();
                    exit_pc = 0x19bb14u;
                }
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
} // namespace halo2::native_frame_game_stat_add
