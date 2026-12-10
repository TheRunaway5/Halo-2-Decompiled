#pragma once
// Boundary adapter for cloth instance initializer and warm-up relaxer, 119AC0
// (native_tu15_cloth_instance_init_systems.hpp).
// ABI: EAX = object_handle, [ESP+4] = cloth_handle -> AL = ok, RET 4.
// HALO2_REFERENCE_CLOTH_INSTANCE_INIT=1 restores the translated body.
// HALO2_VERIFY_CLOTH_INSTANCE_INIT=1 records the native run and replays
// the unmodified translated body against it.
#include "physics/native_tu15_cloth_instance_init_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <utility>
#include <xmmintrin.h>

namespace halo2::native_cloth_instance_init_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_cloth_instance_init;
using Access = logic::cloth_instance_init::Access;
using Outcome = logic::cloth_instance_init::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CLOTH_INSTANCE_INIT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CLOTH_INSTANCE_INIT"); return v; }
enum Branch : unsigned {
    attachments_failed,
    empty_vertices_relaxed,
    initialized_and_relaxed,
    branch_count,
};
static_assert(unsigned(Outcome::initialized_and_relaxed) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Cloth instance init"}; return v; }

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
inline std::uint32_t scalar_bits(__m128 v) { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(v)); }

inline constexpr std::uint32_t sites[]{
    0x119ac3u, 0x119acau, 0x119ae1u, 0x119ae6u, 0x119ae9u, 0x119af5u,
    0x119b04u,
    0x119b0eu, 0x119b14u, 0x119b22u,
    0x119b29u, 0x119b2bu,
    0x119b2fu, 0x119b32u, 0x119b35u,
    0x119b39u, 0x119b3cu,
    0x119b46u, 0x119b4cu, 0x119b52u,
    0x119b58u,
    0x119b60u, 0x119b63u,
    0x119b67u, 0x119b72u,
    0x119b77u, 0x119b80u,
    0x119b85u, 0x119ba6u,
    0x119baau, 0x119bb0u, 0x119bb4u,
    0x119bb6u, 0x119bc2u,
    0x119bc8u,
    0x119bdau,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::local_ok_reload_read) + 1u);

