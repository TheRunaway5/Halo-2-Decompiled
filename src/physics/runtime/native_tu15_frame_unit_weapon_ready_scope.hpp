#pragma once

#include "physics/runtime/native_tu15_frame_unit_weapon_ready.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_unit_weapon_ready {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame unit weapon ready: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_UNIT_WEAPON_READY", "HALO2_REFERENCE_UNIT_WEAPON_READY",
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
    bool try_u32(Word addr, Word &out) const {
        if (addr > 0xffffffffu - 3u) return false;
        const auto v = owner_.bank.try_read_view(addr, 4u);
        if (!v) return false;
        std::memcpy(&out, v->data(), 4u);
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
    bool invoke(State &s, Request req) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const Word top = req.gp[4];
        if (!native_motion_transfer::admit_depths(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 28u || (top & 3u) || top - 28u < owner_.low || top > owner_.high ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        // Pre-validate all reads for 0x106040 + inner 0x105950 before mutating state.
        Word tbl{}, data{}, obj{}, tag{}, tags{}, def{}, barrel_count{};
        const Word idx = req.gp[0] & 0xffffu;
        if (!owner_.bank.try_write_extent(top - 28u, 28u) ||
            !try_u32(0x4ecbd0u, tbl) ||
            !try_u32(tbl + 0x44u, data) ||
            !try_u32(data + (idx + idx * 2u) * 4u + 8u, obj) ||
            !try_u32(obj, tag) ||
            !try_u32(0x4f0414u, tags) ||
            !try_u32(tags + ((tag & 0xffffu) << 4u) + 8u, def) ||
            !try_u32(def + 0x2c0u, barrel_count)) {
            if (stats) ++stats->policy;
            return false;
        }
        const std::int32_t count = std::bit_cast<std::int32_t>(barrel_count);
        if (count > 32) {
            if (stats) ++stats->policy;
            return false;
        }
        bool inner_hit = false;
        for (std::int32_t i = 0; i < count; ++i) {
            const Word off = static_cast<Word>(static_cast<std::int32_t>(static_cast<std::int16_t>(i))) << 4u;
            Word st_u16{};
            if (!try_u16(obj + off + 0x224u, st_u16)) {
                if (stats) ++stats->policy;
                return false;
            }
            const std::int32_t st = static_cast<std::int16_t>(st_u16);
            if (st > 0 && st <= 6) {
                inner_hit = true;
                break;
            }
        }
        Word def_field{};
        if (!inner_hit) {
            if (!try_u16(def + 0x1feu, def_field)) {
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
        using physics_step_detail::r;
        // 0x106040 prologue
        s.gp[2] = data;
        s.gp[1] = s.flags.logic(s.gp[0] & 0xffffu, 4);
        s.gp[1] = s.gp[1] + s.gp[1] * 2u;
        s.gp[1] = obj;
        s.gp[2] = tag;
        s.gp[1] = tags;
        s.push(0x106060u, s.gp[3]);
        s.push(0x106061u, s.gp[6]);
        s.gp[2] = s.flags.logic(s.gp[2] & 0xffffu, 4);
        s.gp[2] = s.flags.shift(s.gp[2], 4u, 4);
        s.push(0x10606bu, s.gp[7]);
        s.gp[7] = def;
        s.gp[3] = s.flags.logic(s.gp[3] | 0xffffffffu, 4);
        s.gp[6] = s.flags.logic(s.gp[6] | 0xffffffffu, 4);
        // Inner call to 0x105950 (with EAX = req.gp[0], EBX = 0xffffffffu)
        s.push(0x106076u, 0x10607bu);
        {
            s.gp[1] = tbl;
            s.gp[2] = data;
            s.gp[1] = tags;
            s.gp[0] = s.flags.logic(s.gp[0] & 0xffffu, 4);
            s.gp[0] = s.gp[0] + s.gp[0] * 2u;
            s.push(0x105967u, s.gp[6]);
            s.gp[6] = obj;
            s.gp[0] = tag;
            s.gp[0] = s.flags.logic(s.gp[0] & 0xffffu, 4);
            s.gp[0] = s.flags.shift(s.gp[0], 4u, 4);
            s.gp[2] = def;
            s.push(0x10597au, s.gp[7]);
            s.gp[7] = barrel_count;
            s.set(0, s.flags.logic(0u, 1), 1, 0);
            s.gp[1] = s.flags.logic(0u, 4);
            s.flags.logic(s.gp[7], 4);
            if (!s.flags.zf && (s.flags.sf == s.flags.of)) {
                for (;;) {
                    s.flags.minus(s.gp[3], 0xffffffffu, 4);
                    bool check = s.flags.zf;
                    if (!check) {
                        s.flags.minus(s.gp[3], s.gp[1], 4);
                        check = s.flags.zf;
                    }
                    if (check) {
                        s.gp[2] = static_cast<Word>(static_cast<std::int32_t>(static_cast<std::int16_t>(s.gp[1])));
                        s.gp[2] = s.flags.shift(s.gp[2], 4u, 4);
                        s.gp[2] = static_cast<Word>(static_cast<std::int32_t>(
                            static_cast<std::int16_t>(r(s.memory, 0x224u + s.gp[2] + s.gp[6], 2))));
                        s.flags.logic(s.gp[2], 4);
                        if (!s.flags.zf && (s.flags.sf == s.flags.of)) {
                            s.flags.minus(s.gp[2], 6u, 4);
                            if (s.flags.zf || (s.flags.sf != s.flags.of)) {
                                s.set(0, 1u, 1, 0);
                                break;
                            }
                        }
                    }
                    s.gp[1] = s.flags.increment(s.gp[1], 4, false);
                    s.flags.minus(s.gp[1], s.gp[7], 4);
                    if (s.flags.sf == s.flags.of) break;
                }
            }
            s.gp[7] = s.pop();
            s.gp[6] = s.pop();
            s.pop();
        }
        s.flags.logic(s.reg(0, 1, 0), 1);
        if (s.flags.zf) {
            s.gp[2] = static_cast<Word>(static_cast<std::int32_t>(static_cast<std::int16_t>(def_field)));
            s.gp[2] = s.flags.increment(s.gp[2], 4, true);
            s.gp[0] = s.flags.logic(0u, 4);
            s.flags.minus(s.gp[2], 0xffffffffu, 4);
            s.set(0, !s.flags.zf ? 1u : 0u, 1, 0);
            s.gp[0] = s.flags.increment(s.gp[0], 4, true);
            s.gp[6] = s.gp[0];
        }
        s.gp[0] = s.flags.logic(0u, 4);
        s.gp[7] = s.pop();
        s.flags.minus(s.reg(6, 2, 0), 0xffffffffu, 2);
        s.gp[6] = s.pop();
        s.set(0, !s.flags.zf ? 1u : 0u, 1, 0);
        s.gp[3] = s.pop();
        s.pop();
        owner_.cursor = 0x10609eu;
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
} // namespace halo2::native_frame_unit_weapon_ready
