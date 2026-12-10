#pragma once
// Boundary adapter for render target slot descriptor configurator, 1DF00
// (native_tu15_render_target_slot_configure_systems.hpp).
// ABI: EAX = slot_index, stdcall (7 args: type, w, h, fmt_var, linear, mips, surf_ptr) -> AL = 1/0 (RET 28).
// Direct call: run_1d6d0 (x1 + per-mip).
// HALO2_REFERENCE_RENDER_TARGET_SLOT_CONFIGURE=1 restores the translated body.
// HALO2_VERIFY_RENDER_TARGET_SLOT_CONFIGURE=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "rendering/renderer/native_tu15_render_target_slot_configure_systems.hpp"

namespace halo2::native_render_target_slot_configure_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_render_target_slot_configure;
using Access = logic::render_target_slot_configure::Access;
using Outcome = logic::render_target_slot_configure::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_RENDER_TARGET_SLOT_CONFIGURE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_RENDER_TARGET_SLOT_CONFIGURE"); return v; }
enum Branch : unsigned {
    null_surface_logged,
    null_surface_capped,
    slot_already_occupied,
    configured_zero_mips,
    configured_with_mips,
    branch_count,
};
static_assert(unsigned(Outcome::configured_with_mips) == Branch::configured_with_mips);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Render target slot configure"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1df02u, 0x1df21u, 0x1df2du, 0x1df3bu, 0x1df3fu, 0x1df46u, 0x1df4au, 0x1df4cu,
    0x1df50u, 0x1df54u, 0x1df5au, 0x1df60u, 0x1df66u, 0x1df7cu, 0x1df7fu, 0x1df82u,
    0x1dfa7u, 0x1dfaau, 0x1dfb6u, 0x1dfbcu, 0x1dfc6u, 0x1dfcbu, 0x1dfcfu, 0x1dfd2u,
    0x1dfdcu, 0x1dfdfu, 0x1dfe1u, 0x1dff9u, 0x1dffcu, 0x1e003u, 0x1e00du, 0x1e017u,
    0x1e01fu, 0x1e023u, 0x1e02cu, 0x1e030u, 0x1e034u, 0x1e038u, 0x1e03eu, 0x1e045u,
    0x1e04au, 0x1e04cu, 0x1e04fu, 0x1e052u, 0x1e055u, 0x1e059u, 0x1e066u, 0x1e06cu,
    0x1e071u, 0x1e07au, 0x1e07du, 0x1e081u, 0x1e084u, 0x1e086u, 0x1e08du, 0x1e092u,
    0x1e096u, 0x1e09au, 0x1e09cu, 0x1e09fu, 0x1e0abu, 0x1e0afu, 0x1e0cbu, 0x1e0d8u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::null_counter_write) + 1u);

