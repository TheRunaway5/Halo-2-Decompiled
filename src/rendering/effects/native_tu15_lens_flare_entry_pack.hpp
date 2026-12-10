#pragma once
// Boundary adapter for lens flare render entry packer, 2E210
// (native_tu15_lens_flare_entry_pack_systems.hpp).
// ABI: ECX = tag_datum, EAX = pos_ptr, EDI = dir_ptr, ESI = out_entry_ptr,
//      [ESP+4] = rgb_ptr, [ESP+8] = alpha, [ESP+0xC] = intensity, [ESP+0x10] = packed_color -> RET 16.
// HALO2_REFERENCE_LENS_FLARE_ENTRY_PACK=1 restores the translated body.
// HALO2_VERIFY_LENS_FLARE_ENTRY_PACK=1 records the native run and replays
// the unmodified translated body against it.
#include "rendering/effects/native_tu15_lens_flare_entry_pack_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/physics_contact_runtime_internal.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_lens_flare_entry_pack_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_lens_flare_entry_pack;
using Access = logic::lens_flare_entry_pack::Access;
using Outcome = logic::lens_flare_entry_pack::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_LENS_FLARE_ENTRY_PACK"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_LENS_FLARE_ENTRY_PACK"); return v; }
enum Branch : unsigned {
    prepacked_color_path,
    packed_float_color_path,
    branch_count,
};
static_assert(unsigned(Outcome::packed_float_color_path) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Lens flare entry pack"}; return v; }

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
inline std::uint32_t scalar_bits(__m128 v) { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(v)); }

inline constexpr std::uint32_t sites[]{
    0x2e220u, // tag_instances_read
    0x2e226u, // tag_def_ptr_read
    0x2e22au, // out_tag_datum_write
    0x2e22cu, // pos_x_read
    0x2e231u, // out_pos_x_write
    0x2e233u, // pos_y_read
    0x2e236u, // out_pos_y_write
    0x2e239u, // pos_z_read
    0x2e23cu, // out_pos_z_write
    0x2e23fu, // dir_x_read
    0x2e243u, // dx_one_read
    0x2e24bu, // dx_scale_read
    0x2e258u, // dx_clamp_zero_write
    0x2e260u, // dx_max_read
    0x2e26bu, // dx_clamp_max_write
    0x2e273u, // dx_clamp_val_write
    0x2e279u, // dx_x87_read
    0x2e285u, // out_dir_x_write
    0x2e288u, // dir_y_read
    0x2e28du, // dy_one_read
    0x2e295u, // dy_scale_read
    0x2e2a2u, // dy_clamp_zero_write
    0x2e2aau, // dy_max_read
    0x2e2b5u, // dy_clamp_max_write
    0x2e2bdu, // dy_clamp_val_write
    0x2e2c3u, // dy_x87_read
    0x2e2cfu, // out_dir_y_write
    0x2e2d2u, // dir_z_read
    0x2e2d7u, // dz_one_read
    0x2e2dfu, // dz_scale_read
    0x2e2ecu, // dz_clamp_zero_write
    0x2e2f4u, // dz_max_read
    0x2e2ffu, // dz_clamp_max_write
    0x2e307u, // dz_clamp_val_write
    0x2e30du, // dz_x87_read
    0x2e319u, // out_dir_z_write
    0x2e31cu, // tag_flags_read
    0x2e323u, // prepack_alpha_read
    0x2e329u, // prepack_scale_read
    0x2e336u, // prepack_clamp_zero_write
    0x2e33eu, // prepack_max_read
    0x2e349u, // prepack_clamp_max_write
    0x2e351u, // prepack_clamp_val_write
    0x2e357u, // prepack_x87_read
    0x2e360u, // prepack_color_arg_read
    0x2e364u, // out_prepack_scale_write
    0x2e367u, // out_prepack_color_write
    0x2e36eu, // pack_intensity_read
    0x2e374u, // pack_scale_read
    0x2e381u, // pack_clamp_zero_write
    0x2e389u, // pack_max_read
    0x2e394u, // pack_clamp_max_write
    0x2e39cu, // pack_clamp_val_write
    0x2e3a2u, // pack_x87_read
    0x2e3abu, // pack_rgb_ptr_read
    0x2e3afu, // out_pack_scale_write
    0x2e3b2u, // pack_alpha_arg_read
    0x2e3c0u, // out_pack_color_write
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::out_pack_color_write) + 1u);

