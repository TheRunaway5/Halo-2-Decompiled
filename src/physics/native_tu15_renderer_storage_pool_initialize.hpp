#pragma once
// Boundary adapter for renderer storage pool initializer, 1360F0
// (native_tu15_renderer_storage_pool_initialize_systems.hpp).
// ABI: ECX = backing_buffer, EAX = limits_in_ptr, EBX = pool_ptr -> RET 0.
// HALO2_REFERENCE_RENDERER_STORAGE_POOL_INITIALIZE=1 restores the translated body.
// HALO2_VERIFY_RENDERER_STORAGE_POOL_INITIALIZE=1 records the native run and replays
// the unmodified translated body against it.
#include "physics/native_tu15_renderer_storage_pool_initialize_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cstddef>
#include <cstdint>

namespace halo2::native_renderer_storage_pool_initialize_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_renderer_storage_pool_initialize;
using Access = logic::renderer_storage_pool_initialize::Access;
using Outcome = logic::renderer_storage_pool_initialize::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_RENDERER_STORAGE_POOL_INITIALIZE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_RENDERER_STORAGE_POOL_INITIALIZE"); return v; }
enum Branch : unsigned {
    no_opt_no_tail,
    no_opt_with_tail,
    opt_null_alloc,
    opt_allocated,
    inline_null_alloc,
    branch_count,
};
static_assert(unsigned(Outcome::inline_null_alloc) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Renderer storage pool initialize"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1360f1u, // backing_buffer_write
    0x1360f3u, // limits_d0_read
    0x1360fcu, // limits_d0_write
    0x1360feu, // limits_d1_read
    0x136102u, // limits_d1_write
    0x136105u, // limits_d2_read
    0x13610bu, // limits_d2_write
    0x13611cu, // a_limit_read
    0x136130u, // a_hashes_a_write
    0x136137u, // a_local_word_bytes_write
    0x136141u, // a_indices_a_write
    0x136144u, // a_capacity_write
    0x13614bu, // a_local_word_bytes_read
    0x136150u, // a_hashes_b_write
    0x13615bu, // a_indices_b_write
    0x136164u, // pool_table_a_write
    0x136175u, // b_limit_read
    0x136189u, // b_hashes_a_write
    0x136190u, // b_local_word_bytes_write
    0x13619au, // b_indices_a_write
    0x13619du, // b_capacity_write
    0x1361a4u, // b_local_word_bytes_read
    0x1361a9u, // b_hashes_b_write
    0x1361b4u, // b_indices_b_write
    0x1361bdu, // pool_table_b_write
    0x1361ceu, // c_limit_read
    0x1361e2u, // c_hashes_a_write
    0x1361e9u, // c_local_word_bytes_write
    0x1361f3u, // c_indices_a_write
    0x1361f6u, // c_capacity_write
    0x1361fdu, // c_hashes_b_write
    0x136200u, // c_local_word_bytes_read
    0x13620du, // c_indices_b_write
    0x136216u, // opt_limit_test_read
    0x13621du, // pool_table_c_write
    0x136220u, // pool_table_opt_zero_write
    0x136233u, // opt_limit_alloc_read
    0x136245u, // pool_table_opt_write
    0x136248u, // tail_limit_read
    0x136251u, // count_a_zero_write
    0x136258u, // count_b_zero_write
    0x13625fu, // tail_ptr_zero_write
    0x13627du, // tail_ptr_write
};

