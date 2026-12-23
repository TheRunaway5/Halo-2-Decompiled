#pragma once
// Boundary adapter for portal 2D polygon clip wrapper, 1761E0
// (native_tu15_light_portal_clip_polygon_systems.hpp).
// ABI: custom register call (EAX=clip poly, ECX=src poly, EBX=dst poly), RET 0.
// HALO2_REFERENCE_LIGHT_PORTAL_CLIP_POLYGON=1 restores the translated body.
// HALO2_VERIFY_LIGHT_PORTAL_CLIP_POLYGON=1 records the native run and replays
// the unmodified translated body against it.
#include "pstencil/native_tu15_light_portal_clip_polygon_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstdint>

namespace halo2::native_light_portal_clip_polygon_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_light_portal_clip_polygon;
using Outcome = logic::light_portal_clip_polygon::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_LIGHT_PORTAL_CLIP_POLYGON");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_LIGHT_PORTAL_CLIP_POLYGON");
    return v;
}
enum Branch : unsigned {
    clipped_valid,
    clipped_degenerate,
    fallback_copy_valid,
    fallback_copy_degenerate,
    branch_count,
};
static_assert(unsigned(Outcome::fallback_copy_degenerate) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Light portal clip polygon"}; return v; }

template<class State, class ClipFn>
struct Adapter : Port<State> {
    static void set_low_word(std::uint32_t &reg, std::uint32_t v) { reg = (reg & 0xffff0000u) | (v & 0xffffu); }
    ClipFn &clip_fn;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, ClipFn &cf)
        : Port<State>(s, c, t, {}), clip_fn(cf) {}

    static std::uint32_t sign_extend16(std::uint32_t v) {
        return std::uint32_t(std::int32_t(std::int16_t(v & 0xffffu)));
    }

    bool invoke_clip_and_check_sentinel() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        this->push(0x1761e0u, gp[esi]);
        gp[esi] = gp[ecx];
        gp[ecx] = this->read(0x1761e3u, gp[ebx] + logic::kVerticesOffset, 4);
        gp[edx] = this->read(0x1761e6u, gp[esi] + logic::kVerticesOffset, 4);
        this->push(0x1761e9u, logic::kClipEpsilonBits);
        this->push(0x1761eeu, gp[ecx]);
        gp[ecx] = flags.logic(0u, 4);
        set_low_word(gp[ecx], this->read(0x1761f1u, gp[esi] + logic::kCountOffset, 2));
        this->push(0x1761f5u, logic::kMaxOutputVertices);
        this->push(0x1761f7u, gp[edx]);
        set_low_word(gp[edx], this->read(0x1761f8u, gp[eax] + logic::kCountOffset, 2));
        this->push(0x1761fcu, gp[ecx]);
        gp[ecx] = this->read(0x1761fdu, gp[eax] + logic::kVerticesOffset, 4);
        this->call(0x176200u, 0x176205u, logic::kClipPolygonsTarget, clip_fn);
        flags.minus(gp[eax] & 0xffffu, logic::kUnchangedSentinel, 2);
        this->store(0x176209u, gp[ebx] + logic::kCountOffset, 2, gp[eax] & 0xffffu);
        return flags.zf;
    }

    void copy_source_polygon_to_dest() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        set_low_word(gp[edx], this->read(0x17620fu, gp[esi] + logic::kCountOffset, 2));
        this->store(0x176213u, gp[ebx] + logic::kCountOffset, 2, gp[edx] & 0xffffu);
        gp[ecx] = sign_extend16(this->read(0x176217u, gp[esi] + logic::kCountOffset, 2));
        gp[esi] = this->read(0x17621bu, gp[esi] + logic::kVerticesOffset, 4);
        gp[ecx] = flags.shift(gp[ecx], 3u, 4);
        gp[eax] = gp[ecx];
        this->push(0x176223u, gp[edi]);
        gp[edi] = this->read(0x176224u, gp[ebx] + logic::kVerticesOffset, 4);
        gp[ecx] = flags.right(gp[ecx], 2u, 4, false);
        const std::uint32_t d4 = (this->s.other_flags & 0x400u) ? 0xfffffffcu : 4u;
        while (gp[ecx]) {
            const std::uint32_t x = this->read(0x17622au, gp[esi], 4);
            this->store(0x17622au, gp[edi], 4, x);
            gp[esi] += d4;
            gp[edi] += d4;
            --gp[ecx];
        }
        gp[ecx] = flags.logic(gp[eax] & 3u, 4);
        const std::uint32_t d1 = (this->s.other_flags & 0x400u) ? 0xffffffffu : 1u;
        while (gp[ecx]) {
            const std::uint32_t x = this->read(0x176231u, gp[esi], 1);
            this->store(0x176231u, gp[edi], 1, x);
            gp[esi] += d1;
            gp[edi] += d1;
            --gp[ecx];
        }
        gp[edi] = this->pop(0x176233u);
    }

    bool finalize_valid_check() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[eax] = flags.logic(0u, 4);
        const std::uint32_t count = this->read(0x176236u, gp[ebx] + logic::kCountOffset, 2);
        flags.minus(count, logic::kMinValidVertices, 2);
        gp[esi] = this->pop(0x17623bu);
        const bool valid = (flags.sf == flags.of);
        set_low_byte(gp[eax], valid ? 1u : 0u);
        return valid;
    }

    void run() {
        const auto outcome = logic::light_portal_clip_polygon::clip(*this);
        this->reached(unsigned(outcome));
        this->ret(0x17623fu, 0u);
        this->publish(0x17623fu);
    }
};

template<class State, class Reference, class ClipFn>
inline bool bridge(State &s, Reference &&reference, ClipFn &&clip_fn) {
    return run_owner(
        s, 0x1761e0u, 0x17623fu, reference_mode(), verify_mode(), coverage(), summary(),
        std::forward<Reference>(reference),
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, std::decay_t<ClipFn>>{v, c, t, clip_fn};
        });
}
} // namespace halo2::native_light_portal_clip_polygon_detail