template<class State, class FormatChild> struct Adapter : Port<State> {
    FormatChild &format_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, FormatChild &fc)
        : Port<State>(s, c, t, {}), format_child(fc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }

    void prologue_push_ecx_ebp() {
        this->push(0x1df00u, this->gp[ecx]);
        this->push(0x1df01u, this->gp[ebp]);
    }

    bool test_null_surface_and_push_esi(std::uint32_t surf_ptr, std::uint32_t slot_index) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.logic(gp[ecx] ^ gp[ecx], 4);
        this->flags.minus(surf_ptr, gp[ecx], 4);
        this->push(0x1df0au, gp[esi]);
        gp[esi] = slot_index;
        set_low_byte(gp[eax], 1u);
        return this->flags.zf;
    }

    bool null_counter_below_cap(std::uint32_t cnt) {
        this->flags.minus(cnt, logic::max_null_surface_logs, 4);
        return this->flags.sf != this->flags.of;
    }

    std::uint32_t inc_counter_and_pop_esi(std::uint32_t cnt) {
        this->gp[ecx] = this->flags.increment(cnt, 4, false);
        this->gp[esi] = this->pop(0x1e0d7u);
        return this->gp[ecx];
    }

    void finish_after_esi_popped() {
        auto &gp = this->gp;
        gp[ebp] = this->pop(0x1e0deu);
        gp[ecx] = this->pop(0x1e0dfu);
        this->ret(0x1e0e0u, logic::stack_cleanup_bytes);
        this->publish(0x1e0e0u);
    }

    void finish_from_1e0bd() {
        auto &gp = this->gp;
        gp[esi] = this->pop(0x1e0bdu);
        gp[ebp] = this->pop(0x1e0beu);
        gp[ecx] = this->pop(0x1e0bfu);
        this->ret(0x1e0c0u, logic::stack_cleanup_bytes);
        this->publish(0x1e0c0u);
    }

    std::uint32_t compute_slot_ptr(std::uint32_t slot_index) {
        this->gp[esi] = this->flags.product(slot_index, logic::render_target_slot_stride);
        this->gp[esi] = this->flags.plus(this->gp[esi], logic::render_target_table_base, 4);
        return this->gp[esi];
    }

    bool is_zero_ecx(std::uint32_t v) {
        this->flags.minus(v, this->gp[ecx], 4);
        return this->flags.zf;
    }

    bool test_byte_nonzero(std::uint32_t b) {
        this->flags.logic((b & 0xffu) & (b & 0xffu), 1);
        return !this->flags.zf;
    }

    void finish_occupied() {
        auto &gp = this->gp;
        gp[esi] = this->pop(0x1e0c3u);
        set_low_byte(gp[eax], this->flags.logic((gp[eax] & 0xffu) ^ (gp[eax] & 0xffu), 1));
        gp[ebp] = this->pop(0x1e0c6u);
        gp[ecx] = this->pop(0x1e0c7u);
        this->ret(0x1e0c8u, logic::stack_cleanup_bytes);
        this->publish(0x1e0c8u);
    }

    void cmp_mips_zero_and_push_edi(std::uint32_t raw_mips) {
        this->flags.minus(raw_mips, this->gp[ecx], 4);
        this->push(0x1df45u, this->gp[edi]);
    }

    std::uint32_t clamp_mip_count(std::uint32_t raw_mips) {
        auto &gp = this->gp;
        if (this->flags.sf != this->flags.of) {
            gp[edx] = this->flags.logic(gp[edx] ^ gp[edx], 4);
        } else {
            this->flags.minus(raw_mips, logic::max_mip_levels, 4);
            if (!this->flags.zf && (this->flags.sf == this->flags.of)) {
                gp[edx] = logic::max_mip_levels;
            }
        }
        return gp[edx];
    }

    std::uint32_t pack_linear_size(std::uint32_t width, std::uint32_t height) {
        auto &gp = this->gp;
        gp[eax] = this->flags.shift(height, 0x0cu, 4);
        gp[eax] = this->flags.minus(gp[eax], 0x1000u, 4);
        gp[ecx] = width * 4u;
        gp[ecx] = this->flags.right(gp[ecx], 6u, 4, false);
        gp[ecx] = this->flags.shift(gp[ecx], 0x18u, 4);
        gp[ecx] = this->flags.minus(gp[ecx], 0x1000000u, 4);
        gp[ecx] = this->flags.logic(gp[ecx] | gp[eax], 4);
        gp[eax] = width + 0xffffffffu;
        gp[ecx] = this->flags.logic(gp[ecx] | gp[eax], 4);
        return gp[ecx];
    }

    std::uint32_t prepare_linear_mask_and_push_ebx(std::uint32_t lin_byte, std::uint32_t slot) {
        auto &gp = this->gp;
        set_low_byte(gp[eax], lin_byte & 0xffu);
        set_low_byte(gp[eax], this->flags.minus(0u, gp[eax] & 0xffu, 1));
        this->push(0x1dfb2u, gp[ebx]);
        gp[ebx] = slot + 4u;
        return gp[ebx];
    }

    std::uint32_t select_linear_size(std::uint32_t packed_size) {
        auto &gp = this->gp;
        gp[eax] = this->flags.borrow(gp[eax], gp[eax], 4);
        gp[eax] = this->flags.logic(gp[eax] & packed_size, 4);
        return gp[eax];
    }

    void push_tex_height(std::uint32_t h) { this->push(0x1dfcau, h); }

    std::uint32_t call_format_pack_tex(std::uint32_t width) {
        this->push(0x1dfd6u, width);
        this->call(0x1dfd7u, 0x1dfdcu, logic::format_pack_target, format_child);
        return this->gp[eax];
    }

    std::uint32_t relocate_tex_data(std::uint32_t tc, std::uint32_t td, std::uint32_t surf_ptr) {
        auto &gp = this->gp;
        gp[edx] = this->flags.logic(tc & logic::d3d_type_mask, 4);
        gp[eax] = this->flags.plus(td, surf_ptr, 4);
        this->flags.minus(gp[edx], logic::d3d_type_pushbuffer, 4);
        if (!this->flags.zf) {
            gp[eax] = this->flags.logic(gp[eax] & logic::d3d_data_addr_mask, 4);
        }
        return gp[eax];
    }

    bool zero_eax_and_check_positive(std::uint32_t loop_mips) {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->flags.minus(loop_mips, this->gp[eax], 4);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }

    std::uint32_t compute_base_bytes(std::uint32_t bw, std::uint32_t bh) {
        auto &gp = this->gp;
        gp[ebp] = this->flags.plus(bw, 0x3fu, 4);
        gp[ebp] = this->flags.logic(gp[ebp] & 0xffffffc0u, 4);
        gp[ebp] = this->flags.product(gp[ebp], bh);
        gp[ebp] = this->flags.shift(gp[ebp], 2u, 4);
        return gp[ebp];
    }

    std::uint32_t init_mip_ptr(std::uint32_t slot) {
        this->gp[edi] = slot + 0x1cu;
        return this->gp[edi];
    }

    std::uint32_t shr_mip_bytes(std::uint32_t cur_base, std::uint32_t shift_amt) {
        this->gp[ebp] = this->flags.right(cur_base, shift_amt & 0xffu, 4, true);
        return this->gp[ebp];
    }

    std::uint32_t add_mip_data(std::uint32_t base_td, std::uint32_t cur_off) {
        this->gp[ecx] = this->flags.plus(base_td, cur_off, 4);
        return this->gp[ecx];
    }

    void push_mip_height(std::uint32_t h_m, std::uint32_t iter) {
        auto &gp = this->gp;
        gp[ecx] = iter;
        gp[edx] = this->flags.right(h_m, gp[ecx] & 0xffu, 4, true);
        gp[eax] = 1u;
        this->push(0x1e065u, gp[edx]);
    }

    std::uint32_t shift_mip_width(std::uint32_t w_m, std::uint32_t iter) {
        this->gp[edx] = this->flags.right(w_m, iter & 0xffu, 4, true);
        return this->gp[edx];
    }

    void push_mip_width(std::uint32_t w_sh) { this->push(0x1e070u, w_sh); }

    std::uint32_t call_format_pack_mip() {
        this->call(0x1e075u, 0x1e07au, logic::format_pack_target, format_child);
        return this->gp[eax];
    }

    std::uint32_t add_off(std::uint32_t off_prev, std::uint32_t mip_bytes) {
        this->gp[eax] = this->flags.plus(off_prev, mip_bytes, 4);
        return this->gp[eax];
    }

    std::uint32_t add_tot(std::uint32_t tot_prev, std::uint32_t mip_bytes) {
        this->gp[edx] = this->flags.plus(tot_prev, mip_bytes, 4);
        return this->gp[edx];
    }

    std::uint32_t inc_tex_common(std::uint32_t tc_prev) {
        this->gp[ecx] = this->flags.increment(tc_prev, 4, false);
        return this->gp[ecx];
    }

    bool step_mip_loop(std::uint32_t iter_prev, std::uint32_t sh_prev, std::uint32_t &mip_ptr,
                       std::uint32_t mips_lim, std::uint32_t &next_iter, std::uint32_t &next_sh) {
        auto &gp = this->gp;
        gp[eax] = this->flags.increment(iter_prev, 4, false);
        gp[ebp] = this->flags.plus(sh_prev, 2u, 4);
        gp[edi] = this->flags.plus(mip_ptr, logic::mip_surface_stride, 4);
        this->flags.minus(gp[eax], mips_lim, 4);
        mip_ptr = gp[edi];
        next_iter = gp[eax];
        next_sh = gp[ebp];
        return this->flags.sf != this->flags.of;
    }

    void finish_success() {
        auto &gp = this->gp;
        gp[ebx] = this->pop(0x1e0b9u);
        set_low_byte(gp[eax], 1u);
        gp[edi] = this->pop(0x1e0bcu);
        gp[esi] = this->pop(0x1e0bdu);
        gp[ebp] = this->pop(0x1e0beu);
        gp[ecx] = this->pop(0x1e0bfu);
        this->ret(0x1e0c0u, logic::stack_cleanup_bytes);
        this->publish(0x1e0c0u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        if (a == arg_surface_read || a == arg_width_base_read || a == local_base_bytes_reload || a == local_shift_upd_read) this->gp[ebp] = v;
        else if (a == slot_locked_chk_read) set_low_byte(this->gp[eax], v);
        else if (a == arg_type_read || a == arg_height_read || a == arg_mips_tex_read || a == tex_data_rel_read ||
                 a == local_iter_reload || a == local_offset_upd_read || a == local_iter_upd_read) this->gp[eax] = v;
        else if (a == arg_mips_read || a == tex_common_rel_read || a == local_offset_read || a == slot_tex_lock_mip_read ||
                 a == arg_height_mip_read || a == arg_width_mip_read || a == slot_total_bytes_read) this->gp[edx] = v;
        else if (a == arg_width_read) this->gp[edi] = v;
        else if (a == arg_linear_byte_read || a == arg_linear_mip_read) set_low_byte(this->gp[edx], v);
        else if (a == arg_height_tex_read || a == slot_mip_count_loop_read || a == local_shift_read ||
                 a == slot_tex_data_mip_read || a == slot_tex_size_mip_read || a == tex_common_inc_read ||
                 a == slot_mip_count_cmp_read || a == null_counter_read) this->gp[ecx] = v;
        else if (a == arg_fmt_variant_tex_read || a == arg_fmt_variant_mip_read) set_low_byte(this->gp[ecx], v);
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::render_target_slot_configure::run(memory, *this, this->gp[eax]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class FormatChild>
bool bridge(State &s, Reference reference, FormatChild format_child) {
    return run_owner(s, 0x1df00u, 0x1e0e0u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, FormatChild>(v, c, t, format_child);
        });
}
} // namespace halo2::native_render_target_slot_configure_detail
