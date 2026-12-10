#pragma once
// Boundary adapter for renderer D3D device create/reset request, 128A0
// (native_tu15_renderer_device_request_systems.hpp).
// ABI: EAX = DisplayModeRequestLayout* -> AL = ok (RET 0).
// Dispatches 0x3FF320 (Direct3D_CreateDevice) and 0x4018A0 (D3DDevice_Reset).
// HALO2_REFERENCE_RENDERER_DEVICE_REQUEST=1 restores the translated body.
// HALO2_VERIFY_RENDERER_DEVICE_REQUEST=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "rendering/renderer/native_tu15_renderer_device_request_systems.hpp"

namespace halo2::native_renderer_device_request_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_renderer_device_request;
using Access = logic::renderer_device_request::Access;
using Outcome = logic::renderer_device_request::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_RENDERER_DEVICE_REQUEST"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_RENDERER_DEVICE_REQUEST"); return v; }
enum Branch : unsigned {
    created_mode0_in_range,
    created_mode1_clamped_param,
    created_mode2,
    created_mode_default,
    reset_existing_device,
    device_failed_null,
    created_backward_direction,
    branch_count,
};
static_assert(unsigned(Outcome::created_backward_direction) == Branch::created_backward_direction);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Renderer device request"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x128a3u, 0x128a5u, 0x128abu, 0x128aeu, 0x128b4u, 0x128b7u, 0x128bdu, 0x128cfu,
    0x128d5u, 0x128dfu, 0x128e3u, 0x128ecu, 0x128f6u, 0x128fau, 0x128ffu, 0x12903u,
    0x12917u, 0x1291bu, 0x1291fu, 0x12923u, 0x1292bu, 0x1297au, 0x12982u, 0x12932u,
    0x12963u, 0x12974u, 0x1294cu, 0x1295du, 0x1293bu, 0x12942u, 0x1298au, 0x12991u,
    0x12998u, 0x129c2u, 0x129ceu, 0x129ddu, 0x129f4u, 0x129f4u, 0x129feu, 0x12a0cu,
    0x12a11u, 0x12a16u, 0x12a1au,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::device_ready_write) + 1u);

inline std::uint32_t widen16(std::uint32_t raw) {
    return static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(raw & 0xffffu)));
}

