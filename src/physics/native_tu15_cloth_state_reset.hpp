#pragma once
// Boundary adapter for cloth vertex state reset, 11AB10
// (native_tu15_cloth_state_reset_systems.hpp).
// ABI: [ESP+4] = cloth_handle -> RET 4.
// HALO2_REFERENCE_CLOTH_STATE_RESET=1 restores the translated body.
// HALO2_VERIFY_CLOTH_STATE_RESET=1 records the native run and replays
// the unmodified translated body against it.
#include "physics/native_tu15_cloth_state_reset_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <tuple>

namespace halo2::native_cloth_state_reset_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_cloth_state_reset;
using Access = logic::cloth_state_reset::Access;
using Outcome = logic::cloth_state_reset::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CLOTH_STATE_RESET"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CLOTH_STATE_RESET"); return v; }
enum Branch : unsigned {
    empty_vertices,
    reset_vertices,
    branch_count,
};
static_assert(unsigned(Outcome::reset_vertices) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Cloth state reset"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x11ab13u, 0x11ab18u, 0x11ab1fu, 0x11ab24u, 0x11ab34u, 0x11ab43u, 0x11ab47u,
    0x11ab4eu, 0x11ab54u,
    0x11ab60u, 0x11ab63u,
    0x11ab69u, 0x11ab6eu, 0x11ab70u, 0x11ab73u, 0x11ab76u, 0x11ab79u,
    0x11ab7cu, 0x11ab81u, 0x11ab83u, 0x11ab86u, 0x11ab89u, 0x11ab8cu,
    0x11ab8fu,
    0x11ab94u, 0x11ab98u, 0x11ab9au, 0x11ab9du, 0x11aba0u, 0x11aba3u, 0x11aba7u,
    0x11abaau, 0x11abaeu, 0x11abbau, 0x11abbeu,
    0x11abc5u, 0x11abcbu, 0x11abd0u, 0x11abd2u, 0x11abd5u, 0x11abd8u, 0x11abdbu, 0x11abdfu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::dst_orig_z_write) + 1u);

template<class State, class SyncCloth> struct Adapter : Port<State> {
    SyncCloth &sync_cloth;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, SyncCloth &sc)
        : Port<State>(s, c, t, {}), sync_cloth(sc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t d) const { return this->gp[esp] + d; }
    std::uint32_t ecx_val() const { return this->gp[ecx]; }
    std::uint32_t edx_val() const { return this->gp[edx]; }

    void alloc_frame(std::uint32_t bytes) { this->gp[esp] = this->flags.minus(this->gp[esp], bytes, 4); }
    void push_ebx() { this->push(0x11ab1eu, this->gp[ebx]); }
    void push_esi_edi() {
        this->push(0x11ab22u, this->gp[esi]);
        this->push(0x11ab23u, this->gp[edi]);
    }
    std::uint32_t compute_cloth_offset(std::uint32_t ch, std::uint32_t mask, std::uint32_t stride) {
        this->gp[edi] = this->flags.logic(ch & mask, 4);
        this->gp[edi] = this->flags.product(this->gp[edi], stride);
        return this->gp[edi];
    }
    std::uint32_t finish_inst_and_tag_off(std::uint32_t coff, std::uint32_t cdata, std::uint32_t ctag, std::uint32_t mask, std::uint32_t shift) {
        this->gp[edi] = this->flags.plus(coff, cdata, 4);
        this->gp[ecx] = this->flags.logic(ctag & mask, 4);
        this->gp[ecx] = this->flags.shift(this->gp[ecx], shift, 4);
        return this->gp[edi];
    }
    bool zero_eax_and_cmp_gt_zero(std::uint32_t vcnt) {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->flags.minus(vcnt, this->gp[eax], 4);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }
    void init_loop_norm_ptr_and_push_ebp(std::uint32_t ptr) {
        this->gp[edx] = ptr;
        this->push(0x11ab5bu, this->gp[ebp]);
    }
    std::uint32_t add_vbase_voff(std::uint32_t vbase, std::uint32_t voff) {
        this->gp[ecx] = this->flags.plus(vbase, voff, 4);
        this->gp[ebx] = this->gp[ecx];
        return this->gp[ecx];
    }
    void set_eax(std::uint32_t v) { this->gp[eax] = v; }
    void set_ecx(std::uint32_t v) { this->gp[ecx] = v; }
    std::tuple<std::uint32_t, std::uint32_t, bool> advance_vertex_loop(std::uint32_t i, std::uint32_t voff, std::uint32_t lim, std::uint32_t def_s, std::uint32_t inst_s) {
        this->gp[eax] = this->flags.increment(i, 4, false);
        this->gp[ebx] = this->flags.plus(voff, def_s, 4);
        this->gp[edx] = this->flags.plus(this->gp[edx], inst_s, 4);
        this->flags.minus(this->gp[eax], lim, 4);
        return {this->gp[eax], this->gp[ebx], this->flags.sf != this->flags.of};
    }
    void pop_ebp() { this->gp[ebp] = this->pop(0x11abc4u); }
    std::uint32_t advance_edi_origin(std::uint32_t inst, std::uint32_t off) {
        this->gp[edi] = this->flags.plus(inst, off, 4);
        return this->gp[edi];
    }
    void call_sync() { this->call(0x11abe2u, 0x11abe7u, 0x11a160u, sync_cloth); }
    void finish(std::uint32_t bytes, std::uint32_t ret_pop) {
        this->gp[edi] = this->pop(0x11abe7u);
        this->gp[esi] = this->pop(0x11abe8u);
        this->gp[ebx] = this->pop(0x11abe9u);
        this->gp[esp] = this->flags.plus(this->gp[esp], bytes, 4);
        this->ret(0x11abedu, ret_pop);
        this->publish(0x11abedu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == cloth_table_read || a == default_norm_ptr_read || a == norm_z_read ||
            a == local_idx_reload_read || a == orig_y_read || a == arg_cloth_handle_sync_read)
            this->gp[eax] = value;
        else if (a == tag_instances_read || a == orig_x_read)
            this->gp[edx] = value;
        else if (a == cloth_data_read || a == src_z0_read || a == src_x1_read || a == src_y1_read ||
                 a == norm_x_read || a == norm_y_read || a == local_off_reload_read)
            this->gp[ebx] = value;
        else if (a == arg_cloth_handle_read)
            this->gp[edi] = value;
        else if (a == cloth_tag_read || a == vertex_count_read || a == def_verts_ptr_read ||
                 a == src_z1_read || a == vertex_count_loop_read || a == default_orig_ptr_read || a == orig_z_read)
            this->gp[ecx] = value;
        else if (a == cloth_def_read)
            this->gp[esi] = value;
        else if (a == src_x0_read || a == src_y0_read)
            this->gp[ebp] = value;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::cloth_state_reset::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class SyncCloth>
bool bridge(State &s, Reference reference, SyncCloth sync_cloth) {
    return run_owner(s, 0x11ab10u, 0x11abedu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, SyncCloth>(v, c, t, sync_cloth); });
}
} // namespace halo2::native_cloth_state_reset_detail
