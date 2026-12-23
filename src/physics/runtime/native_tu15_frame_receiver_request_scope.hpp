#pragma once

#include "physics/runtime/native_tu15_frame_receiver_request.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <immintrin.h>

namespace halo2::native_frame_receiver_request {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame receiver request: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_RECEIVER_REQUEST", "HALO2_REFERENCE_RECEIVER_REQUEST",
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
        const Word edi = req.gp[7];
        if (!native_motion_transfer::admit_depths(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 8u || (top & 3u) || top - 8u < owner_.low || top > owner_.high - 8u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (!owner_.bank.try_write_extent(top - 8u, 8u) ||
            !owner_.unwatched(owner_.receipts, top - 8u, 8u)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (edi == 0u) {
            s.gp = req.gp;
            s.flags.cf = req.flags.cf;
            s.flags.pf = req.flags.pf;
            s.flags.af = req.flags.af;
            s.flags.zf = req.flags.zf;
            s.flags.sf = req.flags.sf;
            s.flags.of = req.flags.of;
            owner_.cursor = req.site;
            s.push(req.site, req.resume);
            s.flags.logic(0u, 4);
            s.pop();
            s.gp[4] += 8u;
            owner_.cursor = 0x47917u;
            s.fp.status = s.fp.word();
            if (stats) ++stats->direct;
            return true;
        }
        Word count{}, base{};
        if (!try_u32(0x4c2aa0u, count)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word entry_ptr = 0u;
        const bool has_room = static_cast<std::int32_t>(count) < 0x400;
        if (has_room) {
            if (!try_u32(0x4c2aa8u, base)) {
                if (stats) ++stats->policy;
                return false;
            }
            entry_ptr = count * 0x70u + base;
            if (entry_ptr > 0xffffffffu - 0x6fu ||
                !owner_.bank.try_write_extent(0x4c2aa0u, 4u) ||
                !owner_.unwatched(owner_.receipts, 0x4c2aa0u, 4u) ||
                !owner_.bank.try_write_extent(entry_ptr, 0x70u) ||
                !owner_.unwatched(owner_.receipts, entry_ptr, 0x70u)) {
                if (stats) ++stats->policy;
                return false;
            }
        } else {
            if (!owner_.bank.try_write_extent(0x4c2ab1u, 1u) ||
                !owner_.unwatched(owner_.receipts, 0x4c2ab1u, 1u)) {
                if (stats) ++stats->policy;
                return false;
            }
        }
        Word pos_x{}, pos_y{}, pos_z{}, arg0{}, arg1{};
        Word cam_px{}, cam_py{}, cam_pz{}, cam_fx{}, cam_fy{}, cam_fz{};
        std::uint8_t warn_flag{};
        if (entry_ptr != 0u) {
            const Word esi = req.gp[6];
            if (esi > 0xffffffffu - 11u ||
                overlaps(esi, 12u, entry_ptr, 0x70u) ||
                overlaps(esi, 12u, top - 8u, 8u) ||
                overlaps(0x491e38u, 24u, entry_ptr, 0x70u) ||
                overlaps(top, 8u, entry_ptr, 0x70u) ||
                !try_u32(esi + 0u, pos_x) || !try_u32(esi + 4u, pos_y) || !try_u32(esi + 8u, pos_z) ||
                !try_u32(0x491e38u, cam_px) || !try_u32(0x491e3cu, cam_py) || !try_u32(0x491e40u, cam_pz) ||
                !try_u32(0x491e44u, cam_fx) || !try_u32(0x491e48u, cam_fy) || !try_u32(0x491e4cu, cam_fz) ||
                !try_u32(top + 0u, arg0) || !try_u32(top + 4u, arg1)) {
                if (stats) ++stats->policy;
                return false;
            }
        } else {
            if (!try_u8(0x56e198u, warn_flag) ||
                !owner_.bank.try_write_extent(0x56e198u, 1u) ||
                !owner_.unwatched(owner_.receipts, 0x56e198u, 1u)) {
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
        s.push(0x47868u, 0x4786du);
        if (has_room) {
            physics_step_detail::w(s.memory, s.observe, 0x1e2ceu, entry_ptr, 4u, 0u);
            physics_step_detail::w(s.memory, s.observe, 0x1e2d0u, 0x4c2aa0u, 4u, count + 1u);
            physics_step_detail::w(s.memory, s.observe, 0x1e2d6u, entry_ptr + 0xcu, 1u, 0u);
            s.gp[1] = count + 1u;
            s.gp[2] = 0u;
        } else {
            std::uint8_t ov{};
            if (try_u8(0x4c2ab1u, ov) && ov != 0u) {
                physics_step_detail::w(s.memory, s.observe, 0x1e2e2u, 0x4c2ab1u, 1u, 0u);
            }
            s.gp[1] = count;
            s.gp[2] = 0u;
        }
        s.pop(); // return from 0x1e2b0
        s.gp[0] = entry_ptr;
        s.flags.logic(entry_ptr, 4);
        if (entry_ptr == 0u) {
            s.gp[0] = (s.gp[0] & 0xffffff00u) | warn_flag;
            s.flags.logic(warn_flag, 1);
            if (warn_flag == 0u) {
                physics_step_detail::w(s.memory, s.observe, 0x47910u, 0x56e198u, 1u, 1u);
            }
            s.pop();
            s.gp[4] += 8u;
            owner_.cursor = 0x47917u;
        } else {
            __m128 x0 = _mm_sub_ss(_mm_set_ss(std::bit_cast<float>(pos_x)), _mm_set_ss(std::bit_cast<float>(cam_px)));
            __m128 x1 = _mm_sub_ss(_mm_set_ss(std::bit_cast<float>(pos_y)), _mm_set_ss(std::bit_cast<float>(cam_py)));
            __m128 x2 = _mm_sub_ss(_mm_set_ss(std::bit_cast<float>(pos_z)), _mm_set_ss(std::bit_cast<float>(cam_pz)));
            __m128 x3 = _mm_mul_ss(_mm_set_ss(std::bit_cast<float>(cam_fz)), x2);
            x2 = _mm_mul_ss(_mm_set_ss(std::bit_cast<float>(cam_fy)), x1);
            x1 = _mm_mul_ss(_mm_set_ss(std::bit_cast<float>(cam_fx)), x0);
            x0 = _mm_xor_ps(x0, x0);
            x3 = _mm_add_ss(x3, x2);
            x3 = _mm_add_ss(x3, x1);
            x0 = _mm_sub_ss(x0, x3);
            s.xmm[0] = x0;
            s.xmm[1] = x1;
            s.xmm[2] = x2;
            s.xmm[3] = x3;
            physics_step_detail::w(s.memory, s.observe, 0x4789bu, entry_ptr + 0x0u, 4u, 3u);
            physics_step_detail::w(s.memory, s.observe, 0x478c8u, entry_ptr + 0x20u, 4u, 0x48e30u);
            physics_step_detail::w(s.memory, s.observe, 0x478dbu, entry_ptr + 0x4u, 4u, std::bit_cast<Word>(_mm_cvtss_f32(x0)));
            physics_step_detail::w(s.memory, s.observe, 0x478e5u, entry_ptr + 0x64u, 4u, pos_x);
            physics_step_detail::w(s.memory, s.observe, 0x478eau, entry_ptr + 0x68u, 4u, pos_y);
            physics_step_detail::w(s.memory, s.observe, 0x478f0u, entry_ptr + 0x6cu, 4u, pos_z);
            physics_step_detail::w(s.memory, s.observe, 0x478fbu, entry_ptr + 0x24u, 4u, arg0);
            physics_step_detail::w(s.memory, s.observe, 0x478feu, entry_ptr + 0x28u, 4u, arg1);
            physics_step_detail::w(s.memory, s.observe, 0x47901u, entry_ptr + 0x2cu, 4u, edi);
            s.gp[1] = arg0;
            s.gp[2] = arg1;
            s.pop();
            s.gp[4] += 8u;
            owner_.cursor = 0x47904u;
        }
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
} // namespace halo2::native_frame_receiver_request
