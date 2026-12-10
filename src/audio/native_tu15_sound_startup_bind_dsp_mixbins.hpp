#pragma once
// Boundary adapter for sound startup DSP mixbin binder, 1973E0
// (native_tu15_sound_startup_bind_dsp_mixbins_systems.hpp).
// ABI: EDI = dsound* -> void, calls 3856C6 (routed) and 2275A0 (direct), RET 0.
// HALO2_REFERENCE_SOUND_STARTUP_BIND_DSP_MIXBINS=1 restores the translated body.
// HALO2_VERIFY_SOUND_STARTUP_BIND_DSP_MIXBINS=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_startup_bind_dsp_mixbins_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_startup_bind_dsp_mixbins_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_startup_bind_dsp_mixbins;
using Access = logic::sound_startup_bind_dsp_mixbins::Access;
using Outcome = logic::sound_startup_bind_dsp_mixbins::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_STARTUP_BIND_DSP_MIXBINS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_STARTUP_BIND_DSP_MIXBINS"); return v; }
enum Branch : unsigned {
    effect_count_mismatch,
    scanned_no_bind,
    scanned_with_bind,
    branch_count,
};
static_assert(unsigned(Outcome::scanned_with_bind) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound startup bind DSP mixbins"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1973e0u, 0x1973e5u, 0x1973e7u, 0x197400u, 0x197416u, 0x19741cu, 0x19747cu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::entry_effect_mask_read) + 1u);

template<class State, class Route, class AllocStreamChild> struct Adapter : Port<State> {
    Route &route;
    AllocStreamChild &alloc_stream_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r, AllocStreamChild &ac)
        : Port<State>(s, c, t, {}), route(r), alloc_stream_child(ac) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_val() const { return this->gp[esp]; }

    bool alloc_frame_and_check_count(std::uint32_t frame, std::uint32_t count, std::uint32_t expected) {
        this->gp[esp] = this->flags.minus(this->gp[esp], frame, 4);
        this->flags.minus(count, expected, 4);
        return this->flags.zf;
    }
    std::uint32_t init_loop() {
        this->push(0x1973f5u, this->gp[esi]);
        this->gp[esi] = this->flags.logic(this->gp[esi] ^ this->gp[esi], 4);
        return this->gp[esi];
    }
    void query_effect_info(std::uint32_t eff_idx, std::uint32_t info_sz, std::uint32_t info_off, std::uint32_t target) {
        this->push(0x197406u, info_sz);
        this->gp[edx] = this->gp[esp] + info_off;
        this->push(0x19740cu, this->gp[edx]);
        this->push(0x19740du, 0u);
        this->push(0x19740fu, eff_idx);
        this->push(0x197410u, this->gp[edi]);
        this->call_routed(route, 0x197411u, 0x197416u, target);
    }
    std::uint32_t decode_mixbin(std::uint32_t raw_val, std::uint32_t r1_min, std::uint32_t r1_max,
                                std::uint32_t r2_min, std::uint32_t r2_max, std::uint32_t invalid) {
        this->gp[ecx] = this->flags.logic(this->gp[ecx] | invalid, 4);
        this->flags.minus(raw_val, r1_min, 4);
        bool in_r1 = false;
        if (this->flags.cf) {
            this->gp[edx] = r1_min;
            this->flags.minus(this->gp[edx], raw_val, 4);
            in_r1 = this->flags.zf;
        } else {
            this->flags.minus(raw_val, r1_max, 4);
            if (this->flags.cf || this->flags.zf) {
                in_r1 = true;
            } else {
                this->gp[edx] = r1_max;
                this->flags.minus(this->gp[edx], raw_val, 4);
                in_r1 = this->flags.zf;
            }
        }
        if (in_r1) {
            this->gp[ecx] = raw_val - r1_min;
            this->gp[ecx] = this->flags.right(this->gp[ecx], 5u, 4, false);
        }
        this->flags.minus(this->gp[ecx], invalid, 4);
        this->gp[edx] = this->gp[ecx];
        if (!this->flags.zf) return this->gp[edx];

        this->gp[ecx] = this->flags.logic(this->gp[ecx] | this->gp[ecx], 4);
        this->flags.minus(raw_val, r2_min, 4);
        bool in_r2 = false;
        if (this->flags.cf) {
            this->gp[edx] = r2_min;
            this->flags.minus(this->gp[edx], raw_val, 4);
            in_r2 = this->flags.zf;
        } else {
            this->flags.minus(raw_val, r2_max, 4);
            if (this->flags.cf || this->flags.zf) {
                in_r2 = true;
            } else {
                this->gp[edx] = r2_max;
                this->flags.minus(this->gp[edx], raw_val, 4);
                in_r2 = this->flags.zf;
            }
        }
        if (in_r2) {
            this->gp[ecx] = raw_val - r2_min;
            this->gp[ecx] = this->flags.right(this->gp[ecx], 5u, 4, false);
        }
        this->gp[edx] = this->gp[ecx];
        return this->gp[edx];
    }
    bool should_bind(std::uint32_t eff_idx, std::uint8_t bind_mask, std::uint32_t mixbin, std::uint32_t invalid) {
        this->gp[eax] = 1u;
        this->gp[eax] = this->flags.shift(this->gp[eax], std::uint8_t(eff_idx & 0xffu), 4);
        this->flags.logic(std::uint8_t(this->gp[eax] & 0xffu) & bind_mask, 1);
        if (this->flags.zf) return false;
        this->flags.minus(mixbin, invalid, 4);
        return !this->flags.zf;
    }
    void bind_mixbin(std::uint32_t mixbin, std::uint32_t target) {
        this->push(0x197492u, mixbin);
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
        this->call(0x197495u, 0x19749au, target, alloc_stream_child);
    }
    bool advance_loop(std::uint32_t &off, std::uint32_t stride, std::uint32_t limit) {
        this->gp[esi] = this->flags.plus(this->gp[esi], stride, 4);
        off = this->gp[esi];
        this->flags.minus(this->gp[esi], limit, 4);
        return this->flags.cf;
    }
    void finish_after_loop(std::uint32_t frame) {
        this->gp[esi] = this->pop(0x1974a6u);
        finish_early(frame);
    }
    void finish_early(std::uint32_t frame) {
        this->gp[esp] = this->flags.plus(this->gp[esp], frame, 4);
        this->ret(0x1974aau, 0u);
        this->publish(0x1974aau);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case dsp_state_ptr_read:
        case dsp_effect_count_read:
        case entry_effect_index_read:
        case info_field_value_read: this->gp[eax] = v; break;
        case dsp_image_desc_ptr_read:
        case entry_field_index_read:
        case entry_effect_mask_read: this->gp[ecx] = v; break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_startup_bind_dsp_mixbins::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route, class AllocStreamChild>
bool bridge(State &s, Reference reference, Route route, AllocStreamChild alloc_stream_child) {
    return run_owner(s, 0x1973e0u, 0x1974aau, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route, AllocStreamChild>(v, c, t, route, alloc_stream_child);
        });
}
} // namespace halo2::native_sound_startup_bind_dsp_mixbins_detail
