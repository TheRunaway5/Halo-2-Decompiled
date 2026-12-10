#pragma once
// Boundary adapter for renderer full startup initialization, 12560
// (native_tu15_renderer_startup_init_systems.hpp).
// ABI: void(void) (RET 0). Calls direct run_169d0, run_16a10, run_128a0, and
// dispatches D3D state and renderer subsystem initializers.
// HALO2_REFERENCE_RENDERER_STARTUP_INIT=1 restores the translated body.
// HALO2_VERIFY_RENDERER_STARTUP_INIT=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "rendering/renderer/native_tu15_renderer_startup_init_systems.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_renderer_startup_init_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_renderer_startup_init;
using Access = logic::renderer_startup_init::Access;
using Outcome = logic::renderer_startup_init::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_RENDERER_STARTUP_INIT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_RENDERER_STARTUP_INIT"); return v; }
enum Branch : unsigned {
    already_initialized,
    device_request_failed,
    fallback_texture_failed,
    subsystem_init_failed,
    initialized_forward,
    initialized_backward,
    branch_count,
};
static_assert(unsigned(Outcome::initialized_backward) == Branch::initialized_backward);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Renderer startup init"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x12560u, 0x1257au, 0x12596u, 0x125a0u, 0x125b3u, 0x125c1u, 0x125efu, 0x125f5u,
    0x12602u, 0x12613u, 0x12624u, 0x12634u, 0x12646u, 0x12678u, 0x12688u, 0x126aau,
    0x126bfu, 0x126d1u, 0x126e7u, 0x126fcu, 0x1270eu, 0x12727u, 0x12732u, 0x12741u,
    0x1274bu, 0x12755u, 0x1275bu, 0x12761u, 0x12799u, 0x127ccu, 0x127dfu, 0x127e5u,
    0x127e7u, 0x127edu, 0x127f0u, 0x127f5u, 0x127f8u, 0x127feu, 0x12808u, 0x1280fu,
    0x1282eu, 0x12842u, 0x12847u, 0x12853u, 0x12866u, 0x12873u, 0x1287eu, 0x12886u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::init_flag_write) + 1u);

