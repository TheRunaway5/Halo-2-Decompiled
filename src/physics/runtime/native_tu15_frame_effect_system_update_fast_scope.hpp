#pragma once

#include "physics/runtime/native_tu15_frame_effect_system_update_fast.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_effect_system_update_fast {
using Owner = native_frame_tick::Owner;

struct Counts {
    unsigned long long calls{}, direct{}, busy{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame effect system update fast: calls=%llu direct=%llu busy=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_EFFECT_SYSTEM_UPDATE_FAST",
                "HALO2_REFERENCE_EFFECT_SYSTEM_UPDATE_FAST",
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
    static bool overlaps(Word a, Word asz, Word b, Word bsz) {
        return a < b + bsz && b < a + asz;
    }
    bool invoke(State &s, Request req) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const Word top = req.gp[4];
        const Word sys_ptr = req.gp[0];
        const Word ref_ptr = req.gp[1];
        if (!native_motion_transfer::admit_depths(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 28u || (top & 3u) || top - 28u < owner_.low || top > owner_.high - 8u ||
            sys_ptr > 0xffffffffu - 7u || ref_ptr > 0xffffffffu - 0x17u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word first_loc{}, tags{}, tag_datum{}, fourcc{};
        std::uint8_t flag_byte{};
        if (!owner_.bank.try_write_extent(top - 28u, 28u) ||
            !owner_.unwatched(owner_.receipts, top - 28u, 28u) ||
            !owner_.bank.try_write_extent(sys_ptr + 2u, 1u) ||
            !owner_.unwatched(owner_.receipts, sys_ptr + 2u, 1u) ||
            overlaps(sys_ptr, 8u, top - 28u, 28u) ||
            !try_u32(sys_ptr + 4u, first_loc) ||
            !try_u8(top + 4u, flag_byte) ||
            !try_u32(0x4f0414u, tags) ||
            !try_u32(ref_ptr + 0x10u, tag_datum)) {
            if (stats) ++stats->policy;
            return false;
        }
        const Word sext_idx = static_cast<Word>(static_cast<std::int32_t>(static_cast<std::int16_t>(tag_datum & 0xffffu)));
        if (!try_u32(tags + (sext_idx << 4u), fourcc)) {
            if (stats) ++stats->policy;
            return false;
        }
        // Recursive PRTM / prt3 cases decline cleanly to reference.
        if (fourcc == 0x5052544du || fourcc == 0x70727433u) {
            if (stats) ++stats->busy;
            return false;
        }
        Word def_ptr = 0u, out_ecx = fourcc, out_edx = tags;
        if (fourcc == 0x65666665u) { // 'effe'
            Word ev_idx{}, tag_def{}, ev_base{}, part_base{};
            std::uint16_t elem_idx{};
            if (!try_u32(ref_ptr + 0x14u, ev_idx) ||
                !try_u32(tags + ((tag_datum & 0xffffu) << 4u) + 8u, tag_def) ||
                !try_u32(tag_def + 0x18u, ev_base) ||
                !try_u16(ref_ptr + 0xeu, elem_idx) ||
                !try_u32(ev_base + ev_idx * 0x38u + 0x34u, part_base)) {
                if (stats) ++stats->policy;
                return false;
            }
            def_ptr = static_cast<Word>(elem_idx) * 0x38u + part_base;
            out_ecx = ev_idx * 0x38u;
            out_edx = ev_base;
        } else if (fourcc == 0x62736474u) { // 'bsdt'
            Word tag_def{}, elem_base{};
            std::uint16_t elem_idx{};
            if (!try_u32(tags + ((tag_datum & 0xffffu) << 4u) + 8u, tag_def) ||
                !try_u16(ref_ptr + 0xeu, elem_idx) ||
                !try_u32(tag_def + 0x18u, elem_base)) {
                if (stats) ++stats->policy;
                return false;
            }
            def_ptr = static_cast<Word>(elem_idx) * 0x38u + elem_base;
            out_ecx = elem_base;
            out_edx = tag_def;
        }
        Word emitter_count = 0u;
        if (first_loc != 0xffffffffu) {
            if (!try_u32(def_ptr + 0x30u, emitter_count)) {
                if (stats) ++stats->policy;
                return false;
            }
            if (static_cast<std::int32_t>(emitter_count) > 0) {
                if (stats) ++stats->busy;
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
        s.push(0x251f70u, s.gp[3]);
        s.push(0x251f71u, s.gp[5]);
        s.push(0x251f72u, s.gp[6]);
        s.push(0x251f73u, s.gp[7]);
        s.push(0x251f79u, 0x251f7eu);
        s.push(0x178076u, first_loc);
        s.pop(); // 0x178070 pop esi
        s.pop(); // 0x178070 ret
        physics_step_detail::w(s.memory, s.observe, 0x251f89u, sys_ptr + 2u, 1u, flag_byte);
        if (first_loc == 0xffffffffu) {
            s.flags.minus(first_loc, 0xffffffffu, 4);
        } else {
            s.flags.minus(0u, emitter_count, 4);
        }
        s.gp[0] = (def_ptr & 0xffffff00u) | flag_byte;
        s.gp[1] = out_ecx;
        s.gp[2] = out_edx;
        s.gp[7] = s.pop();
        s.gp[6] = s.pop();
        s.gp[5] = s.pop();
        s.gp[3] = s.pop();
        s.pop();
        s.gp[4] += 8u;
        owner_.cursor = 0x251fcau;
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
} // namespace halo2::native_frame_effect_system_update_fast
