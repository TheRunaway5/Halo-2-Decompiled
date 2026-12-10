#pragma once
// Boundary adapter for departure roster machine-slot assignment, 19DD10
// (native_tu15_departure_roster_machine_assign_systems.hpp).
// ABI: stdcall [esp+4] = departure_table* -> assigns/allocates machine slots, RET 4.
// HALO2_REFERENCE_DEPARTURE_ROSTER_MACHINE_ASSIGN=1 restores the translated body.
// HALO2_VERIFY_DEPARTURE_ROSTER_MACHINE_ASSIGN=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/units/native_tu15_departure_roster_machine_assign_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>

namespace halo2::native_departure_roster_machine_assign_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_departure_roster_machine_assign;
using Access = logic::departure_roster_machine_assign::Access;
using Outcome = logic::departure_roster_machine_assign::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_DEPARTURE_ROSTER_MACHINE_ASSIGN"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_DEPARTURE_ROSTER_MACHINE_ASSIGN"); return v; }
enum Branch : unsigned {
    no_active_players,
    assigned_existing_only,
    allocated_new_slots,
    branch_count,
};
static_assert(unsigned(Outcome::allocated_new_slots) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Departure roster machine assign"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x19dd16u, 0x19dd29u, 0x19dd29u, 0x19dd2bu,
    0x19dd49u, 0x19dd4fu, 0x19dd54u, 0x19dd57u, 0x19dd5fu, 0x19dd65u, 0x19dd81u,
    0x19dd9au, 0x19dd9fu, 0x19dda4u, 0x19dda7u, 0x19ddafu, 0x19ddb5u, 0x19ddbfu,
    0x19ddd9u, 0x19dddeu, 0x19dde2u, 0x19ddf2u, 0x19ddf6u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::pass2_alloc_slot_write) + 1u);

