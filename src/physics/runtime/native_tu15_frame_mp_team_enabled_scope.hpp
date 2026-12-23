#pragma once

#include "physics/runtime/native_tu15_frame_mp_team_enabled.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_mp_team_enabled {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame mp team enabled: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_MP_TEAM_ENABLED",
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
    bool invoke(State &s, Request req) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const Word top = req.gp[4];
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 16u || (top & 3u) || top - 16u < owner_.low || top > owner_.high ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word globals{}, idx{}, engine{};
        if (!owner_.bank.try_write_extent(top - 16u, 16u) ||
            !owner_.unwatched(owner_.receipts, top - 16u, 16u) ||
            !read_u32(0x4f63b8u, globals) || globals > 0xffffffffu - 0xc17u ||
            !read_u32(globals + 0xc14u, idx) ||
            idx > 0x3fffffffu || (0x56dfa0u + idx * 4u) < 0x56dfa0u ||
            !read_u32(0x56dfa0u + idx * 4u, engine)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word game_opts{};
        std::uint8_t team_game{};
        std::uint16_t team_mask{};
        if (engine != 0u) {
            if (!read_u32(0x4f3218u, game_opts) || game_opts > 0xffffffffu - 0x184u ||
                !read_u8(game_opts + 0x184u, team_game)) {
                if (stats) ++stats->policy;
                return false;
            }
            if ((team_game & 1u) != 0u && static_cast<std::int32_t>(req.gp[1]) >= 0 &&
                static_cast<std::int32_t>(req.gp[1]) < 8) {
                if (!read_u16(globals + 0xcu, team_mask)) {
                    if (stats) ++stats->policy;
                    return false;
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
        s.push(0x164890u, s.gp[1]);
        s.push(0x164891u, s.gp[6]);
        s.gp[6] = globals;
        s.gp[2] = idx;
        s.push(0x16489eu, s.gp[7]);
        s.gp[7] = engine;
        s.set(0, s.flags.logic(0u, 1), 1, 0);
        s.flags.logic(s.gp[7], 4);
        if (!s.flags.zf) {
            s.gp[2] = game_opts;
            s.set(2, team_game, 1, 0);
            s.set(2, s.flags.logic(s.reg(2, 1, 0) & 1u, 1), 1, 0);
            w(s.memory, s.observe, 0x1648bbu, s.gp[4] + 0xbu, 1, s.reg(2, 1, 0));
            if (!s.flags.zf) {
                s.flags.logic(s.gp[1], 4);
                if (s.flags.sf == s.flags.of) {
                    s.flags.minus(s.gp[1], 8u, 4);
                    if (s.flags.sf != s.flags.of) {
                        s.gp[0] = team_mask;
                        s.gp[2] = s.flags.shift(1u, static_cast<Word>(s.gp[1] & 0xffu), 4);
                        s.flags.logic(s.gp[2] & s.gp[0], 4);
                        s.set(0, !s.flags.zf, 1, 0);
                    }
                }
            }
        }
        s.gp[7] = s.pop();
        s.gp[6] = s.pop();
        s.gp[1] = s.pop();
        s.pop();
        owner_.cursor = 0x1648ddu;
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
} // namespace halo2::native_frame_mp_team_enabled