template<class State, class Ftol, class PackArgb> struct Adapter : Port<State> {
    Ftol ftol;
    PackArgb pack_argb;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Ftol ft, PackArgb pa)
        : Port<State>(s, c, t, {}), ftol(ft), pack_argb(pa) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }
    std::uint32_t tag_datum() const { return this->gp[ecx]; }
    std::uint32_t pos_ptr() const { return this->gp[eax]; }
    std::uint32_t dir_ptr() const { return this->gp[edi]; }
    std::uint32_t out_ptr() const { return this->gp[esi]; }
    std::uint8_t al_byte() const { return std::uint8_t(this->gp[eax] & 0xffu); }
    std::uint32_t xmm0_bits() const { return scalar_bits(this->s.xmm[0]); }
    std::uint32_t xmm1_bits() const { return scalar_bits(this->s.xmm[1]); }

    std::uint32_t prologue_tag_offset(std::uint32_t datum) {
        this->push(0x2e210u, this->gp[ecx]);
        this->s.xmm[1] = _mm_xor_ps(this->s.xmm[1], this->s.xmm[1]);
        std::uint32_t idx = this->flags.logic(datum & logic::datum_index_mask, 4);
        idx = this->flags.shift(idx, logic::tag_entry_shift, 4);
        this->gp[edx] = idx;
        this->push(0x2e21fu, this->gp[ebx]);
        return idx;
    }

    void set_out_pos_ptr(std::uint32_t p) { this->gp[ecx] = p; }
    void set_xmm0(std::uint32_t bits) { this->s.xmm[0] = scalar(bits); }
    void add_xmm0(std::uint32_t bits) { this->s.xmm[0] = _mm_add_ss(this->s.xmm[0], scalar(bits)); }
    void mul_xmm0(std::uint32_t bits) { this->s.xmm[0] = _mm_mul_ss(this->s.xmm[0], scalar(bits)); }

    bool is_xmm0_lt_xmm1() {
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[0], false);
        return !this->flags.cf && !this->flags.zf;
    }

    void set_xmm1_and_cmp_xmm0(std::uint32_t bits) {
        this->s.xmm[1] = scalar(bits);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[1], false);
    }

    bool was_le_or_nan() const { return this->flags.cf || this->flags.zf; }

    void x87_push_and_ftol(std::uint32_t spill_bits, std::uint32_t call_site, std::uint32_t ret_site) {
        this->s.fp.push(physics_step_detail::ext(physics_step_detail::f(spill_bits)));
        this->call(call_site, ret_site, 0x32cc0cu, ftol);
        this->s.xmm[1] = _mm_xor_ps(this->s.xmm[1], this->s.xmm[1]);
    }

    void x87_push_and_ftol_no_zero(std::uint32_t spill_bits, std::uint32_t call_site, std::uint32_t ret_site) {
        this->s.fp.push(physics_step_detail::ext(physics_step_detail::f(spill_bits)));
        this->call(call_site, ret_site, 0x32cc0cu, ftol);
    }

    bool test_prepacked_and_pop_ebx(std::uint8_t flags_byte) {
        this->flags.logic(flags_byte & logic::prepacked_color_flag_mask, 1);
        const bool is_prepacked = !this->flags.zf;
        this->gp[ebx] = this->pop(0x2e320u);
        return is_prepacked;
    }

    std::uint32_t call_pack_argb(std::uint32_t rgb_ptr, std::uint32_t alpha_arg) {
        this->push(0x2e3b6u, rgb_ptr);
        this->push(0x2e3b7u, alpha_arg);
        this->call(0x2e3b8u, 0x2e3bdu, 0x134a50u, pack_argb);
        this->gp[esp] = this->flags.plus(this->gp[esp], 8u, 4);
        return this->gp[eax];
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == tag_instances_read || a == tag_def_ptr_read) this->gp[ebx] = value;
        else if (a == pos_x_read || a == pos_y_read || a == pack_rgb_ptr_read) this->gp[edx] = value;
        else if (a == pos_z_read || a == pack_alpha_arg_read) this->gp[eax] = value;
        else if (a == prepack_color_arg_read) this->gp[ecx] = value;
    }

    void finish(std::uint32_t pop_site, std::uint32_t ret_site) {
        this->gp[ecx] = this->pop(pop_site);
        this->ret(ret_site, logic::ret_pop_bytes);
        this->publish(ret_site);
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::lens_flare_entry_pack::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Ftol, class PackArgb>
bool bridge(State &s, Reference reference, Ftol ftol, PackArgb pack_argb) {
    return run_owner(s, 0x2e210u, 0x2e3c4u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Ftol, PackArgb>(v, c, t, ftol, pack_argb);
        });
}
} // namespace halo2::native_lens_flare_entry_pack_detail
