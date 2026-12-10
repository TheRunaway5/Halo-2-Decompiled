#pragma once
// Boundary adapter for bitmap mipmap count calculator, 359D0
// (native_tu15_bitmap_mipmap_count_systems.hpp).
// ABI: AX = depth, CX = width, stdcall (height, format, linear_flag, max_mips) -> AX = mips (RET 16).
// Direct call: 140E80.
// HALO2_REFERENCE_BITMAP_MIPMAP_COUNT=1 restores the translated body.
// HALO2_VERIFY_BITMAP_MIPMAP_COUNT=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "rendering/renderer/native_tu15_bitmap_mipmap_count_systems.hpp"

namespace halo2::native_bitmap_mipmap_count_detail {
using native_object_tick_detail::Trace;
using native_object_tick_detail::sx16;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_bitmap_mipmap_count;
using Access = logic::bitmap_mipmap_count::Access;
using Outcome = logic::bitmap_mipmap_count::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_BITMAP_MIPMAP_COUNT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_BITMAP_MIPMAP_COUNT"); return v; }
enum Branch : unsigned {
    non_pow2_width,
    non_pow2_height_or_depth,
    linear_no_mips,
    dxt_compressed_mips,
    uncompressed_mips,
    clamped_to_max_mips,
    branch_count,
};
static_assert(unsigned(Outcome::clamped_to_max_mips) == Branch::clamped_to_max_mips);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Bitmap mipmap count"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x359e6u, 0x359ffu, 0x35a0bu, 0x35a49u, 0x35a70u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::arg_max_mips_read) + 1u);

template<class State, class CallLog2> struct Adapter : Port<State> {
    CallLog2 call_log2;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, CallLog2 cl)
        : Port<State>(s, c, t, {}), call_log2(cl) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }

    bool prologue_check_width_pow2() {
        auto &gp = this->gp;
        this->push(0x359d0u, gp[ebx]);
        this->push(0x359d1u, gp[esi]);
        gp[esi] = gp[ecx];
        gp[ecx] = sx16(gp[esi]);
        gp[ebx] = gp[eax];
        gp[edx] = gp[ecx] - 1u;
        gp[eax] = this->flags.logic(gp[eax] ^ gp[eax], 4);
        this->flags.logic(gp[ecx] & gp[edx], 4);
        return this->flags.zf;
    }

    bool push_edi_check_height_pow2(std::uint32_t h_raw) {
        auto &gp = this->gp;
        gp[edx] = sx16(h_raw);
        this->push(0x359ebu, gp[edi]);
        gp[edi] = gp[edx] - 1u;
        this->flags.logic(gp[edx] & gp[edi], 4);
        return this->flags.zf;
    }

    bool check_depth_pow2() {
        auto &gp = this->gp;
        gp[edi] = sx16(gp[ebx]);
        this->push(0x359f6u, gp[ebp]);
        gp[ebp] = gp[edi] - 1u;
        this->flags.logic(gp[edi] & gp[ebp], 4);
        gp[ebp] = this->pop(0x359fcu);
        return this->flags.zf;
    }

    bool is_linear_flag_set(std::uint32_t raw) {
        const std::uint32_t b = raw & 0xffu;
        this->flags.logic(b & b, 1);
        return !this->flags.zf;
    }

    void zero_eax_linear() {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
    }

    bool is_dxt_format(std::uint32_t fmt_raw) {
        auto &gp = this->gp;
        gp[eax] = sx16(fmt_raw);
        this->flags.minus(gp[eax], logic::dxt_format_min, 4);
        if (this->flags.sf != this->flags.of) return false;
        this->flags.minus(gp[eax], logic::dxt_format_max, 4);
        return this->flags.zf || (this->flags.sf != this->flags.of);
    }

    void prepare_dxt_max_dim() {
        auto &gp = this->gp;
        gp[eax] = gp[edx];
        gp[edx] = (static_cast<std::int32_t>(gp[eax]) < 0) ? 0xffffffffu : 0u;
        gp[edx] = this->flags.logic(gp[edx] & 3u, 4);
        gp[eax] = this->flags.plus(gp[eax], gp[edx], 4);
        gp[esi] = this->flags.right(gp[eax], 2u, 4, true);

        gp[eax] = gp[ecx];
        gp[edx] = (static_cast<std::int32_t>(gp[eax]) < 0) ? 0xffffffffu : 0u;
        this->flags.minus(gp[esi], gp[edi], 4);
        gp[ebx] = gp[esi];
        if (this->flags.zf || (this->flags.sf != this->flags.of)) {
            gp[ebx] = gp[edi];
        }
        gp[edx] = this->flags.logic(gp[edx] & 3u, 4);
        gp[eax] = this->flags.plus(gp[eax], gp[edx], 4);
        gp[eax] = this->flags.right(gp[eax], 2u, 4, true);
        this->flags.minus(gp[eax], gp[ebx], 4);
        if (this->flags.zf || (this->flags.sf != this->flags.of)) {
            this->flags.minus(gp[esi], gp[edi], 4);
            gp[eax] = gp[esi];
            if (this->flags.zf || (this->flags.sf != this->flags.of)) {
                gp[eax] = gp[edi];
            }
        }
        gp[ecx] = gp[eax];
    }

    void prepare_uncomp_max_dim() {
        auto &gp = this->gp;
        this->flags.minus(gp[ecx] & 0xffffu, gp[ebx] & 0xffffu, 2);
        gp[eax] = gp[ecx];
        if (this->flags.zf || (this->flags.sf != this->flags.of)) {
            gp[eax] = gp[ebx];
        }
        this->flags.minus(gp[esi] & 0xffffu, gp[eax] & 0xffffu, 2);
        if (!this->flags.zf && (this->flags.sf == this->flags.of)) {
            gp[eax] = gp[esi];
        } else {
            this->flags.minus(gp[ecx] & 0xffffu, gp[ebx] & 0xffffu, 2);
            gp[eax] = gp[ecx];
            if (this->flags.zf || (this->flags.sf != this->flags.of)) {
                gp[eax] = gp[ebx];
            }
        }
        gp[ecx] = sx16(gp[eax]);
    }

    void call_floor_log2() {
        this->push(0x35a6au, 0x35a6fu);
        this->enter(0x140e80u, [&](State &st) { call_log2(st); });
    }

    void pop_edi() {
        this->gp[edi] = this->pop(0x35a6fu);
    }

    bool clamp_to_max_and_finish(std::uint32_t max_mips) {
        auto &gp = this->gp;
        this->flags.minus(max_mips & 0xffffu, gp[eax] & 0xffffu, 2);
        gp[esi] = this->pop(0x35a77u);
        gp[ebx] = this->pop(0x35a78u);
        bool clamped = false;
        if (this->flags.zf || (this->flags.sf != this->flags.of)) {
            gp[eax] = (gp[eax] & ~0xffffu) | (max_mips & 0xffffu);
            clamped = true;
        }
        this->ret(0x35a7eu, logic::stack_cleanup_bytes);
        this->publish(0x35a7eu);
        return clamped;
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        if (a == arg_linear_flag_read) this->gp[eax] = (this->gp[eax] & ~0xffu) | (v & 0xffu);
        else if (a == arg_height_uncomp_read) this->gp[ecx] = v;
        else if (a == arg_max_mips_read) this->gp[ecx] = v;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::bitmap_mipmap_count::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class CallLog2>
bool bridge(State &s, Reference reference, CallLog2 call_log2) {
    return run_owner(s, 0x359d0u, 0x35a7eu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, CallLog2>(v, c, t, call_log2);
        });
}
} // namespace halo2::native_bitmap_mipmap_count_detail
