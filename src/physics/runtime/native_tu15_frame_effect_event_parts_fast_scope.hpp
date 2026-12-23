#pragma once

#include "physics/runtime/native_tu15_frame_effect_event_parts_fast.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_effect_event_parts_fast {
using Owner = native_frame_tick::Owner;

struct Counts {
    unsigned long long calls{}, direct{}, busy{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame effect event parts fast: calls=%llu direct=%llu busy=%llu policy=%llu\n",
            calls, direct, busy, policy);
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
                "HALO2_REFERENCE_FRAME_EFFECT_EVENT_PARTS_FAST",
                "HALO2_REFERENCE_EFFECT_EVENT_PARTS_FAST",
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
    const Provider provider_{
        this,
        [](const void *p, State &s, Request r) {
            return static_cast<const Scope *>(p)->invoke(s, r);
        },
        [](const void *p, Memory &m, Abi &a, const Observer &o, const Services &svc, Word site, Word resume) {
            return static_cast<const Scope *>(p)->invoke_abi(m, a, o, svc, site, resume);
        }};
    bool try_u32(Word addr, Word &out) const {
        if (addr > 0xffffffffu - 3u) return false;
        const auto v = owner_.bank.try_read_view(addr, 4u);
        if (!v) return false;
        std::memcpy(&out, v->data(), 4u);
        return true;
    }
    bool try_u16(Word addr, std::uint16_t &out) const {
        if (addr > 0xffffffffu - 1u) return false;
        const auto v = owner_.bank.try_read_view(addr, 2u);
        if (!v) return false;
        std::memcpy(&out, v->data(), 2u);
        return true;
    }
    bool try_u8(Word addr, std::uint8_t &out) const {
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
        if (!native_motion_transfer::admit_depths(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 0x90u || (top & 3u) || top - 0x90u < owner_.low || top > owner_.high - 4u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word tags{}, effect_ptr{}, tag_datum{}, effect_tag{}, events_base{}, part_count{};
        std::uint16_t event_idx_u16{};
        if (!owner_.bank.try_write_extent(top - 0x90u, 0x90u) ||
            !owner_.unwatched(owner_.receipts, top - 0x90u, 0x90u) ||
            !try_u32(0x4f0414u, tags) ||
            !try_u32(top, effect_ptr) ||
            !try_u16(effect_ptr + 0x5cu, event_idx_u16) ||
            !try_u32(effect_ptr + 4u, tag_datum) ||
            !try_u32(tags + ((tag_datum & 0xffffu) << 4u) + 8u, effect_tag) ||
            !try_u32(effect_tag + 0x18u, events_base)) {
            if (stats) ++stats->policy;
            return false;
        }
        const Word event_off = static_cast<Word>(static_cast<std::int32_t>(static_cast<std::int16_t>(event_idx_u16))) * 0x38u;
        const Word event_def = events_base + event_off;
        if (!try_u32(event_def + 0x18u, part_count)) {
            if (stats) ++stats->policy;
            return false;
        }
        const std::int32_t count = static_cast<std::int32_t>(part_count);
        Word parts_base{}, marker_count{};
        std::uint8_t eff_flags2{};
        Word final_eax = part_count, final_ecx = events_base, final_edx = effect_tag;
        bool wrote_flag_slot = false;
        std::uint8_t last_flag_bit = 0u;
        if (count > 0) {
            if (count > 64 ||
                !try_u32(event_def + 0x1cu, parts_base) ||
                !try_u32(effect_tag + 0xcu, marker_count) ||
                !try_u8(effect_ptr + 2u, eff_flags2)) {
                if (stats) ++stats->policy;
                return false;
            }
            const std::uint8_t flag5 = static_cast<std::uint8_t>((eff_flags2 >> 5u) & 1u);
            for (std::int32_t i = 0; i < count; ++i) {
                const Word part = parts_base + static_cast<Word>(i) * 0x38u;
                std::uint16_t marker_u16{}, mode_u16{};
                Word part_tag{};
                if (!try_u16(part + 4u, marker_u16)) {
                    if (stats) ++stats->policy;
                    return false;
                }
                const std::int16_t marker = static_cast<std::int16_t>(marker_u16);
                final_edx = effect_tag;
                if (marker < 0) continue;
                final_ecx = static_cast<Word>(static_cast<std::int32_t>(marker));
                if (static_cast<std::int32_t>(marker) >= static_cast<std::int32_t>(marker_count)) continue;
                if (!try_u32(part + 0x10u, part_tag)) {
                    if (stats) ++stats->policy;
                    return false;
                }
                if (part_tag == 0xffffffffu) continue;
                if (marker_u16 == 0xffffu) continue;
                if (!try_u16(part + 2u, mode_u16)) {
                    if (stats) ++stats->policy;
                    return false;
                }
                wrote_flag_slot = true;
                last_flag_bit = flag5;
                final_edx = (effect_tag & 0xffffff00u) | flag5;
                const bool mode_skip = (flag5 != 0u) ? (mode_u16 == 1u) : (mode_u16 == 2u);
                if (!mode_skip) {
                    if (stats) ++stats->busy;
                    return false;
                }
            }
            final_eax = static_cast<Word>(count);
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
        s.gp[4] = s.flags.minus(s.gp[4], 0x7cu, 4);
        s.push(0x17d219u, s.gp[3]);
        s.push(0x17d21au, s.gp[5]);
        s.push(0x17d21bu, s.gp[7]);
        physics_step_detail::w(s.memory, s.observe, 0x17d246u, s.gp[4] + 0x24u, 4u, effect_tag);
        physics_step_detail::w(s.memory, s.observe, 0x17d24au, s.gp[4] + 0x2cu, 4u, event_def);
        physics_step_detail::w(s.memory, s.observe, 0x17d24eu, s.gp[4] + 0x20u, 4u, 0u);
        if (count > 0) {
            s.push(0x17d258u, s.gp[6]);
            if (wrote_flag_slot) {
                physics_step_detail::w(s.memory, s.observe, 0x17d2a5u, s.gp[4] + 0x13u, 1u, last_flag_bit);
            }
            physics_step_detail::w(s.memory, s.observe, 0x17d6ffu, s.gp[4] + 0x24u, 4u, static_cast<Word>(count));
            s.gp[6] = s.pop();
        }
        s.gp[0] = final_eax;
        s.gp[1] = final_ecx;
        s.gp[2] = final_edx;
        s.gp[7] = s.pop();
        s.gp[5] = s.pop();
        s.gp[3] = s.pop();
        s.gp[4] = s.flags.plus(s.gp[4], 0x7cu, 4);
        s.pop();
        s.gp[4] += 4u;
        owner_.cursor = 0x17d713u;
        s.fp.status = s.fp.word();
        if (stats) ++stats->direct;
        return true;
#else
        (void)s; (void)req;
        return false;
#endif
    }
    bool invoke_abi(Memory &m, Abi &a, const Observer &o, const Services &svc, Word site, Word resume) const {
        if (&m != &owner_.bank || &svc != &live_ || o || (a.gp[4] & 3u) || a.gp[4] > 0xffffffffu - 4u)
            return false;
        State s(owner_.bank, o, svc, SourcePhysicsContactImage::TitleUpdate15);
        s.load(a);
        s.gp[4] = a.gp[4] + 4u;
        const Flags fl{s.flags.cf, s.flags.pf, s.flags.af, s.flags.zf, s.flags.sf, s.flags.of};
        if (!invoke(s, Request{s.gp, fl, &owner_.cursor, site, resume})) return false;
        a = s.save();
        return true;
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
} // namespace halo2::native_frame_effect_event_parts_fast
