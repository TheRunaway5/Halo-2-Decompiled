#pragma once

#include "physics/runtime/native_tu15_frame_anim_channel_update_fast.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <immintrin.h>

namespace halo2::native_frame_anim_channel_update_fast {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, busy{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame anim channel update fast: calls=%llu direct=%llu busy=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_ANIM_CHANNEL_UPDATE_FAST",
                "HALO2_REFERENCE_ANIM_CHANNEL_UPDATE_FAST",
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
        const Word esi = req.gp[6];
        if (!native_motion_transfer::admit_depths(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 36u || (top & 3u) || top - 36u < owner_.low || top > owner_.high - 20u ||
            esi > 0xffffffffu - 0x87u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (!owner_.bank.try_write_extent(top - 36u, 36u) ||
            !owner_.unwatched(owner_.receipts, top - 36u, 36u) ||
            !owner_.bank.try_write_extent(esi, 0x84u) ||
            !owner_.unwatched(owner_.receipts, esi, 0x84u) ||
            overlaps(esi, 0x84u, top - 36u, 36u)) {
            if (stats) ++stats->policy;
            return false;
        }
        // Check 3 animation slots: decline if any active slot needs run_1ceb70
        Word slot_tag[3]{};
        std::uint16_t slot_idx[3]{};
        Word h68{};
        std::uint8_t f6c{};
        if (!try_u32(esi + 0x68u, h68) || !try_u8(esi + 0x6cu, f6c)) {
            if (stats) ++stats->policy;
            return false;
        }
        std::uint8_t ok = 1u;
        for (int i = 0; i < 3; ++i) {
            if (!try_u32(esi + Word(i) * 0x20u, slot_tag[i]) ||
                !try_u16(esi + Word(i) * 0x20u + 6u, slot_idx[i])) {
                if (stats) ++stats->policy;
                return false;
            }
            if (slot_tag[i] != 0xffffffffu && slot_idx[i] != 0xffffu) {
                if (h68 == 0xffffffffu) {
                    ok = 0u;
                    break;
                }
                if ((f6c & 1u) == 0u) {
                    if (stats) ++stats->busy; // needs run_1ceb70
                    return false;
                }
            }
        }
        // Check overlay slot at [esi+0x40..0x51]: decline if active overlay needs run_1e3150/run_1d38a0
        Word ov_tag = slot_tag[2];
        std::uint16_t ov_idx = slot_idx[2];
        std::uint8_t ov_f51{}, g47c1b4{};
        if (!try_u8(esi + 0x51u, ov_f51) || !try_u8(0x47c1b4u, g47c1b4)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (ov_tag != 0xffffffffu && ov_idx != 0xffffu && (ov_f51 & 0xau) != 0u) {
            if (stats) ++stats->busy;
            return false;
        }
        // Check tail branch after run_1d3930: fast path if g47c1b4 == 0 || slot1 inactive
        if (g47c1b4 != 0u && slot_tag[1] != 0xffffffffu && slot_idx[1] != 0xffffu) {
            if (stats) ++stats->busy;
            return false;
        }
        // Check run_1d3930 globals & fields
        std::uint16_t w12{}, w32{};
        if (!try_u16(esi + 0x12u, w12) || !try_u16(esi + 0x32u, w32)) {
            if (stats) ++stats->policy;
            return false;
        }
        // All checks passed: execute exact fast path!
        s.gp = req.gp;
        s.flags.cf = req.flags.cf;
        s.flags.pf = req.flags.pf;
        s.flags.af = req.flags.af;
        s.flags.zf = req.flags.zf;
        s.flags.sf = req.flags.sf;
        s.flags.of = req.flags.of;
        owner_.cursor = req.site;
        s.push(req.site, req.resume);
        s.push(0x1d39c0u, s.gp[1]);
        s.push(0x1d39c1u, s.gp[3]);
        s.push(0x1d39c2u, s.gp[5]);
        s.push(0x1d39c3u, s.gp[7]);
        // Slot at [esp+0xe] is byte 2 of saved ecx!
        physics_step_detail::w(s.memory, s.observe, 0x1d39c6u, s.gp[4] + 0xeu, 1u, ok);
        s.xmm[1] = _mm_xor_ps(s.xmm[1], s.xmm[1]);
        // Inline run_1d3930(eax = esi) — since g47c1b4 == 0 || slot1 inactive, it always takes L1d398a!
        s.push(0x1d3ae0u, 0x1d3ae5u);
        s.push(0x1d3938u, 0xffffffffu); // ebx inside 1d39c0 was -1
        s.push(0x1d393fu, esi);         // esi inside 1d39c0 was esi
        s.push(0x1d398eu, esi + 0x60u); // wait: edi inside 1d39c0 at L1d3ade depends on loop iterations!
        // Compute exact edi at L1d3ade:
        Word loop_edi = esi;
        for (int i = 0; i < 3; ++i) {
            loop_edi += 0x20u;
            if (slot_tag[i] != 0xffffffffu && slot_idx[i] != 0xffffu && h68 == 0xffffffffu) break;
        }
        s.pop();
        s.push(0x1d398eu, loop_edi);
        s.pop();
        const std::uint8_t new_f6c = static_cast<std::uint8_t>(f6c & 0xdfu);
        physics_step_detail::w(s.memory, s.observe, 0x1d398au, esi + 0x6cu, 1u, new_f6c);
        Word c_w12 = static_cast<Word>(w12) & 0xfffffc7fu;
        Word d_w32 = static_cast<Word>(w32) | 0x380u;
        if (slot_tag[0] != 0xffffffffu && slot_idx[0] != 0xffffu) {
            physics_step_detail::w(s.memory, s.observe, 0x1d39a8u, esi + 0x12u, 2u, c_w12 & 0xffffu);
        }
        if (slot_tag[1] != 0xffffffffu && slot_idx[1] != 0xffffu) {
            physics_step_detail::w(s.memory, s.observe, 0x1d39b7u, esi + 0x32u, 2u, d_w32 & 0xffffu);
        }
        s.pop(); // 1d3930 pop esi
        s.pop(); // 1d3930 pop ebx
        s.pop(); // 1d3930 ret
        // Tail checks at 0x1d3ae5..0x1d3b04:
        Word final_eax = (esi & 0xffffff00u) | g47c1b4;
        if (g47c1b4 == 0u) {
            s.flags.logic(0u, 1);
        } else {
            final_eax = slot_tag[1];
            s.flags.minus(slot_tag[1], 0xffffffffu, 4);
            if (slot_tag[1] != 0xffffffffu) {
                s.flags.minus(slot_idx[1], 0xffffu, 2);
            }
        }
        s.gp[0] = (final_eax & 0xffffff00u) | ok;
        s.gp[1] = c_w12;
        s.gp[2] = d_w32;
        s.gp[7] = s.pop();
        s.gp[5] = s.pop();
        s.gp[3] = s.pop();
        s.gp[1] = s.pop(); // pops saved ecx with byte 2 overwritten by `ok`!
        s.pop();
        s.gp[4] += 20u;
        owner_.cursor = 0x1d3bc1u;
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
} // namespace halo2::native_frame_anim_channel_update_fast
