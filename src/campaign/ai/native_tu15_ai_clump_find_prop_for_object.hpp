#pragma once
// Boundary adapter for AI clump prop lookup for object, 274E30
// (native_tu15_ai_clump_find_prop_for_object_systems.hpp).
// ABI: EAX = prop_handle (EAX = clump_handle, EDI = object_handle) -> RET 0.
// HALO2_REFERENCE_AI_CLUMP_FIND_PROP_FOR_OBJECT=1 restores the translated body.
// HALO2_VERIFY_AI_CLUMP_FIND_PROP_FOR_OBJECT=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/ai/native_tu15_ai_clump_find_prop_for_object_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cstddef>
#include <cstdint>

namespace halo2::native_ai_clump_find_prop_for_object_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ai_clump_find_prop_for_object;
using Access = logic::ai_clump_find_prop_for_object::Access;
using Outcome = logic::ai_clump_find_prop_for_object::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_AI_CLUMP_FIND_PROP_FOR_OBJECT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_AI_CLUMP_FIND_PROP_FOR_OBJECT"); return v; }
enum Branch : unsigned { not_found, matched_direct_object, matched_secondary_id, branch_count };
static_assert(unsigned(Outcome::matched_secondary_id) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"AI clump find prop for object"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x274e40u, // objects_table_read
    0x274e46u, // objects_data_read
    0x274e49u, // object_ptr_read
    0x274e4du, // object_type_read
    0x274e5du, // object_blocker_read
    0x274e67u, // object_sec_offset_read
    0x274e72u, // object_sec_id_read
    0x274e7du, // props_table_read
    0x274e86u, // clumps_table_read
    0x274e8cu, // clumps_data_read
    0x274e92u, // clump_first_prop_read
    0x274e9bu, // props_data_read
    0x274eaeu, // prop_object_handle_read
    0x274eb3u, // prop_next_handle_read
    0x274eb8u, // prop_sec_flag_read
    0x274ec3u, // prop_sec_id_read
};

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    std::uint32_t prologue_and_object_slot_offset(std::uint32_t mask) {
        this->push(0x274e30u, this->gp[ebx]);
        this->push(0x274e31u, this->gp[ebp]);
        this->gp[ecx] = this->gp[edi];
        this->gp[ecx] = this->flags.logic(this->gp[ecx] & mask, 4);
        this->push(0x274e3au, this->gp[esi]);
        this->gp[esi] = this->gp[eax];
        this->gp[eax] = this->gp[ecx] + this->gp[ecx] * 2u;
        return this->gp[eax] * 4u;
    }

    bool init_sentinels_and_check_special_type(std::uint32_t obj_type, std::uint32_t sentinel, std::uint32_t expected) {
        this->gp[ebp] = this->flags.logic(this->gp[ebp] | sentinel, 4);
        this->gp[ebx] = this->flags.logic(this->gp[ebx] | sentinel, 4);
        this->flags.minus(obj_type & 0xffu, expected, 1);
        return this->flags.zf;
    }

    bool test_zero(std::uint32_t val) {
        this->flags.logic(val & val, 4);
        return this->flags.zf;
    }

    std::uint32_t compute_secondary_header(std::uint32_t obj) {
        this->gp[edx] = this->flags.plus(this->gp[edx], obj, 4);
        return this->flags.zf ? 0u : this->gp[edx];
    }

    std::uint32_t extract_clump_index(std::uint32_t mask) {
        this->gp[esi] = this->flags.logic(this->gp[esi] & mask, 4);
        this->gp[ecx] = this->gp[esi];
        return this->gp[ecx];
    }

    std::uint32_t scale_clump_offset(std::uint32_t clump_idx) {
        this->gp[eax] = clump_idx + clump_idx * 4u;
        this->gp[eax] = this->flags.shift(this->gp[eax], 4u, 4);
        return this->gp[eax];
    }

    bool is_invalid(std::uint32_t handle, std::uint32_t invalid_val) {
        this->flags.minus(handle, invalid_val, 4);
        return this->flags.zf;
    }

    std::uint32_t compute_prop_entry(std::uint32_t handle, std::uint32_t props_data,
                                     std::uint32_t mask, std::uint32_t stride) {
        this->gp[ecx] = handle;
        this->gp[ecx] = this->flags.logic(this->gp[ecx] & mask, 4);
        this->gp[ecx] = this->flags.product(this->gp[ecx], stride);
        this->gp[ecx] = this->flags.plus(this->gp[ecx], props_data, 4);
        return this->gp[ecx];
    }

    bool compare_prop_object_and_save_handle(std::uint32_t prop_obj, std::uint32_t cur_prop) {
        this->flags.minus(prop_obj, this->gp[edi], 4);
        this->gp[eax] = cur_prop;
        return this->flags.zf;
    }

    bool compare_byte_nonzero(std::uint32_t val) {
        this->flags.minus(val & 0xffu, 0u, 1);
        return !this->flags.zf;
    }

    bool secondary_id_valid(std::uint32_t invalid_val) {
        this->flags.minus(this->gp[ebx], invalid_val, 4);
        return !this->flags.zf;
    }

    bool compare_secondary_id_match(std::uint32_t prop_sec_id) {
        this->flags.minus(this->gp[ebx], prop_sec_id, 4);
        return this->flags.zf;
    }

    void finish_secondary_match() {
        this->gp[esi] = this->pop(0x274ec8u);
        this->gp[ebp] = this->pop(0x274ec9u);
        this->gp[ebx] = this->pop(0x274ecau);
        this->ret(0x274ecbu, 0u);
        this->publish(0x274ecbu);
    }

    void set_not_found_and_finish() {
        this->gp[eax] = this->gp[ebp];
        finish_common();
    }

    void finish_common() {
        this->gp[esi] = this->pop(0x274eceu);
        this->gp[ebp] = this->pop(0x274ecfu);
        this->gp[ebx] = this->pop(0x274ed0u);
        this->ret(0x274ed1u, 0u);
        this->publish(0x274ed1u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == objects_table_read || a == object_ptr_read || a == clumps_table_read) this->gp[ecx] = value;
        else if (a == objects_data_read || a == clumps_data_read || a == clump_first_prop_read || a == prop_next_handle_read) {
            this->gp[edx] = value;
        } else if (a == object_type_read) {
            this->gp[eax] = (this->gp[eax] & 0xffffff00u) | (value & 0xffu);
        } else if (a == object_blocker_read || a == props_data_read) {
            this->gp[eax] = value;
        } else if (a == object_sec_offset_read) {
            this->gp[edx] = static_cast<std::uint32_t>(
                static_cast<std::int32_t>(std::bit_cast<std::int16_t>(static_cast<std::uint16_t>(value))));
        } else if (a == object_sec_id_read) {
            this->gp[ebx] = value;
        } else if (a == props_table_read) {
            this->gp[esi] = value;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ai_clump_find_prop_for_object::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x274e30u, 0x274ed1u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_ai_clump_find_prop_for_object_detail