template<class State, class DefaultsChild, class BoundsChild, class DeviceChild, class Dispatch>
struct Adapter : Port<State> {
    DefaultsChild &defaults_child;
    BoundsChild &bounds_child;
    DeviceChild &device_child;
    Dispatch &dispatch_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t,
            DefaultsChild &dc, BoundsChild &bc, DeviceChild &devc, Dispatch &disp)
        : Port<State>(s, c, t, {}), defaults_child(dc), bounds_child(bc),
          device_child(devc), dispatch_child(disp) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    bool direction_backward() const { return (this->s.other_flags & 1024u) != 0u; }
    std::uint32_t local_ok_addr() const { return this->gp[esp] + 0x0fu; }
    std::uint32_t local_crc_size_addr() const { return this->gp[esp] + 0x14u; }

    void dispatch_call(std::uint32_t target, std::uint32_t site, std::uint32_t next) {
        this->push(site, next);
        this->enter(target, [&](State &st) { dispatch_child(st, target, site, false); });
    }

    bool prologue_already_initialized(std::uint32_t flag_byte) {
        auto &gp = this->gp;
        gp[esp] = this->flags.minus(gp[esp], logic::stack_frame_bytes, 4);
        this->push(0x12568u, gp[ebx]);
        gp[ebx] = this->flags.logic(gp[ebx] ^ gp[ebx], 4);
        this->flags.minus(flag_byte & 0xffu, gp[ebx] & 0xffu, 1);
        return !this->flags.zf;
    }

    void push_esi_edi_and_call_defaults() {
        this->push(0x12573u, this->gp[esi]);
        this->push(0x12574u, this->gp[edi]);
        this->call(0x12575u, 0x1257au, logic::display_defaults_target, defaults_child);
    }

    void call_display_bounds() {
        this->gp[ecx] = 0x24u;
        this->gp[edx] = 0x30u;
        this->call(0x1258cu, 0x12591u, logic::display_bounds_target, bounds_child);
        this->gp[eax] = logic::default_mode_request_addr;
    }

    bool call_device_request() {
        this->call(0x125aau, 0x125afu, logic::device_request_target, device_child);
        this->flags.logic((this->gp[eax] & 0xffu) & (this->gp[eax] & 0xffu), 1);
        return !this->flags.zf;
    }

    void set_esi_gamma() { this->gp[esi] = logic::gamma_table_addr; }

    void call_early_render_setup() {
        dispatch_call(0x16af0u, 0x125c8u, 0x125cdu);
        dispatch_call(0x1c190u, 0x125cdu, 0x125d2u);
        dispatch_call(0x1c7f0u, 0x125d2u, 0x125d7u);
    }

    std::uint32_t call_fallback_texture_init() {
        this->push(0x125d7u, logic::fallback_tex_out_global);
        this->push(0x125dcu, logic::fallback_tex_spec_addr);
        this->gp[eax] = 3u;
        dispatch_call(0x1d3d0u, 0x125e6u, 0x125ebu);
        set_low_byte(this->gp[edx], this->gp[eax] & 0xffu);
        return this->gp[edx] & 0xffu;
    }

    bool test_fallback_ok(std::uint32_t ok_dl) {
        this->flags.minus(ok_dl & 0xffu, this->gp[ebx] & 0xffu, 1);
        return !this->flags.zf;
    }

    void call_bind_fallback_stage(std::uint32_t stage, std::uint32_t tex_ptr) {
        static constexpr std::uint32_t push_sites[]{0x125fau, 0x12608u, 0x12619u, 0x12629u};
        static constexpr std::uint32_t call_sites[]{0x125fdu, 0x1260eu, 0x1261fu, 0x1262fu};
        static constexpr std::uint32_t ret_sites[]{0x12602u, 0x12613u, 0x12624u, 0x12634u};
        this->push(push_sites[stage], tex_ptr);
        if (stage == 0u) {
            this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        } else {
            this->gp[eax] = stage;
        }
        dispatch_call(0x4025b0u, call_sites[stage], ret_sites[stage]);
    }

    bool begin_stage_table_zero(std::uint32_t ok_dl) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(gp[eax] ^ gp[eax], 4);
        this->flags.minus(ok_dl & 0xffu, gp[ebx] & 0xffu, 1);
        gp[ecx] = logic::stage_state_dwords;
        gp[edi] = logic::stage_state_table_base;
        return !this->flags.zf;
    }

    void step_stosd(std::uint32_t next_edi, std::uint32_t next_ecx) {
        this->gp[edi] = next_edi;
        this->gp[ecx] = next_ecx;
    }

    void call_d3d_rs_batch_head() {
        this->gp[eax] = 0x11u;
        dispatch_call(0x400ef0u, 0x12653u, 0x12658u);
        this->push(0x12658u, 2u);
        dispatch_call(0x3ff5d0u, 0x1265au, 0x1265fu);
        this->gp[edx] = 1u;
        this->gp[ecx] = 0x4035cu;
        dispatch_call(0x3ffdd0u, 0x12669u, 0x1266eu);
        this->gp[edx] = 0x203u;
        this->gp[ecx] = 0x40354u;
    }

    void call_d3d_rs_0x3ffdd0(std::uint32_t site, std::uint32_t next) {
        dispatch_call(0x3ffdd0u, site, next);
    }

    void push_ebx_for_3ffa90() { this->push(0x12687u, this->gp[ebx]); }

    void call_d3d_rs_after_65c() {
        dispatch_call(0x3ffa90u, 0x12692u, 0x12697u);
        this->gp[edx] = this->flags.logic(this->gp[edx] ^ this->gp[edx], 4);
        this->gp[ecx] = 0x40338u;
        dispatch_call(0x3ffdd0u, 0x1269eu, 0x126a3u);
        this->gp[edx] = this->flags.logic(this->gp[edx] ^ this->gp[edx], 4);
        this->gp[ecx] = 0x40300u;
    }

    void prep_rs_reg(std::uint32_t edx_val, std::uint32_t ecx_val) {
        this->gp[edx] = edx_val;
        this->gp[ecx] = ecx_val;
    }

    void prep_rs_zero_edx(std::uint32_t ecx_val) {
        this->gp[edx] = this->flags.logic(this->gp[edx] ^ this->gp[edx], 4);
        this->gp[ecx] = ecx_val;
    }

    std::uint32_t or_d3d_flags_and_prep_stage0(std::uint32_t d3d_fl) {
        auto &gp = this->gp;
        gp[edi] = this->flags.logic(d3d_fl | logic::d3d_flags_or_mask, 4);
        this->push(0x1273eu, gp[ebx]);
        gp[esi] = this->flags.logic(gp[esi] ^ gp[esi], 4);
        return gp[edi];
    }

    void call_four_stage_resets() {
        dispatch_call(0x3ffe00u, 0x1276bu, 0x12770u);
        this->push(0x12770u, 1u);
        this->gp[esi] = 1u;
        dispatch_call(0x3ffe00u, 0x12777u, 0x1277cu);
        this->push(0x1277cu, 2u);
        this->gp[esi] = 2u;
        dispatch_call(0x3ffe00u, 0x12783u, 0x12788u);
        this->push(0x12788u, 3u);
        this->gp[esi] = 3u;
        dispatch_call(0x3ffe00u, 0x1278fu, 0x12794u);
    }

    void call_resource_storage_init() {
        dispatch_call(0x1d640u, 0x12794u, 0x12799u);
    }

    bool test_byte_nonzero_ebx(std::uint32_t b) {
        this->flags.minus(b & 0xffu, this->gp[ebx] & 0xffu, 1);
        return !this->flags.zf;
    }

    bool call_sub_bool(std::uint32_t target, std::uint32_t site, std::uint32_t next) {
        dispatch_call(target, site, next);
        this->flags.logic((this->gp[eax] & 0xffu) & (this->gp[eax] & 0xffu), 1);
        return !this->flags.zf;
    }

    void call_tail_pre_inits() {
        dispatch_call(0x1fb90u, 0x12813u, 0x12818u);
        dispatch_call(0x1303c0u, 0x12818u, 0x1281du);
        dispatch_call(0x12ebe0u, 0x1281du, 0x12822u);
    }

    std::uint32_t begin_tail_table_zero() {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(gp[eax] ^ gp[eax], 4);
        gp[ecx] = logic::tail_table_dwords;
        gp[edi] = logic::tail_table_base;
        return gp[edi];
    }

    void init_lens_slots() {
        auto &gp = this->gp;
        gp[esi] = this->flags.logic(gp[esi] ^ gp[esi], 4);
        for (;;) {
            gp[eax] = gp[esi];
            dispatch_call(0x20e30u, 0x12834u, 0x12839u);
            gp[esi] = this->flags.increment(gp[esi], 4, false);
            this->flags.minus(gp[esi], logic::lens_slot_count, 4);
            if (!(this->flags.sf != this->flags.of)) break;
        }
    }

    std::uint32_t compute_tail_block(std::uint32_t offset, std::uint32_t base) {
        this->gp[esi] = offset + base;
        return this->gp[esi];
    }

    std::uint32_t advance_bump_offset(std::uint32_t offset) {
        this->gp[eax] = this->flags.plus(offset, logic::tail_block_size_bytes, 4);
        return this->gp[eax];
    }

    void prepare_tail_crc() {
        this->push(0x12858u, logic::bump_crc_global);
        this->gp[edi] = 4u;
        this->gp[eax] = this->gp[esp] + 0x14u;
    }

    void call_tail_crc() { dispatch_call(0x166a80u, 0x1286eu, 0x12873u); }
    void call_tail_state_init() { dispatch_call(0x20e90u, 0x12879u, 0x1287eu); }

    bool test_final_ok_and_pop_esi_edi(std::uint32_t ok_byte) {
        this->flags.minus(ok_byte & 0xffu, this->gp[ebx] & 0xffu, 1);
        this->gp[edi] = this->pop(0x12882u);
        this->gp[esi] = this->pop(0x12883u);
        return !this->flags.zf;
    }

    void finish_already() {
        auto &gp = this->gp;
        gp[ebx] = this->pop(0x1288du);
        gp[esp] = this->flags.plus(gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0x12891u, 0u);
        this->publish(0x12891u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case init_flag_read:
            set_low_byte(gp[eax], v);
            break;
        case unit_one_read:
            this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(v));
            break;
        case fallback_tex_0_read:
        case fallback_tex_3_read:
        case palette_src_1_read:
        case bump_offset_read:
            gp[eax] = v;
            break;
        case fallback_tex_1_read:
        case default_palette_ptr_read:
        case palette_src_2_read:
            gp[ecx] = v;
            break;
        case fallback_tex_2_read:
        case palette_src_0_read:
        case bump_base_read:
            gp[edx] = v;
            break;
        case local_ok_reload:
            set_low_byte(gp[edx], v);
            break;
        case d3d_flags_read:
            gp[edi] = v;
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::renderer_startup_init::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class DefaultsChild, class BoundsChild, class DeviceChild, class Dispatch>
bool bridge(State &s, Reference reference, DefaultsChild defaults_child, BoundsChild bounds_child,
            DeviceChild device_child, Dispatch dispatch_child) {
    return run_owner(s, 0x12560u, 0x12891u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, DefaultsChild, BoundsChild, DeviceChild, Dispatch>(
                v, c, t, defaults_child, bounds_child, device_child, dispatch_child);
        });
}
} // namespace halo2::native_renderer_startup_init_detail