template<class State, class Route, class InitBucket> struct Adapter : Port<State> {
    Route &route;
    InitBucket &init_bucket;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r, InitBucket &ib)
        : Port<State>(s, c, t, {}), route(r), init_bucket(ib) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t pool_ptr() const { return this->gp[ebx]; }
    std::uint32_t limits_in_ptr() const { return this->gp[eax]; }
    std::uint32_t esp_off(std::uint32_t d) const { return this->gp[esp] + d; }

    std::uint32_t push_ecx_and_get_backing() {
        this->push(0x1360f0u, this->gp[ecx]);
        return this->gp[ecx];
    }

    std::uint32_t push_ebp_and_limits_dst(std::uint32_t pool) {
        this->push(0x1360f5u, this->gp[ebp]);
        this->gp[edx] = pool + std::uint32_t(offsetof(logic::RendererStoragePool, limit_0));
        return this->gp[edx];
    }

    void push_esi() { this->push(0x136101u, this->gp[esi]); }

    void push_edi_and_alloc_size() {
        this->push(0x136108u, this->gp[edi]);
        this->push(0x136109u, logic::bucket_table_bytes);
    }

    std::uint32_t alloc_struct_a(std::uint32_t target) {
        this->call_routed(route, 0x13610eu, 0x137483u, target);
        this->gp[esi] = this->gp[eax];
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::cdecl_one_arg_bytes, 4);
        return this->gp[esi];
    }

    bool is_nonzero_esi(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }

    std::uint32_t setup_inline_a(std::uint16_t raw) {
        this->gp[edi] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(raw)));
        this->gp[ebp] = this->gp[edi] * 4u;
        this->push(0x13612au, this->gp[ebp]);
        return this->gp[edi];
    }

    std::uint32_t call_a_hashes_a(std::uint32_t target) {
        this->call_routed(route, 0x13612bu, 0x1374a0u, target);
        return this->gp[eax];
    }

    std::uint32_t push_a_word_bytes() {
        this->gp[eax] = this->gp[edi] + this->gp[edi];
        this->push(0x136136u, this->gp[eax]);
        return this->gp[eax];
    }

    std::uint32_t call_a_indices_a(std::uint32_t target) {
        this->call_routed(route, 0x13613bu, 0x1374b0u, target);
        return this->gp[eax];
    }

    void push_a_dword_bytes() { this->push(0x136140u, this->gp[ebp]); }

    std::uint32_t call_a_hashes_b(std::uint32_t target) {
        this->call_routed(route, 0x136146u, 0x1374bbu, target);
        return this->gp[eax];
    }

    void push_a_wb2(std::uint32_t wb2) { this->push(0x13614fu, wb2); }

    std::uint32_t call_a_indices_b(std::uint32_t target) {
        this->call_routed(route, 0x136153u, 0x1374c8u, target);
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::cdecl_four_args_bytes, 4);
        return this->gp[eax];
    }

    std::uint32_t zero_esi() {
        this->gp[esi] = this->flags.logic(this->gp[esi] ^ this->gp[esi], 4);
        return this->gp[esi];
    }

    void push_b_struct_size() { this->push(0x136162u, logic::bucket_table_bytes); }

    std::uint32_t alloc_struct_b(std::uint32_t target) {
        this->call_routed(route, 0x136167u, 0x1374dcu, target);
        this->gp[esi] = this->gp[eax];
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::cdecl_one_arg_bytes, 4);
        return this->gp[esi];
    }

    std::uint32_t setup_inline_b(std::uint16_t raw) {
        this->gp[edi] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(raw)));
        this->gp[ebp] = this->gp[edi] * 4u;
        this->push(0x136183u, this->gp[ebp]);
        return this->gp[edi];
    }

    std::uint32_t call_b_hashes_a(std::uint32_t target) {
        this->call_routed(route, 0x136184u, 0x1374f9u, target);
        return this->gp[eax];
    }

    std::uint32_t push_b_word_bytes() {
        this->gp[eax] = this->gp[edi] + this->gp[edi];
        this->push(0x13618fu, this->gp[eax]);
        return this->gp[eax];
    }

    std::uint32_t call_b_indices_a(std::uint32_t target) {
        this->call_routed(route, 0x136194u, 0x137509u, target);
        return this->gp[eax];
    }

    void push_b_dword_bytes() { this->push(0x136199u, this->gp[ebp]); }

    std::uint32_t call_b_hashes_b(std::uint32_t target) {
        this->call_routed(route, 0x13619fu, 0x137514u, target);
        return this->gp[eax];
    }

    void push_b_wb2(std::uint32_t wb2) { this->push(0x1361a8u, wb2); }

    std::uint32_t call_b_indices_b(std::uint32_t target) {
        this->call_routed(route, 0x1361acu, 0x137521u, target);
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::cdecl_four_args_bytes, 4);
        return this->gp[eax];
    }

    void push_c_struct_size() { this->push(0x1361bbu, logic::bucket_table_bytes); }

    std::uint32_t alloc_struct_c(std::uint32_t target) {
        this->call_routed(route, 0x1361c0u, 0x137535u, target);
        this->gp[esi] = this->gp[eax];
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::cdecl_one_arg_bytes, 4);
        return this->gp[esi];
    }

    std::uint32_t setup_inline_c(std::uint16_t raw) {
        this->gp[edi] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(raw)));
        this->gp[ebp] = this->gp[edi] * 4u;
        this->push(0x1361dcu, this->gp[ebp]);
        return this->gp[edi];
    }

    std::uint32_t call_c_hashes_a(std::uint32_t target) {
        this->call_routed(route, 0x1361ddu, 0x137552u, target);
        return this->gp[eax];
    }

    std::uint32_t push_c_word_bytes() {
        this->gp[eax] = this->gp[edi] + this->gp[edi];
        this->push(0x1361e8u, this->gp[eax]);
        return this->gp[eax];
    }

    std::uint32_t call_c_indices_a(std::uint32_t target) {
        this->call_routed(route, 0x1361edu, 0x137562u, target);
        return this->gp[eax];
    }

    void push_c_dword_bytes() { this->push(0x1361f2u, this->gp[ebp]); }

    std::uint32_t call_c_hashes_b(std::uint32_t target) {
        this->call_routed(route, 0x1361f8u, 0x13756du, target);
        return this->gp[eax];
    }

    void push_c_wb2(std::uint32_t wb2) { this->push(0x136204u, wb2); }

    std::uint32_t call_c_indices_b(std::uint32_t target) {
        this->call_routed(route, 0x136205u, 0x13757au, target);
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::cdecl_four_args_bytes, 4);
        return this->gp[eax];
    }

    void zero_ebp() {
        this->gp[ebp] = this->flags.logic(this->gp[ebp] ^ this->gp[ebp], 4);
    }

    bool is_nonzero_u16_vs_ebp(std::uint16_t v) {
        this->flags.minus(v, this->gp[ebp] & 0xffffu, 2);
        return !this->flags.zf;
    }

    std::uint32_t alloc_struct_opt(std::uint32_t target) {
        this->push(0x136225u, logic::bucket_table_bytes);
        this->call_routed(route, 0x136227u, 0x13759cu, target);
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::cdecl_one_arg_bytes, 4);
        return this->gp[eax];
    }

    bool is_nonzero_u32_vs_ebp(std::uint32_t v) {
        this->flags.minus(v, this->gp[ebp], 4);
        return !this->flags.zf;
    }

    std::uint32_t init_opt_table(std::uint16_t raw, std::uint32_t tbl) {
        this->gp[edi] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(raw)));
        this->gp[esi] = tbl;
        this->call(0x13623cu, 0x1375b1u, 0x165740u, init_bucket);
        return this->gp[eax];
    }

    std::uint32_t zero_eax() {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        return this->gp[eax];
    }

    void pop_edi_esi() {
        this->gp[edi] = this->pop(0x13624fu);
        this->gp[esi] = this->pop(0x136250u);
    }

    bool check_tail_limit_and_pop_ebp(std::uint16_t lim) {
        this->flags.minus(lim, this->gp[ebp] & 0xffffu, 2);
        this->gp[ebp] = this->pop(0x136268u);
        return !this->flags.zf;
    }

    std::uint32_t alloc_tail_entries(std::uint16_t lim, std::uint32_t target) {
        this->gp[ecx] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(lim)));
        this->gp[ecx] = this->flags.product(this->gp[ecx], logic::tail_entry_stride);
        this->push(0x136274u, this->gp[ecx]);
        this->call_routed(route, 0x136275u, 0x1375eau, target);
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::cdecl_one_arg_bytes, 4);
        return this->gp[eax];
    }

    void finish() {
        this->gp[ecx] = this->pop(0x136283u);
        this->ret(0x136284u, 0u);
        this->publish(0x136284u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == limits_d0_read || a == limits_d1_read || a == a_local_word_bytes_read) this->gp[ecx] = value;
        else if (a == limits_d2_read || a == c_local_word_bytes_read) this->gp[eax] = value;
        else if (a == b_local_word_bytes_read) this->gp[edx] = value;
        else if (a == tail_limit_read) this->gp[eax] = (this->gp[eax] & ~0xffffu) | (value & 0xffffu);
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::renderer_storage_pool_initialize::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route, class InitBucket>
bool bridge(State &s, Reference reference, Route route, InitBucket init_bucket) {
    return run_owner(s, 0x1360f0u, 0x136284u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route, InitBucket>(v, c, t, route, init_bucket);
        });
}
} // namespace halo2::native_renderer_storage_pool_initialize_detail
