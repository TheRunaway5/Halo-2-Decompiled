#pragma once
// Boundary adapter for validated object attachment wrapper, 10FFD0
// (native_tu15_object_attach_validated_systems.hpp).
// ABI: EDI = parent_handle, ESI = child_handle, stack [esp+4]=child_marker,
// [esp+8]=parent_marker -> void (RET 8).
// HALO2_REFERENCE_OBJECT_ATTACH_VALIDATED=1 restores the translated body.
// HALO2_VERIFY_OBJECT_ATTACH_VALIDATED=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/native_tu15_object_attach_validated_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_object_attach_validated_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_object_attach_validated;
using Access = logic::object_attach_validated::Access;
using Outcome = logic::object_attach_validated::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_OBJECT_ATTACH_VALIDATED"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_OBJECT_ATTACH_VALIDATED"); return v; }
enum Branch : unsigned {
    invalid_parent_return,
    invalid_child_return,
    already_attached_return,
    item_flag_blocked_return,
    attached_non_item,
    attached_item,
    branch_count,
};
static_assert(unsigned(Outcome::attached_item) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Object attach validated"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x10ffdau, // table_ptr_read
    0x10ffe0u, // table_data_read
    0x10ffedu, // header_object_read
    0x10fff1u, // parent_handle_read
    0x10fff7u, // object_type_read
    0x110009u, // item_flags_read
    0x110012u, // arg_child_marker_read
    0x110018u, // arg_parent_marker_read
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::arg_parent_marker_read) + 1u);

template<class State, class Route> struct Adapter : Port<State> {
    Route route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }
    std::uint32_t parent_handle() const { return this->gp[edi]; }
    std::uint32_t child_handle() const { return this->gp[esi]; }

    bool is_invalid_handle(std::uint32_t h) {
        this->flags.minus(h, logic::invalid_handle, 4);
        return this->flags.zf;
    }

    std::uint32_t compute_entry_index_x3(std::uint32_t child) {
        std::uint32_t idx = this->flags.logic(child & logic::handle_index_mask, 4);
        idx = idx + idx * 2u;
        this->gp[eax] = idx;
        return idx;
    }

    bool test_is_item_type(std::uint8_t obj_type) {
        const std::uint32_t bit = this->flags.shift(1u, obj_type, 4);
        this->gp[edx] = bit;
        this->flags.logic((bit & 0xffu) & logic::item_type_bitmask, 1);
        return !this->flags.zf;
    }

    bool is_item_blocked(std::uint8_t item_flags) {
        this->flags.logic(item_flags & logic::item_attached_flag_mask, 1);
        return !this->flags.zf;
    }

    void push_child_and_marker(std::uint32_t child, std::uint32_t child_marker) {
        this->push(0x110016u, child);
        this->push(0x110017u, child_marker);
    }

    void push_parent_and_call(std::uint32_t parent, std::uint32_t parent_marker, std::uint32_t target) {
        this->gp[eax] = parent_marker;
        this->push(0x11001cu, parent);
        this->call_routed(route, 0x11001du, 0x110022u, target);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == table_ptr_read) this->gp[ecx] = value;
        else if (a == table_data_read) this->gp[edx] = value;
        else if (a == header_object_read || a == arg_child_marker_read || a == arg_parent_marker_read)
            this->gp[eax] = value;
        else if (a == object_type_read)
            this->gp[ecx] = (this->gp[ecx] & 0xffffff00u) | (value & 0xffu);
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void finish() {
        this->ret(0x110022u, logic::ret_pop_bytes);
        this->publish(0x110022u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::object_attach_validated::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x10ffd0u, 0x110022u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route>(v, c, t, route);
        });
}
} // namespace halo2::native_object_attach_validated_detail