template<class State, class Dispatch> struct Adapter : Port<State> {
    Dispatch &dispatch_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &dc)
        : Port<State>(s, c, t, {}), dispatch_child(dc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }
    bool direction_backward() const { return (this->s.other_flags & 1024u) != 0u; }

    void sub_stack() {
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::stack_frame_bytes, 4);
    }

    std::uint32_t begin_present_params_zero() {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(gp[eax] ^ gp[eax], 4);
        this->push(0x128c4u, gp[ebx]);
        this->push(0x128c5u, gp[edi]);
        gp[ecx] = logic::present_params_dwords;
        gp[edi] = gp[esp] + 0x0cu;
        return gp[edi];
    }

    void step_stosd(std::uint32_t next_edi, std::uint32_t next_ecx) {
        this->gp[edi] = next_edi;
        this->gp[ecx] = next_ecx;
    }

    void test_zfmt_flag(std::uint32_t flag_b0) {
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
        this->flags.logic((flag_b0 & 0xffu) & (flag_b0 & 0xffu), 1);
    }

    void capture_zfmt_bool() { set_low_byte(this->gp[ecx], !this->flags.zf ? 1u : 0u); }

    std::uint32_t sub_width(std::uint32_t right_val, std::uint32_t left_val) {
        this->gp[eax] = this->flags.minus(widen16(right_val), widen16(left_val), 4);
        return this->gp[eax];
    }

    std::uint32_t compute_depth_fmt() {
        this->gp[ecx] = this->flags.plus(this->gp[ecx], logic::depth_format_base, 4);
        return this->gp[ecx];
    }

    std::uint32_t compute_height_and_mode(std::uint32_t bottom_val, std::uint32_t top_val, std::uint32_t flags_dw) {
        auto &gp = this->gp;
        gp[ebx] = 1u;
        gp[edx] = this->flags.minus(widen16(bottom_val), widen16(top_val), 4);
        gp[eax] = this->flags.right(flags_dw, 0x10u, 4, true);
        gp[eax] = this->flags.minus(gp[eax], 0u, 4);
        return gp[edx];
    }

    bool mode_is_zero() const { return this->flags.zf; }

    bool dec_mode_check_zero() {
        this->gp[eax] = this->flags.increment(this->gp[eax], 4, true);
        return this->flags.zf;
    }

    std::uint32_t encode_mode1_interval(std::uint32_t vsync) {
        auto &gp = this->gp;
        set_low_byte(gp[ecx], this->flags.minus(0u, vsync & 0xffu, 1));
        gp[ecx] = this->flags.borrow(gp[ecx], gp[ecx], 4);
        gp[ecx] = this->flags.logic(gp[ecx] & logic::immediate_interval_bit, 4);
        gp[ecx] = this->flags.increment(gp[ecx], 4, false);
        return gp[ecx];
    }

    std::uint32_t encode_mode2_interval(std::uint32_t vsync) {
        auto &gp = this->gp;
        set_low_byte(gp[eax], this->flags.minus(0u, vsync & 0xffu, 1));
        gp[eax] = this->flags.borrow(gp[eax], gp[eax], 4);
        gp[eax] = this->flags.logic(gp[eax] & logic::immediate_interval_bit, 4);
        gp[eax] = this->flags.plus(gp[eax], 2u, 4);
        return gp[eax];
    }

    bool test_device_nonnull(std::uint32_t dev) {
        this->flags.logic(dev & dev, 4);
        return !this->flags.zf;
    }

    void call_create_device() {
        auto &gp = this->gp;
        gp[eax] = gp[esp] + 0x0cu;
        this->push(0x129a2u, gp[eax]);
        gp[ecx] = logic::d3d_device_ptr_global;
        gp[eax] = logic::create_device_flags;
        this->push(0x129adu, 0x129b2u);
        this->enter(logic::create_device_target, [&](State &st) {
            dispatch_child(st, logic::create_device_target, 0x129adu, false);
        });
    }

    void call_reset_device() {
        this->gp[ebx] = this->gp[esp] + 0x0cu;
        this->push(0x129b8u, 0x129bdu);
        this->enter(logic::reset_device_target, [&](State &st) {
            dispatch_child(st, logic::reset_device_target, 0x129b8u, false);
        });
        this->gp[ebx] = 1u;
    }

    void prepare_fail_clear() {
        this->gp[edi] = this->pop(0x129cbu);
        set_low_byte(this->gp[eax], this->flags.logic((this->gp[eax] & 0xffu) ^ (this->gp[eax] & 0xffu), 1));
    }

    void finish_fail() {
        auto &gp = this->gp;
        gp[ebx] = this->pop(0x129d8u);
        gp[esp] = this->flags.plus(gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0x129dcu, 0u);
        this->publish(0x129dcu);
    }

    bool test_param_negative(std::uint32_t param) {
        this->flags.logic(param & param, 4);
        return this->flags.sf != this->flags.of;
    }

    void begin_state_copy(std::uint32_t src_addr, std::uint32_t dst_addr) {
        auto &gp = this->gp;
        this->push(0x129e4u, gp[esi]);
        gp[ecx] = logic::default_state_dwords;
        gp[esi] = src_addr;
        gp[edi] = dst_addr;
    }

    void step_movsd(std::uint32_t next_esi, std::uint32_t next_edi, std::uint32_t next_ecx) {
        this->gp[esi] = next_esi;
        this->gp[edi] = next_edi;
        this->gp[ecx] = next_ecx;
    }

    void pop_esi() { this->gp[esi] = this->pop(0x129f6u); }

    bool param_exceeds_max(std::uint32_t param) {
        this->flags.minus(param, logic::max_valid_param, 4);
        return !(this->flags.zf || (this->flags.sf != this->flags.of));
    }

    void set_invalid_eax_pop_edi() {
        this->gp[eax] = this->flags.logic(this->gp[eax] | logic::invalid_cache_value, 4);
        this->gp[edi] = this->pop(0x12a0bu);
    }

    void finish_ok() {
        auto &gp = this->gp;
        gp[ebx] = this->pop(0x12a20u);
        gp[esp] = this->flags.plus(gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0x12a24u, 0u);
        this->publish(0x12a24u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case req_flags_read:
            gp[ecx] = v;
            break;
        case req_param_read:
            gp[edx] = v;
            break;
        case req_extra_read:
        case global_flags_reload:
        case device_ptr_check_read:
        case device_ptr_post_read:
        case param_clamp_read:
            gp[eax] = v;
            break;
        case global_flags_byte0_read:
            set_low_byte(gp[edx], v);
            break;
        case display_left_read:
        case display_bottom_read:
        case refresh_rate_read:
            gp[edx] = widen16(v);
            break;
        case display_right_read:
            gp[eax] = widen16(v);
            break;
        case display_top_read:
            gp[ecx] = widen16(v);
            break;
        case vsync_mode1_read:
            set_low_byte(gp[ecx], v);
            break;
        case vsync_mode2_read:
        case local_ok_read:
            set_low_byte(gp[eax], v);
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::renderer_device_request::run(memory, *this, this->gp[eax]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference reference, Dispatch dispatch_child) {
    return run_owner(s, 0x128a0u, 0x12a24u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Dispatch>(v, c, t, dispatch_child);
        });
}
} // namespace halo2::native_renderer_device_request_detail