template<class State, class FindChild, class AllocChild> struct Adapter : Port<State> {
    FindChild &find_child;
    AllocChild &alloc_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, FindChild &fc, AllocChild &ac)
        : Port<State>(s, c, t, {}), find_child(fc), alloc_child(ac) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_val() const { return this->gp[esp]; }
    std::uint32_t esi_val() const { return this->gp[esi]; }
    std::uint32_t edi_val() const { return this->gp[edi]; }
    std::uint32_t step4() const { return (this->s.other_flags & 0x400u) ? 0xfffffffcu : 4u; }

    void prologue(std::uint32_t frame) {
        this->gp[esp] = this->flags.minus(this->gp[esp], frame, 4);
        this->push(0x19dd13u, this->gp[ebx]);
        this->push(0x19dd14u, this->gp[ebp]);
        this->push(0x19dd15u, this->gp[esi]);
    }
    void prepare_machine_id_copy(std::uint32_t pmap, std::uint32_t src_off, std::uint32_t dwords, std::uint32_t local_off) {
        this->push(0x19dd1cu, this->gp[edi]);
        this->gp[esi] = this->flags.plus(pmap, src_off, 4);
        this->gp[ecx] = dwords;
        this->gp[edi] = this->gp[esp] + local_off;
    }
    std::uint32_t init_pass1(std::uint32_t table, std::uint32_t roster_off) {
        this->gp[ebp] = table + roster_off;
        this->gp[esi] = this->flags.logic(this->gp[esi] ^ this->gp[esi], 4);
        this->gp[ebx] = this->gp[ebp];
        return this->gp[ebx];
    }
    bool pass1_index_valid(std::uint32_t idx, std::uint32_t invalid) {
        this->flags.minus(idx, invalid, 4);
        if (this->flags.zf) return false;
        this->flags.logic(idx & idx, 4);
        return this->flags.sf == this->flags.of;
    }
    bool is_signed_lt(std::uint32_t a, std::uint32_t b) {
        this->flags.minus(a, b, 4);
        return this->flags.sf != this->flags.of;
    }
    std::uint32_t pass1_player_ptr(std::uint32_t stride, std::uint32_t idx, std::uint32_t data) {
        this->gp[eax] = this->flags.product(stride, idx);
        this->gp[eax] = this->flags.plus(this->gp[eax], data, 4);
        return this->gp[eax];
    }
    bool is_zero16(std::uint16_t v) {
        this->flags.minus(v, 0u, 2);
        return this->flags.zf;
    }
    bool is_invalid16(std::uint16_t v, std::uint16_t inv) {
        this->flags.minus(v, inv, 2);
        return this->flags.zf;
    }
    bool is_equal8(std::uint8_t a, std::uint8_t b) {
        this->flags.minus(a, b, 1);
        return this->flags.zf;
    }
    std::uint8_t pass1_find_slot(std::uint16_t midx, std::uint32_t local_off, std::uint32_t target) {
        this->gp[eax] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(midx)));
        this->gp[eax] = this->gp[eax] + this->gp[eax] * 2u;
        this->gp[ecx] = this->gp[esp] + local_off + this->gp[eax] * 2u;
        this->push(0x19dd79u, this->gp[ecx]);
        this->gp[edx] = this->gp[edi];
        this->call(0x19dd7cu, 0x19dd81u, target, find_child);
        return std::uint8_t(this->gp[eax] & 0xffu);
    }
    bool advance_pass1(std::uint32_t &idx, std::uint32_t &byte_ptr, std::uint32_t stride, std::uint32_t max_p) {
        this->gp[esi] = this->flags.increment(this->gp[esi], 4, false);
        idx = this->gp[esi];
        this->gp[ebx] = this->flags.plus(this->gp[ebx], stride, 4);
        byte_ptr = this->gp[ebx];
        this->flags.minus(this->gp[esi], max_p, 4);
        return this->flags.sf != this->flags.of;
    }
    std::uint32_t init_pass2() {
        this->gp[ebx] = this->flags.logic(this->gp[ebx] ^ this->gp[ebx], 4);
        return this->gp[ebp];
    }
    bool pass2_index_valid(std::uint32_t idx, std::uint32_t invalid) {
        this->flags.minus(idx, invalid, 4);
        if (this->flags.zf) return false;
        this->flags.logic(idx & idx, 4);
        return this->flags.sf == this->flags.of;
    }
    std::uint32_t pass2_player_ptr(std::uint32_t stride, std::uint32_t idx, std::uint32_t data) {
        this->gp[esi] = this->flags.product(stride, idx);
        this->gp[esi] = this->flags.plus(this->gp[esi], data, 4);
        return this->gp[esi];
    }
    std::uint8_t pass2_find_slot(std::uint16_t midx, std::uint32_t local_off, std::uint32_t target) {
        this->gp[eax] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(midx)));
        this->gp[edx] = this->gp[eax] + this->gp[eax] * 2u;
        this->gp[eax] = this->gp[esp] + local_off + this->gp[edx] * 2u;
        this->push(0x19ddcfu, this->gp[eax]);
        this->gp[edx] = this->gp[edi];
        this->call(0x19ddd2u, 0x19ddd7u, target, find_child);
        return std::uint8_t(this->gp[eax] & 0xffu);
    }
    std::uint8_t pass2_allocate_slot(std::uint16_t midx2, std::uint32_t tbl_arg, std::uint32_t local_off, std::uint32_t target) {
        this->gp[eax] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(midx2)));
        this->gp[edx] = tbl_arg;
        this->gp[edi] = this->gp[eax] + this->gp[eax] * 2u;
        this->gp[edi] = this->gp[esp] + local_off + this->gp[edi] * 2u;
        this->call(0x19ddedu, 0x19ddf2u, target, alloc_child);
        return std::uint8_t(this->gp[eax] & 0xffu);
    }
    bool advance_pass2(std::uint32_t &idx, std::uint32_t &byte_ptr, std::uint32_t stride, std::uint32_t max_p) {
        this->gp[ebx] = this->flags.increment(this->gp[ebx], 4, false);
        idx = this->gp[ebx];
        this->gp[ebp] = this->flags.plus(this->gp[ebp], stride, 4);
        byte_ptr = this->gp[ebp];
        this->flags.minus(this->gp[ebx], max_p, 4);
        return this->flags.cf;
    }
    void finish(std::uint32_t frame, std::uint32_t pop_bytes) {
        this->gp[edi] = this->pop(0x19de05u);
        this->gp[esi] = this->pop(0x19de06u);
        this->gp[ebp] = this->pop(0x19de07u);
        this->gp[ebx] = this->pop(0x19de08u);
        this->gp[esp] = this->flags.plus(this->gp[esp], frame, 4);
        this->ret(0x19de0cu, pop_bytes);
        this->publish(0x19de0cu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case player_mapping_ptr_read:
        case pass2_stride_read: this->gp[esi] = v; break;
        case arg_table_init_read:
        case pass2_alloc_reload_table_read: this->gp[edi] = v; break;
        case pass1_players_table_read:
        case pass2_data_read: this->gp[ecx] = v; break;
        case pass1_stride_read:
        case pass2_players_table_read: this->gp[eax] = v; break;
        case pass1_data_read:
        case pass2_alloc_arg_table_read: this->gp[edx] = v; break;
        case pass1_machine_idx_read:
        case pass2_machine_idx_read: this->gp[eax] = (this->gp[eax] & ~0xffffu) | (v & 0xffffu); break;
        case pass2_alloc_machine_idx_read:
            this->gp[eax] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(v & 0xffffu))));
            break;
        default: break;
        }
    }
    void stored(Access a, std::uint32_t, std::uint32_t) {
        if (a == Access::copy_machine_ids_write) {
            const std::uint32_t d = step4();
            this->gp[esi] += d;
            this->gp[edi] += d;
            --this->gp[ecx];
        }
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::departure_roster_machine_assign::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class FindChild, class AllocChild>
bool bridge(State &s, Reference reference, FindChild find_child, AllocChild alloc_child) {
    return run_owner(s, 0x19dd10u, 0x19de0cu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, FindChild, AllocChild>(v, c, t, find_child, alloc_child);
        });
}
} // namespace halo2::native_departure_roster_machine_assign_detail
