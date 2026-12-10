#pragma once
// Boundary adapter for looping sound marked-chain pruner, 2180F0
// (native_tu15_looping_sound_prune_chain_systems.hpp).
// ABI: stack [esp+4] = cluster_ptr -> void (RET 4).
// HALO2_REFERENCE_LOOPING_SOUND_PRUNE_CHAIN=1 restores the translated body.
// HALO2_VERIFY_LOOPING_SOUND_PRUNE_CHAIN=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/objects/native_tu15_looping_sound_prune_chain_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>

namespace halo2::native_looping_sound_prune_chain_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_looping_sound_prune_chain;
using Access = logic::looping_sound_prune_chain::Access;
using Outcome = logic::looping_sound_prune_chain::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_LOOPING_SOUND_PRUNE_CHAIN"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_LOOPING_SOUND_PRUNE_CHAIN"); return v; }
enum Branch : unsigned {
    empty_list,
    kept_unmarked,
    pruned_no_object,
    pruned_object_mismatch,
    pruned_cleared_object,
    branch_count,
};
static_assert(unsigned(Outcome::pruned_cleared_object) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Looping sound prune chain"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x2180f1u, // arg_cluster_read
    0x2180f5u, // initial_head_read
    0x21810bu, // sound_table_ptr_read
    0x218113u, // link_datum_read
    0x218115u, // sound_table_data_read
    0x218123u, // entry_mark_read
    0x21812du, // entry_next_read
    0x21813du, // entry_object_handle_read
    0x218145u, // obj_table_ptr_read
    0x21814bu, // obj_table_data_read
    0x218157u, // obj_header_ptr_read
    0x21815bu, // obj_sound_off_read
    0x218164u, // obj_sound_datum_read
    0x218169u, // obj_sound_datum_clear_write
    0x218175u, // link_unlink_write
    0x218177u, // cluster_count_read
    0x218177u, // cluster_count_write
    0x218183u, // loop_link_check_read
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::loop_link_check_read) + 1u);

template<class State, class Route> struct Adapter : Port<State> {
    Route route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }
    std::uint32_t link_ptr() const { return this->gp[edi]; }
    std::uint32_t sound_table_ptr() const { return this->gp[edx]; }
    std::uint32_t saved_next_datum() const { return this->gp[ebx]; }
    std::uint32_t cluster_ptr() const { return this->gp[ebp]; }
    void note(Outcome o) { this->reached(unsigned(o)); }

    void push_ebp() { this->push(0x2180f0u, this->gp[ebp]); }

    bool is_invalid_datum(std::uint32_t datum) {
        this->flags.minus(datum, logic::invalid_datum, 4);
        return this->flags.zf;
    }

    void push_edi_set_link(std::uint32_t link_addr) {
        this->push(0x2180feu, this->gp[edi]);
        this->gp[edi] = link_addr;
    }

    void push_ebx_esi() {
        this->push(0x218111u, this->gp[ebx]);
        this->push(0x218112u, this->gp[esi]);
    }

    std::uint32_t compute_entry_offset(std::uint32_t datum) {
        std::uint32_t v = this->flags.logic(datum & logic::handle_index_mask, 4);
        v = this->flags.product(v, logic::entry_stride);
        this->gp[ecx] = v;
        return v;
    }

    std::uint32_t add_entry_base(std::uint32_t off, std::uint32_t base) {
        const std::uint32_t ptr = this->flags.plus(off, base, 4);
        this->gp[ecx] = ptr;
        return ptr;
    }

    bool is_marked(std::uint8_t flag_val) {
        this->flags.logic(flag_val & flag_val, 1);
        return !this->flags.zf;
    }

    void advance_link_ptr(std::uint32_t next_link) {
        this->gp[edi] = next_link;
    }

    std::uint32_t compute_obj_index_x3(std::uint32_t handle) {
        std::uint32_t idx = this->flags.logic(handle & logic::handle_index_mask, 4);
        idx = idx + idx * 2u;
        this->gp[ecx] = idx;
        return idx;
    }

    std::uint32_t resolve_sound_block(std::uint32_t obj_ptr, std::uint16_t raw_off) {
        const std::uint32_t sext = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(raw_off)));
        this->gp[ecx] = this->flags.plus(sext, obj_ptr, 4);
        return this->gp[ecx];
    }

    bool datum_equals(std::uint32_t a, std::uint32_t b) {
        this->flags.minus(a, b, 4);
        return this->flags.zf;
    }

    void call_datum_delete(std::uint32_t target) {
        this->call_routed(route, 0x218170u, 0x218175u, target);
    }

    std::uint16_t decrement_count16(std::uint16_t value) {
        return std::uint16_t(this->flags.increment(value, 2, true));
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == arg_cluster_read) this->gp[ebp] = value;
        else if (a == initial_head_read || a == link_datum_read) this->gp[eax] = value;
        else if (a == sound_table_ptr_read) this->gp[edx] = value;
        else if (a == sound_table_data_read || a == obj_table_ptr_read ||
                 a == obj_table_data_read || a == obj_header_ptr_read)
            this->gp[esi] = value;
        else if (a == entry_mark_read)
            this->gp[ebx] = (this->gp[ebx] & 0xffffff00u) | (value & 0xffu);
        else if (a == entry_next_read) this->gp[ebx] = value;
        else if (a == entry_object_handle_read) this->gp[ecx] = value;
        else if (a == obj_sound_off_read)
            this->gp[ecx] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(value))));
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void finish(bool pop_loop_regs) {
        if (pop_loop_regs) {
            this->gp[esi] = this->pop(0x218188u);
            this->gp[ebx] = this->pop(0x218189u);
        }
        this->gp[edi] = this->pop(0x21818au);
        this->gp[ebp] = this->pop(0x21818bu);
        this->ret(0x21818cu, logic::ret_pop_bytes);
        this->publish(0x21818cu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::looping_sound_prune_chain::run(memory, *this);
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x2180f0u, 0x21818cu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route>(v, c, t, route);
        });
}
} // namespace halo2::native_looping_sound_prune_chain_detail
