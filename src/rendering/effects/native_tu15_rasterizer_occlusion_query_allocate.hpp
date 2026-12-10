#pragma once
// Boundary adapter for rasterizer occlusion query slot allocator, 20990
// (native_tu15_rasterizer_occlusion_query_allocate_systems.hpp).
// ABI: EAX = key_ptr, [ESP+4] = payload_ptr, [ESP+8] = payload_bytes -> EAX = slot or -1 (RET 8).
// HALO2_REFERENCE_RASTERIZER_OCCLUSION_QUERY_ALLOCATE=1 restores the translated body.
// HALO2_VERIFY_RASTERIZER_OCCLUSION_QUERY_ALLOCATE=1 records the native run and replays
// the unmodified translated body against it.
#include "rendering/effects/native_tu15_rasterizer_occlusion_query_allocate_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstddef>

namespace halo2::native_rasterizer_occlusion_query_allocate_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_rasterizer_occlusion_query_allocate;
using Access = logic::rasterizer_occlusion_query_allocate::Access;
using Outcome = logic::rasterizer_occlusion_query_allocate::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_RASTERIZER_OCCLUSION_QUERY_ALLOCATE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_RASTERIZER_OCCLUSION_QUERY_ALLOCATE"); return v; }
enum Branch : unsigned {
    disabled,
    no_active_view,
    renderer_skip,
    renderer_mode_nonzero,
    table_full,
    reused_existing_slot,
    allocated_new_slot_no_payload,
    allocated_new_slot_with_payload,
    branch_count,
};
static_assert(unsigned(Outcome::allocated_new_slot_with_payload) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Rasterizer occlusion query allocate"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x20990u, // occlusion_enabled_read
    0x209a4u, // occlusion_view_read
    0x209b0u, // renderer_skip_flag_read
    0x209beu, // renderer_mode_read
    0x209cfu, // occlusion_count_read
    0x209e5u, // scan_slot_flags_read
    0x209eau, // scan_slot_key_read
    0x209f0u, // key_b0_read
    0x209fbu, // key_f1_read
    0x20a08u, // key_f2_read
    0x20a18u, // key_f3_read
    0x20a1du, // key_f4_read
    0x20a40u, // free_slot_flags_read
    0x20a62u, // alloc_key_b0_read
    0x20a64u, // alloc_slot_key_read
    0x20a75u, // alloc_slot_key_w0
    0x20a77u, // alloc_key_f1_read
    0x20a85u, // alloc_slot_key_w1
    0x20a87u, // alloc_key_f2_read
    0x20a94u, // alloc_slot_key_w2
    0x20a96u, // alloc_key_f3_read
    0x20aa5u, // alloc_slot_key_w3
    0x20aa7u, // alloc_key_f4_read
    0x20ab7u, // alloc_slot_key_w4
    0x20ab9u, // alloc_count_read
    0x20ac6u, // alloc_count_write
    0x20ad5u, // commit_flags_read
    0x20addu, // arg_payload_size_read
    0x20af4u, // commit_flags_write
    0x20af9u, // arg_payload_ptr_read
    0x20b05u, // copy_dword_read
    0x20b05u, // copy_dword_write
    0x20b0cu, // copy_byte_read
    0x20b0cu, // copy_byte_write
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::copy_byte_write) + 1u);