template<class State, class BindAttachments, class RelaxCloth> struct Adapter : Port<State> {
    BindAttachments &bind_attachments;
    RelaxCloth &relax_cloth;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, BindAttachments &ba, RelaxCloth &rc)
        : Port<State>(s, c, t, {}), bind_attachments(ba), relax_cloth(rc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t d) const { return this->gp[esp] + d; }
    std::uint32_t esi_val() const { return this->gp[esi]; }
    std::uint32_t xmm3_bits() const { return scalar_bits(this->s.xmm[3]); }

    void alloc_frame(std::uint32_t bytes) { this->gp[esp] = this->flags.minus(this->gp[esp], bytes, 4); }
    void push_ebx() { this->push(0x119ac9u, this->gp[ebx]); }
    void push_ebp_esi_edi() {
        this->push(0x119aceu, this->gp[ebp]);
        this->push(0x119acfu, this->gp[esi]);
        this->push(0x119ad0u, this->gp[edi]);
    }
    std::uint32_t compute_cloth_offset_and_save_obj(std::uint32_t ch, std::uint32_t mask, std::uint32_t stride) {
        this->gp[edi] = this->flags.logic(ch & mask, 4);
        this->gp[edi] = this->flags.product(this->gp[edi], stride);
        this->gp[esi] = this->gp[eax];
        return this->gp[edi];
    }
    std::uint32_t finish_inst_ptr(std::uint32_t coff, std::uint32_t cdata) {
        this->gp[edi] = this->flags.plus(coff, cdata, 4);
        return this->gp[edi];
    }
    std::uint32_t compute_tag_off(std::uint32_t ctag, std::uint32_t mask, std::uint32_t shift) {
        this->gp[ecx] = this->flags.logic(ctag & mask, 4);
        this->gp[ecx] = this->flags.shift(this->gp[ecx], shift, 4);
        return this->gp[ecx];
    }
    std::uint8_t call_bind_attachments(std::uint32_t ch) {
        this->gp[eax] = ch;
        this->call(0x119afbu, 0x119b00u, 0x119880u, bind_attachments);
        return std::uint8_t(this->gp[eax] & 0xffu);
    }
    bool cmp_ok_nonzero(std::uint8_t ok) {
        this->gp[edx] = this->flags.logic(this->gp[edx] ^ this->gp[edx], 4);
        this->flags.minus(ok, std::uint8_t(this->gp[edx] & 0xffu), 1);
        return !this->flags.zf;
    }
    std::uint32_t compute_obj_off(std::uint32_t mask) {
        this->gp[esi] = this->flags.logic(this->gp[esi] & mask, 4);
        this->gp[eax] = this->gp[esi] + this->gp[esi] * 2u;
        return this->gp[eax] * 4u;
    }
    std::uint32_t add_obj_pos_offset(std::uint32_t obj, std::uint32_t off) {
        this->gp[eax] = this->flags.plus(obj, off, 4);
        return this->gp[eax];
    }
    bool cmp_vcnt_gt_zero(std::uint32_t vcnt) {
        this->flags.minus(vcnt, this->gp[edx], 4);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }
    void load_origin_xmms(std::uint32_t oz, std::uint32_t oy, std::uint32_t ox) {
        this->s.xmm[0] = scalar(oz);
        this->s.xmm[1] = scalar(oy);
        this->s.xmm[2] = scalar(ox);
    }
    void init_vert_cursor(std::uint32_t p) { this->gp[esi] = p; }
    std::uint32_t add_vbase_and_x(std::uint32_t vbase, std::uint32_t voff, std::uint32_t vx) {
        this->gp[eax] = this->flags.plus(vbase, voff, 4);
        this->s.xmm[3] = _mm_add_ss(scalar(vx), this->s.xmm[2]);
        return this->gp[eax];
    }
    void add_y(std::uint32_t vy) {
        this->s.xmm[3] = _mm_add_ss(scalar(vy), this->s.xmm[1]);
    }
    std::uint32_t add_z_and_pin_mask(std::uint32_t bitset_base, std::uint32_t vz) {
        this->s.xmm[3] = scalar(vz);
        this->gp[ecx] = this->flags.right(this->gp[edx], 5u, 4, true);
        this->gp[eax] = bitset_base + this->gp[ecx] * 4u;
        this->gp[ecx] = this->flags.logic(this->gp[edx] & 0x1fu, 4);
        this->gp[ebx] = this->flags.shift(1u, std::uint8_t(this->gp[ecx] & 0xffu), 4);
        this->s.xmm[3] = _mm_add_ss(this->s.xmm[3], this->s.xmm[0]);
        return this->gp[eax];
    }
    std::uint32_t clear_pin_bit(std::uint32_t pw) {
        this->gp[ebx] = ~this->gp[ebx];
        this->gp[ecx] = this->flags.logic(pw & this->gp[ebx], 4);
        return this->gp[ecx];
    }
    std::pair<std::uint32_t, bool> advance_vert_loop(std::uint32_t voff, std::uint32_t lim, std::uint32_t def_s, std::uint32_t inst_s) {
        this->gp[edx] = this->flags.increment(this->gp[edx], 4, false);
        this->gp[ebx] = this->flags.plus(voff, def_s, 4);
        this->gp[esi] = this->flags.plus(this->gp[esi], inst_s, 4);
        this->flags.minus(this->gp[edx], lim, 4);
        return {this->gp[ebx], this->flags.sf != this->flags.of};
    }
    void run_relax_passes(std::uint32_t passes) {
        this->gp[esi] = passes;
        do {
            this->push(0x119bd1u, this->gp[ebx]);
            this->call(0x119bd2u, 0x119bd7u, 0x119e70u, relax_cloth);
            this->gp[esi] = this->flags.increment(this->gp[esi], 4, true);
        } while (!this->flags.zf);
    }
    void finish(std::uint32_t bytes, std::uint32_t ret_pop) {
        this->gp[edi] = this->pop(0x119bdeu);
        this->gp[esi] = this->pop(0x119bdfu);
        this->gp[ebp] = this->pop(0x119be0u);
        this->gp[ebx] = this->pop(0x119be1u);
        this->gp[esp] = this->flags.plus(this->gp[esp], bytes, 4);
        this->ret(0x119be5u, ret_pop);
        this->publish(0x119be5u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == tag_instances_read) this->gp[edx] = value;
        else if (a == arg_cloth_handle_read || a == local_voff_reload_read || a == arg_cloth_handle_reload_read)
            this->gp[ebx] = value;
        else if (a == cloth_table_read || a == object_ptr_read || a == obj_pos_z_read ||
                 a == def_verts_ptr_read || a == vertex_count_loop_read)
            this->gp[eax] = value;
        else if (a == cloth_tag_read || a == object_table_read || a == object_data_read ||
                 a == obj_pos_x_read || a == obj_pos_y_read || a == local_voff_read || a == pinned_word_read)
            this->gp[ecx] = value;
        else if (a == cloth_def_read)
            this->gp[ebp] = value;
        else if (a == local_ok_reload_read)
            this->gp[eax] = (this->gp[eax] & ~0xffu) | (value & 0xffu);
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::cloth_instance_init::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class BindAttachments, class RelaxCloth>
bool bridge(State &s, Reference reference, BindAttachments bind_attachments, RelaxCloth relax_cloth) {
    return run_owner(s, 0x119ac0u, 0x119be5u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, BindAttachments, RelaxCloth>(v, c, t, bind_attachments, relax_cloth); });
}
} // namespace halo2::native_cloth_instance_init_detail
