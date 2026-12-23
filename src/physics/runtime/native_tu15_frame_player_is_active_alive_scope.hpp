#pragma once

#include "physics/runtime/native_tu15_frame_player_is_active_alive.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_player_is_active_alive {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame player is active alive: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_PLAYER_IS_ACTIVE_ALIVE", "HALO2_REFERENCE_PLAYER_IS_ACTIVE_ALIVE",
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
    bool try_u8(Word addr, Word &out) const {
        const auto v = owner_.bank.try_read_view(addr, 1u);
        if (!v) return false;
        out = std::to_integer<Word>((*v)[0]);
        return true;
    }
    bool try_u16(Word addr, Word &out) const {
        if (addr > 0xffffffffu - 1u) return false;
        const auto v = owner_.bank.try_read_view(addr, 2u);
        if (!v) return false;
        std::uint16_t val{};
        std::memcpy(&val, v->data(), 2u);
        out = val;
        return true;
    }
    bool try_u32(Word addr, Word &out) const {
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
        if (!native_motion_transfer::admit_depths(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 16u || (top & 3u) || top - 16u < owner_.low || top > owner_.high ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word players_hdr{}, players_data{}, flags_u16{}, team_u8{}, unit_h{};
        const Word pidx = req.gp[6] & 0xffffu;
        const Word poff = pidx * 0x21cu;
        if (!owner_.bank.try_write_extent(top - 16u, 16u) ||
            !try_u32(0x4f54f4u, players_hdr) ||
            !try_u32(players_hdr + 0x44u, players_data) ||
            !try_u16(players_data + poff + 2u, flags_u16)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word game_opts{}, lives_limit{}, resp_u16{};
        const Word player_ptr = players_data + poff;
        if ((flags_u16 & 1u) != 0u && (flags_u16 & 2u) == 0u) {
            if (!try_u8(player_ptr + 0xc0u, team_u8)) {
                if (stats) ++stats->policy;
                return false;
            }
            if ((team_u8 & 0xffu) != 0xffu) {
                if (!try_u32(player_ptr + 0x2cu, unit_h)) {
                    if (stats) ++stats->policy;
                    return false;
                }
                if (unit_h == 0xffffffffu && ((flags_u16 >> 8u) & 0x40u) == 0u) {
                    if (!try_u32(0x4f3218u, game_opts) ||
                        !try_u32(game_opts + 0x1b8u, lives_limit)) {
                        if (stats) ++stats->policy;
                        return false;
                    }
                    if (std::bit_cast<std::int32_t>(lives_limit) > 0) {
                        if (!try_u16(player_ptr + 0x1acu, resp_u16)) {
                            if (stats) ++stats->policy;
                            return false;
                        }
                    }
                }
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
        // Exact 0x15b470
        s.gp[1] = players_hdr;
        s.gp[2] = players_data;
        s.gp[0] = s.flags.logic(s.gp[6] & 0xffffu, 4);
        s.gp[0] = s.flags.product(s.gp[0], 0x21cu);
        s.gp[0] = s.flags.plus(s.gp[0], s.gp[2], 4);
        s.set(2, flags_u16, 2, 0);
        s.push(0x15b48cu, s.gp[3]);
        s.set(3, s.flags.logic(0u, 1), 1, 0);
        bool ret_early = false;
        bool ret_one = false;
        s.flags.logic(s.reg(2, 1, 0) & 1u, 1);
        if (!s.flags.zf) {
            s.flags.logic(s.reg(2, 1, 0) & 2u, 1);
            if (s.flags.zf) {
                s.gp[1] = s.flags.logic(s.gp[1] | 0xffffffffu, 4);
                s.flags.minus(team_u8, s.reg(1, 1, 0), 1);
                if (!s.flags.zf) {
                    s.flags.minus(unit_h, s.gp[1], 4);
                    if (!s.flags.zf) {
                        s.set(0, 1u, 1, 0);
                        s.gp[3] = s.pop();
                        s.pop();
                        owner_.cursor = 0x15b4acu;
                        ret_early = true;
                    } else {
                        s.flags.logic(s.reg(2, 1, 8) & 0x40u, 1);
                        if (s.flags.zf) {
                            s.gp[1] = s.gp[6];
                            // Inner call 0x160570
                            s.push(0x15b4b4u, 0x15b4b9u);
                            {
                                s.gp[2] = game_opts;
                                s.push(0x160576u, s.gp[6]);
                                s.gp[6] = lives_limit;
                                s.set(0, s.flags.logic(0u, 1), 1, 0);
                                s.flags.logic(s.gp[6], 4);
                                if (!s.flags.zf && (s.flags.sf == s.flags.of)) {
                                    s.gp[2] = players_hdr;
                                    s.gp[6] = players_data;
                                    s.gp[1] = s.flags.logic(s.gp[1] & 0xffffu, 4);
                                    s.gp[1] = s.flags.product(s.gp[1], 0x21cu);
                                    s.gp[2] = unit_h;
                                    s.gp[1] = s.flags.plus(s.gp[1], s.gp[6], 4);
                                    s.flags.minus(s.gp[2], 0xffffffffu, 4);
                                    if (s.flags.zf) {
                                        s.flags.minus(resp_u16, 0u, 2);
                                        if (s.flags.zf) s.set(0, 1u, 1, 0);
                                    }
                                }
                                s.gp[6] = s.pop();
                                s.pop();
                            }
                            s.flags.logic(s.reg(0, 1, 0), 1);
                            s.set(0, 1u, 1, 0);
                            if (s.flags.zf) ret_one = true;
                        }
                    }
                }
            }
        }
        if (!ret_early) {
            if (!ret_one) s.set(0, s.reg(3, 1, 0), 1, 0);
            s.gp[3] = s.pop();
            s.pop();
            owner_.cursor = 0x15b4c2u;
        }
        s.fp.status = s.fp.word();
        if (stats) ++stats->direct;
        return true;
#else
        return false;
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
} // namespace halo2::native_frame_player_is_active_alive