template<class State, class InitSlot> struct Adapter : Port<State> {
    InitSlot init_slot;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, InitSlot is)
        : Port<State>(s, c, t, {}), init_slot(is) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }
    std::uint32_t esi_reg() const { return this->gp[esi]; }
    std::uint32_t edi_reg() const { return this->gp[edi]; }

    std::uint32_t push_edi_init_not_found() {
        this->push(0x20996u, this->gp[edi]);
        this->gp[edi] = this->gp[eax];
        this->gp[eax] = this->flags.logic(this->gp[eax] | logic::invalid_slot, 4);
        return this->gp[edi];
    }

    bool is_nonzero_byte(std::uint8_t v) {
        this->flags.logic(v & v, 1);
        return !this->flags.zf;
    }

    bool is_nonzero_dword(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }

    bool is_invalid(std::uint32_t v) {
        this->flags.minus(v, this->gp[eax], 4);
        return this->flags.zf;
    }

    void finish_early() {
        this->gp[edi] = this->pop(0x20b13u);
        this->ret(0x20b14u, logic::ret_pop_bytes);
        this->publish(0x20b14u);
    }

    void push_saved_regs() {
        this->push(0x209ccu, this->gp[ebx]);
        this->push(0x209cdu, this->gp[ebp]);
        this->push(0x209ceu, this->gp[esi]);
    }

    bool init_scan(std::uint32_t count) {
        this->gp[ebp] = this->flags.logic(this->gp[ebp] ^ this->gp[ebp], 4);
        this->flags.logic(count & count, 4);
        this->gp[ebx] = 1u;
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }

    void set_scan_ptr(std::uint32_t p) { this->gp[ecx] = p; }

    bool test_slot_active_bit(std::uint8_t fbyte) {
        this->flags.logic(fbyte & (this->gp[ebx] & 0xffu), 1);
        return !this->flags.zf;
    }

    bool match_b0(std::uint32_t pk, std::uint8_t k0) {
        this->gp[edx] = this->flags.logic(pk & this->gp[ebx], 4);
        this->flags.minus(k0, this->gp[edx] & 0xffu, 1);
        return this->flags.zf;
    }

    bool match_f1(std::uint32_t pk, std::uint32_t k1) {
        std::uint32_t d = this->flags.right(pk, 1u, 4, false);
        this->gp[edx] = this->flags.logic(d & 0x3u, 4);
        this->flags.minus(k1, this->gp[edx], 4);
        return this->flags.zf;
    }

    bool match_f2(std::uint32_t pk, std::uint32_t k2) {
        std::uint32_t d = this->flags.right(pk, 3u, 4, false);
        this->gp[edx] = this->flags.logic(d & 0x7u, 4);
        this->flags.minus(k2, this->gp[edx], 4);
        return this->flags.zf;
    }

    bool match_f3(std::uint32_t pk, std::uint32_t k3) {
        std::uint32_t d = this->flags.right(pk, 6u, 4, false);
        this->gp[edx] = this->flags.logic(d & 0xfffu, 4);
        this->flags.minus(k3, this->gp[edx], 4);
        return this->flags.zf;
    }

    bool match_f4(std::uint32_t pk, std::uint32_t k4) {
        std::uint32_t a = this->flags.right(pk, 0x12u, 4, false);
        this->gp[eax] = this->flags.logic(a & 0x3fu, 4);
        this->flags.minus(k4, this->gp[eax], 4);
        return this->flags.zf;
    }

    bool advance_scan(std::uint32_t &slot_idx, std::uint32_t &slot_ptr, std::uint32_t count) {
        slot_idx = this->flags.increment(slot_idx, 4, false);
        this->gp[ebp] = slot_idx;
        slot_ptr = this->flags.plus(slot_ptr, logic::slot_stride, 4);
        this->gp[ecx] = slot_ptr;
        this->flags.minus(slot_idx, count, 4);
        return this->flags.sf != this->flags.of;
    }

    void init_free_scan(std::uint32_t base) {
        this->gp[ebp] = this->flags.logic(this->gp[ebp] ^ this->gp[ebp], 4);
        this->gp[esi] = base;
    }

    bool advance_free_scan(std::uint32_t &slot_idx, std::uint32_t &slot_ptr) {
        slot_ptr = this->flags.plus(slot_ptr, logic::slot_stride, 4);
        this->gp[esi] = slot_ptr;
        slot_idx = this->flags.increment(slot_idx, 4, false);
        this->gp[ebp] = slot_idx;
        this->flags.minus(slot_ptr, logic::occlusion_slots_end, 4);
        return this->flags.sf != this->flags.of;
    }

    void finish_table_full() {
        this->gp[esi] = this->pop(0x20a51u);
        this->gp[ebp] = this->pop(0x20a52u);
        this->gp[ebx] = this->pop(0x20a53u);
        this->gp[eax] = this->flags.logic(this->gp[eax] | logic::invalid_slot, 4);
        this->gp[edi] = this->pop(0x20a57u);
        this->ret(0x20a58u, logic::ret_pop_bytes);
        this->publish(0x20a58u);
    }

    void call_init_slot(std::uint32_t slot_idx) {
        this->gp[eax] = slot_idx;
        this->call(0x20a5du, 0x20a62u, 0x20e30u, init_slot);
    }

    std::uint32_t pack_b0(std::uint32_t pk, std::uint8_t k0) {
        std::uint32_t a = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->flags.logic(k0 & k0, 1);
        a = (a & ~0xffu) | (this->flags.zf ? 0u : 1u);
        a = this->flags.logic(a ^ pk, 4);
        a = this->flags.logic(a & this->gp[ebx], 4);
        this->gp[eax] = a;
        this->gp[ebx] = this->flags.logic(pk ^ a, 4);
        return this->gp[ebx];
    }

    std::uint32_t pack_f1(std::uint32_t pk, std::uint32_t k1) {
        std::uint32_t a = this->flags.shift(k1, 1u, 4);
        this->gp[ecx] = pk;
        a = this->flags.logic(a ^ pk, 4);
        a = this->flags.logic(a & 0x6u, 4);
        this->gp[eax] = this->flags.logic(a ^ pk, 4);
        return this->gp[eax];
    }

    std::uint32_t pack_f2(std::uint32_t pk, std::uint32_t k2) {
        std::uint32_t c = this->flags.shift(k2, 3u, 4);
        c = this->flags.logic(c ^ pk, 4);
        c = this->flags.logic(c & 0x38u, 4);
        this->gp[ecx] = this->flags.logic(c ^ pk, 4);
        return this->gp[ecx];
    }

    std::uint32_t pack_f3(std::uint32_t pk, std::uint32_t k3) {
        std::uint32_t a = this->flags.shift(k3, 6u, 4);
        a = this->flags.logic(a ^ pk, 4);
        a = this->flags.logic(a & 0x3ffc0u, 4);
        this->gp[eax] = this->flags.logic(a ^ pk, 4);
        return this->gp[eax];
    }

    std::uint32_t pack_f4(std::uint32_t pk, std::uint32_t k4) {
        std::uint32_t c = this->flags.shift(k4, 0x12u, 4);
        c = this->flags.logic(c ^ pk, 4);
        c = this->flags.logic(c & 0xfc0000u, 4);
        this->gp[ecx] = this->flags.logic(c ^ pk, 4);
        return this->gp[ecx];
    }

    bool should_grow_count(std::uint32_t slot_idx, std::uint32_t cur_cnt) {
        this->gp[eax] = slot_idx + 1u;
        this->flags.minus(this->gp[eax], cur_cnt, 4);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }

    std::uint32_t compute_commit_ptr(std::uint32_t slot_idx) {
        std::uint32_t a = this->flags.shift(slot_idx, logic::slot_shift, 4);
        this->gp[eax] = this->flags.plus(a, logic::occlusion_slots_base, 4);
        return this->gp[eax];
    }

    bool needs_payload_commit(std::uint32_t cflags) {
        this->flags.logic((cflags & 0xffu) & 2u, 1);
        return this->flags.zf;
    }

    std::uint32_t pack_payload_flags(std::uint32_t cflags, std::uint32_t payload_bytes) {
        std::uint32_t s = payload_bytes * 4u;
        s = this->flags.logic(s ^ cflags, 4);
        s = this->flags.logic(s & 0x7cu, 4);
        s = this->flags.logic(s ^ cflags, 4);
        s = this->flags.logic(s | 3u, 4);
        this->gp[esi] = s;
        this->flags.logic(payload_bytes & payload_bytes, 4);
        return s;
    }

    bool has_positive_payload() const {
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }

    std::uint32_t prepare_payload_dwords(std::uint32_t src_ptr, std::uint32_t payload_bytes, std::uint32_t commit_ptr) {
        this->gp[esi] = src_ptr;
        this->gp[ecx] = this->flags.right(payload_bytes, 2u, 4, false);
        this->gp[edi] = commit_ptr + offsetof(logic::OcclusionSlot, payload);
        return this->gp[ecx];
    }

    void step_dword() {
        const std::uint32_t delta = (this->s.other_flags & 1024u) ? 0xfffffffcu : 4u;
        this->gp[esi] += delta;
        this->gp[edi] += delta;
        --this->gp[ecx];
    }

    std::uint32_t prepare_payload_bytes(std::uint32_t payload_bytes) {
        this->gp[ecx] = this->flags.logic(payload_bytes & 3u, 4);
        return this->gp[ecx];
    }

    void step_byte() {
        const std::uint32_t delta = (this->s.other_flags & 1024u) ? 0xffffffffu : 1u;
        this->gp[esi] += delta;
        this->gp[edi] += delta;
        --this->gp[ecx];
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == occlusion_enabled_read || a == renderer_skip_flag_read || a == alloc_key_b0_read)
            this->gp[ecx] = (this->gp[ecx] & ~0xffu) | (value & 0xffu);
        else if (a == renderer_mode_read || a == alloc_key_f2_read || a == alloc_key_f4_read
            || a == alloc_count_read || a == commit_flags_read)
            this->gp[ecx] = value;
        else if (a == occlusion_count_read || a == arg_payload_ptr_read) this->gp[esi] = value;
        else if (a == scan_slot_key_read || a == alloc_key_f1_read || a == alloc_key_f3_read) this->gp[eax] = value;
        else if (a == key_f4_read || a == alloc_slot_key_read || a == arg_payload_size_read) this->gp[edx] = value;
    }

    void finish_ok(std::uint32_t slot_idx) {
        this->gp[esi] = this->pop(0x20b0eu);
        this->gp[eax] = slot_idx;
        this->gp[ebp] = this->pop(0x20b11u);
        this->gp[ebx] = this->pop(0x20b12u);
        this->gp[edi] = this->pop(0x20b13u);
        this->ret(0x20b14u, logic::ret_pop_bytes);
        this->publish(0x20b14u);
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::rasterizer_occlusion_query_allocate::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class InitSlot>
bool bridge(State &s, Reference reference, InitSlot init_slot) {
    return run_owner(s, 0x20990u, 0x20b14u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, InitSlot>(v, c, t, init_slot);
        });
}
} // namespace halo2::native_rasterizer_occlusion_query_allocate_detail
