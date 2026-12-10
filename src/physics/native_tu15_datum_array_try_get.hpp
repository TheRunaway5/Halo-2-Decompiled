#pragma once
// Boundary adapter for datum array checked lookup, 16D560
// (native_tu15_datum_array_try_get_systems.hpp).
// ABI: EAX = datum_handle, ESI = datum_array_ptr -> EAX = entry_ptr or 0 (RET 0).
// HALO2_REFERENCE_DATUM_ARRAY_TRY_GET=1 restores the translated body.
// HALO2_VERIFY_DATUM_ARRAY_TRY_GET=1 records the native run and replays
// the unmodified translated body against it.
#include "physics/native_tu15_datum_array_try_get_systems.hpp"
#include "physics/native_tu15_pool_startup_port.hpp"
#include <bit>
#include <cstddef>
#include <cstdint>

namespace halo2::native_datum_array_try_get_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_datum_array_try_get;
using Access = logic::datum_array_try_get::Access;
using Outcome = logic::datum_array_try_get::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_DATUM_ARRAY_TRY_GET"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_DATUM_ARRAY_TRY_GET"); return v; }
enum Branch : unsigned {
    invalid_datum,
    index_out_of_range,
    slot_free,
    salt_mismatch,
    found,
    branch_count,
};
static_assert(unsigned(Outcome::found) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Datum array try get"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x16d56au, // first_unallocated_read
    0x16d579u, // element_stride_read
    0x16d57fu, // data_ptr_read
    0x16d582u, // entry_salt_read
};

template<class State> struct Adapter : halo2::native_pool_startup_detail::PoolStartupPort<State, 0x13e0u> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : halo2::native_pool_startup_detail::PoolStartupPort<State, 0x13e0u>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t array_ptr() const { return this->gp[esi]; }

    std::uint32_t prologue_and_get_handle() {
        this->push(0x16d560u, this->gp[edi]);
        this->gp[edi] = this->gp[eax];
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        return this->gp[edi];
    }

    bool is_invalid_handle(std::uint32_t handle) {
        this->flags.minus(handle, logic::invalid_datum, 4);
        return this->flags.zf;
    }

    std::uint32_t mask_index(std::uint32_t handle) {
        this->gp[edx] = this->flags.logic(handle & logic::datum_index_mask, 4);
        return this->gp[edx];
    }

    bool is_index_in_bounds(std::uint32_t idx, std::uint32_t limit) {
        this->flags.minus(idx, limit, 4);
        return this->flags.sf != this->flags.of;
    }

    std::uint32_t mul_stride_idx(std::uint32_t stride, std::uint32_t idx) {
        this->gp[ecx] = this->flags.product(stride, idx);
        return this->gp[ecx];
    }

    std::uint32_t add_data_ptr(std::uint32_t off, std::uint32_t data) {
        this->gp[ecx] = this->flags.plus(off, data, 4);
        return this->gp[ecx];
    }

    bool is_zero_salt(std::uint16_t salt) {
        this->flags.logic(std::uint32_t(salt) & std::uint32_t(salt), 2);
        return this->flags.zf;
    }

    bool salt_matches(std::uint16_t salt, std::uint32_t handle) {
        this->gp[edx] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(salt)));
        this->gp[edi] = this->flags.right(handle, logic::datum_salt_shift, 4, true);
        this->flags.minus(this->gp[edx], this->gp[edi], 4);
        return this->flags.zf;
    }

    void set_result_entry(std::uint32_t entry) { this->gp[eax] = entry; }

    void finish() {
        this->gp[edi] = this->pop(0x16d596u);
        this->ret(0x16d597u, 0u);
        this->publish(0x16d597u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == first_unallocated_read || a == element_stride_read) this->gp[ecx] = value;
        else if (a == entry_salt_read) this->gp[edx] = (this->gp[edx] & ~0xffffu) | (value & 0xffffu);
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::datum_array_try_get::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x16e940u, 0x16e977u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_datum_array_try_get_detail
