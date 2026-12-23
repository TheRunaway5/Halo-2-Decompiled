#pragma once

#include "physics/runtime/native_tu15_frame_game_stat_dual_add.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_game_stat_dual_add {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame game stat dual add: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_GAME_STAT_DUAL_ADD",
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
            top < 24u || (top & 3u) || top - 24u < owner_.low || top > owner_.high - 4u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        std::uint8_t en{}, dis{};
        if (!owner_.bank.try_write_extent(top - 24u, 24u) ||
            !owner_.unwatched(owner_.receipts, top - 24u, 24u) ||
            !owner_.bank.try_read_view(top, 4u).has_value() ||
            !read_u8(0x51dfa0u, en)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (en != 0u) {
            if (!read_u8(0x51dfa1u, dis)) {
                if (stats) ++stats->policy;
                return false;
            }
            if (dis == 0u) {
                const Word stat_id = req.gp[1];
                const Word p_id = req.gp[0];
                const Word t_id = req.gp[2];
                const Word tab_off = stat_id << 4u;
                if (!owner_.bank.try_read_view(0x47a388u + tab_off, 4u).has_value()) {
                    if (stats) ++stats->policy;
                    return false;
                }
                if (p_id != 0xffffffffu) {
                    const Word p_addr = 0x51eef4u + (p_id * 0x1b5u + stat_id) * 2u;
                    if (p_addr > 0xffffffffu - 1u ||
                        !owner_.bank.try_write_extent(p_addr, 2u) ||
                        !owner_.unwatched(owner_.receipts, p_addr, 2u)) {
                        if (stats) ++stats->policy;
                        return false;
                    }
                }
                if (t_id != 0xffffffffu) {
                    const Word t_addr = 0x522994u + (t_id * 0x2du + stat_id) * 2u;
                    if (t_addr > 0xffffffffu - 1u ||
                        !owner_.bank.try_write_extent(t_addr, 2u) ||
                        !owner_.unwatched(owner_.receipts, t_addr, 2u)) {
                        if (stats) ++stats->policy;
                        return false;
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
        s.push(0x19b1d0u, s.gp[1]);
        s.push(0x19b1d1u, s.gp[3]);
        s.gp[3] = s.gp[1];
        s.set(1, en, 1, 0);
        s.flags.logic(s.reg(1, 1, 0), 1);
        s.push(0x19b1dcu, s.gp[6]);
        s.gp[6] = s.gp[2];
        if (!s.flags.zf) {
            s.set(1, dis, 1, 0);
            s.flags.logic(s.reg(1, 1, 0), 1);
            if (s.flags.zf) {
                s.gp[1] = s.flags.shift(s.gp[3], 4u, 4);
                s.flags.minus(s.gp[0], 0xffffffffu, 4);
                s.gp[2] = r(s.memory, 0x47a388u + s.gp[1], 2);
                s.push(0x19b202u, s.gp[7]);
                s.gp[7] = r(s.memory, 0x47a38au + s.gp[1], 2);
                w(s.memory, s.observe, 0x19b20au, 0xcu + s.gp[4], 4, s.gp[7]);
                if (!s.flags.zf) {
                    s.gp[0] = s.flags.product(s.gp[0], 0x1b5u);
                    s.gp[0] = s.flags.plus(s.gp[0], s.gp[3], 4);
                    s.gp[7] = 0x51eef4u + s.gp[0] * 2u;
                    s.gp[0] = s.flags.logic(0u, 4);
                    s.set(0, r(s.memory, s.gp[7], 2), 2, 0);
                    s.push(0x19b224u, s.gp[5]);
                    s.gp[5] = r(s.memory, 0x18u + s.gp[4], 4);
                    s.gp[1] = s.flags.logic(s.gp[0] & 0x7fffu, 4);
                    s.gp[1] = s.flags.plus(s.gp[1], s.gp[5], 4);
                    s.flags.minus(s.gp[1], s.gp[2], 4);
                    if (s.flags.sf != s.flags.of) {
                        s.gp[1] = s.gp[2];
                    } else {
                        s.gp[5] = r(s.memory, 0x10u + s.gp[4], 4);
                        s.flags.minus(s.gp[1], s.gp[5], 4);
                        if (!s.flags.zf && (s.flags.sf == s.flags.of)) s.gp[1] = s.gp[5];
                    }
                    s.gp[5] = s.flags.logic(s.gp[0] ^ s.gp[1], 4);
                    s.gp[5] = s.flags.logic(s.gp[5] & 0x7fffu, 4);
                    s.gp[5] = s.flags.logic(s.gp[5] ^ s.gp[0], 4);
                    w(s.memory, s.observe, 0x19b251u, s.gp[7], 2, s.reg(5, 2, 0));
                    s.gp[7] = r(s.memory, 0x10u + s.gp[4], 4);
                    s.gp[5] = s.pop();
                }
                s.flags.minus(s.gp[6], 0xffffffffu, 4);
                if (!s.flags.zf) {
                    s.gp[6] = s.flags.product(s.gp[6], 0x2du);
                    s.gp[6] = s.flags.plus(s.gp[6], s.gp[3], 4);
                    s.gp[3] = r(s.memory, 0x14u + s.gp[4], 4);
                    s.gp[0] = s.flags.logic(0u, 4);
                    s.set(0, r(s.memory, 0x522994u + s.gp[6] * 2u, 2), 2, 0);
                    s.gp[6] = 0x522994u + s.gp[6] * 2u;
                    s.gp[1] = s.flags.logic(s.gp[0] & 0x7fffu, 4);
                    s.gp[1] = s.flags.plus(s.gp[1], s.gp[3], 4);
                    s.flags.minus(s.gp[1], s.gp[2], 4);
                    if (s.flags.sf != s.flags.of) {
                        s.gp[1] = s.gp[2];
                    } else {
                        s.flags.minus(s.gp[1], s.gp[7], 4);
                        if (!s.flags.zf && (s.flags.sf == s.flags.of)) s.gp[1] = s.gp[7];
                    }
                    s.gp[2] = s.flags.logic(s.gp[0] ^ s.gp[1], 4);
                    s.gp[2] = s.flags.logic(s.gp[2] & 0x7fffu, 4);
                    s.gp[2] = s.flags.logic(s.gp[2] ^ s.gp[0], 4);
                    w(s.memory, s.observe, 0x19b29cu, s.gp[6], 2, s.reg(2, 2, 0));
                }
                s.gp[7] = s.pop();
            }
        }
        s.gp[6] = s.pop();
        s.gp[3] = s.pop();
        s.gp[1] = s.pop();
        s.pop();
        s.gp[4] += 4u;
        owner_.cursor = 0x19b2a3u;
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
} // namespace halo2::native_frame_game_stat_dual_add
