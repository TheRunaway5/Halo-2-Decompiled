#pragma once
// Boundary adapter for BSP wind sample vector lookup, 83050
// (native_tu15_bsp_wind_sample_lookup_systems.hpp).
// ABI: EAX = out_vec3_ptr, stack [esp+4] = int16 index -> void (RET 4).
// HALO2_REFERENCE_BSP_WIND_SAMPLE_LOOKUP=1 restores the translated body.
// HALO2_VERIFY_BSP_WIND_SAMPLE_LOOKUP=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/vehicles/native_tu15_bsp_wind_sample_lookup_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>

namespace halo2::native_bsp_wind_sample_lookup_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_bsp_wind_sample_lookup;
using Access = logic::bsp_wind_sample_lookup::Access;
using Outcome = logic::bsp_wind_sample_lookup::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_BSP_WIND_SAMPLE_LOOKUP"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_BSP_WIND_SAMPLE_LOOKUP"); return v; }
enum Branch : unsigned { no_bsp_tag, negative_index, index_oob, resolved_vec3, branch_count };
static_assert(unsigned(Outcome::resolved_vec3) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"BSP wind sample lookup"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x83050u, // bsp_globals_ptr_read
    0x83056u, // wind_tag_datum_read
    0x83060u, // arg_index_read
    0x83067u, // default_vec3_ptr_read
    0x8306du, // default_x_read
    0x8306fu, // default_y_read
    0x83072u, // default_z_read
    0x8307eu, // tag_table_ptr_read
    0x8308au, // tag_data_ptr_read
    0x8308eu, // block_holder_ptr_read
    0x83096u, // block_count_read
    0x8309eu, // block_elements_ptr_read
    0x830a6u, // sample_x_read
    0x830a8u, // sample_y_read
    0x830abu, // sample_z_read
    0x830b1u, // out_x_write
    0x830b3u, // out_y_write
    0x830b6u, // out_z_write
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::out_z_write) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }

    bool check_tag_invalid(std::uint32_t tag_datum) {
        this->flags.minus(tag_datum, logic::invalid_datum, 4);
        return this->flags.zf;
    }

    void push_ebp() { this->push(0x8305fu, this->gp[ebp]); }

    void push_esi_edi() {
        this->push(0x83065u, this->gp[esi]);
        this->push(0x83066u, this->gp[edi]);
    }

    std::uint32_t mask_tag_index(std::uint32_t tag_datum) {
        this->gp[ecx] = this->flags.logic(tag_datum & logic::handle_index_mask, 4);
        return this->gp[ecx];
    }

    void push_ebx() { this->push(0x8307du, this->gp[ebx]); }

    std::uint32_t shift_tag_index(std::uint32_t idx) {
        this->gp[ecx] = this->flags.shift(idx, 4u, 4);
        return this->gp[ecx];
    }

    bool test_index_negative(std::uint16_t raw_idx) {
        this->flags.logic(raw_idx & raw_idx, 2);
        return this->flags.sf != this->flags.of;
    }

    std::uint32_t sext_index_to_ecx(std::uint16_t raw_idx) {
        this->gp[ecx] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(raw_idx)));
        return this->gp[ecx];
    }

    bool is_index_in_bounds(std::uint32_t idx32, std::uint32_t count) {
        this->flags.minus(idx32, count, 4);
        return this->flags.sf != this->flags.of;
    }

    std::uint32_t index_times_3(std::uint32_t idx32) {
        this->gp[edx] = idx32 + idx32 * 2u;
        return this->gp[edx];
    }

    std::uint32_t compute_elem_ptr(std::uint32_t elems, std::uint32_t idx_x3) {
        const std::uint32_t ptr = elems + idx_x3 * 4u;
        this->gp[edx] = ptr;
        this->gp[ecx] = ptr;
        return ptr;
    }

    void pop_ebx() { this->gp[ebx] = this->pop(0x830aeu); }

    std::uint32_t set_out_ptr() {
        this->gp[ecx] = this->gp[eax];
        return this->gp[ecx];
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == bsp_globals_ptr_read || a == wind_tag_datum_read || a == tag_data_ptr_read || a == block_elements_ptr_read)
            this->gp[ecx] = value;
        else if (a == arg_index_read)
            this->gp[ebp] = (this->gp[ebp] & 0xffff0000u) | (value & 0xffffu);
        else if (a == default_vec3_ptr_read || a == default_z_read || a == sample_z_read)
            this->gp[edi] = value;
        else if (a == default_x_read || a == sample_x_read)
            this->gp[edx] = value;
        else if (a == default_y_read || a == sample_y_read)
            this->gp[esi] = value;
        else if (a == tag_table_ptr_read || a == block_holder_ptr_read)
            this->gp[ebx] = value;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void finish() {
        this->gp[edi] = this->pop(0x830b9u);
        this->gp[esi] = this->pop(0x830bau);
        this->gp[ebp] = this->pop(0x830bbu);
        this->ret(0x830bcu, logic::ret_pop_bytes);
        this->publish(0x830bcu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::bsp_wind_sample_lookup::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x83050u, 0x830bcu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_bsp_wind_sample_lookup_detail
