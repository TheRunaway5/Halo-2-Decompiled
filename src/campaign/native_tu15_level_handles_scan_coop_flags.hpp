#pragma once
// Boundary adapter for level-handles co-op flag scanner, 1A5960
// (native_tu15_level_handles_scan_coop_flags_systems.hpp).
// ABI: void -> void, calls 90F50/1A5770/90FD0 (routed), RET 0.
// HALO2_REFERENCE_LEVEL_HANDLES_SCAN_COOP_FLAGS=1 restores the translated body.
// HALO2_VERIFY_LEVEL_HANDLES_SCAN_COOP_FLAGS=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/native_tu15_level_handles_scan_coop_flags_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_level_handles_scan_coop_flags_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_level_handles_scan_coop_flags;
using Access = logic::level_handles_scan_coop_flags::Access;
using Outcome = logic::level_handles_scan_coop_flags::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_LEVEL_HANDLES_SCAN_COOP_FLAGS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_LEVEL_HANDLES_SCAN_COOP_FLAGS"); return v; }
enum Branch : unsigned {
    not_campaign,
    iter_empty,
    scanned_none_flagged,
    scanned_flagged,
    branch_count,
};
static_assert(unsigned(Outcome::scanned_flagged) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Level handles scan coop flags"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1a5960u, 0x1a596eu, 0x1a5973u, 0x1a5984u, 0x1a5988u, 0x1a599bu, 0x1a59afu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::coop_flag_set_write) + 1u);

template<class State, class Route> struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_val() const { return this->gp[esp]; }

    void zero_eax_and_sub_frame(std::uint32_t frame) {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[esp] = this->flags.minus(this->gp[esp], frame, 4);
    }
    bool is_map_type_campaign(std::uint16_t mtype, std::uint16_t expected) {
        this->flags.minus(mtype, expected, 2);
        return this->flags.zf;
    }
    void prep_iter_begin() {
        this->push(0x1a597au, this->gp[ebx]);
        this->gp[edx] = this->gp[esp] + 0x8u;
        this->push(0x1a597fu, this->gp[edx]);
        this->gp[ebx] = this->gp[esp] + 0x8u;
    }
    bool call_iter_begin(std::uint32_t target) {
        this->call_routed(route, 0x1a5990u, 0x1a5995u, target);
        const std::uint8_t al = std::uint8_t(this->gp[eax] & 0xffu);
        this->flags.logic(al & al, 1);
        return !this->flags.zf;
    }
    void push_esi_edi() {
        this->push(0x1a5999u, this->gp[esi]);
        this->push(0x1a599au, this->gp[edi]);
    }
    void set_bl_one() {
        this->gp[ebx] = (this->gp[ebx] & ~0xffu) | 1u;
    }
    bool call_check_entry(std::uint32_t target) {
        this->gp[eax] = this->gp[esp] + 0x10u;
        this->push(0x1a59a5u, this->gp[eax]);
        this->call_routed(route, 0x1a59a6u, 0x1a59abu, target);
        const std::uint8_t al = std::uint8_t(this->gp[eax] & 0xffu);
        this->flags.logic(al & al, 1);
        return !this->flags.zf;
    }
    bool call_iter_next(std::uint32_t iter_h, std::uint32_t target) {
        this->push(0x1a59b5u, iter_h);
        this->gp[esi] = this->gp[esp] + 0x14u;
        this->call_routed(route, 0x1a59bau, 0x1a59bfu, target);
        const std::uint8_t al = std::uint8_t(this->gp[eax] & 0xffu);
        this->flags.logic(al & al, 1);
        return !this->flags.zf;
    }
    void finish_full(std::uint32_t frame) {
        this->gp[edi] = this->pop(0x1a59c3u);
        this->gp[esi] = this->pop(0x1a59c4u);
        finish_after_ebx(frame);
    }
    void finish_after_ebx(std::uint32_t frame) {
        this->gp[ebx] = this->pop(0x1a59c5u);
        finish_early(frame);
    }
    void finish_early(std::uint32_t frame) {
        this->gp[esp] = this->flags.plus(this->gp[esp], frame, 4);
        this->ret(0x1a59ccu, 0u);
        this->publish(0x1a59ccu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        if (a == map_header_ptr_read) this->gp[ecx] = v;
        else if (a == iter_handle_read) this->gp[edi] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::level_handles_scan_coop_flags::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x1a5960u, 0x1a59ccu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_level_handles_scan_coop_flags_detail
