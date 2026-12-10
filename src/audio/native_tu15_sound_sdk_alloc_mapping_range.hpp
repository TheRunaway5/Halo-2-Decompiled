#pragma once
// Boundary adapter for DirectSound SGE best-fit mapping range allocation, 38A407
// (native_tu15_sound_sdk_alloc_mapping_range_systems.hpp).
// ABI: thiscall (ECX = pool, [ESP+4] = owner_tag, [ESP+8] = uint16 req_pages) -> entry*, RET 8.
#include "audio/native_tu15_sound_sdk_alloc_mapping_range_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_sdk_alloc_mapping_range_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_sdk_alloc_mapping_range;
using Access = logic::sound_sdk_alloc_mapping_range::Access;
using Outcome = logic::sound_sdk_alloc_mapping_range::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_SDK_ALLOC_MAPPING_RANGE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_SDK_ALLOC_MAPPING_RANGE"); return v; }
enum Branch : unsigned { no_largest_free, insufficient_or_missing, allocated_exact, allocated_split, branch_count };
static_assert(unsigned(Outcome::allocated_split) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound SDK alloc mapping range"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38a40bu, 0x38a419u, 0x38a41eu, 0x38a42bu, 0x38a435u, 0x38a43bu, 0x38a448u, 0x38a450u,
    0x38a45au, 0x38a460u, 0x38a46au, 0x38a475u, 0x38a485u, 0x38a489u, 0x38a48du, 0x38a491u,
    0x38a498u, 0x38a49bu, 0x38a49eu, 0x38a49eu, 0x38a4a0u, 0x38a4a5u, 0x38a4a5u, 0x38a4acu,
    0x38a4b0u, 0x38a4b6u, 0x38a4bdu, 0x38a4c1u, 0x38a4c7u, 0x38a4cau,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::recalc_next_r) + 1u);

inline void set_low16(std::uint32_t &reg, std::uint32_t v) { reg = (reg & 0xffff0000u) | (v & 0xffffu); }

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
            case Access::largest_init_r:
            case Access::active_first_r:
            case Access::node_next_r:
            case Access::arg_owner_tag_r:
            case Access::counter_ptr_r:
            case Access::recalc_first_r:
            case Access::recalc_next_r:
                this->gp[eax] = v;
                break;
            case Access::arg_req_pages_r:
            case Access::recalc_node_count_r:
                set_low16(this->gp[ebx], v);
                break;
            case Access::node_count_r:
            case Access::split_rem_count_r:
            case Access::split_start_r:
                set_low16(this->gp[ecx], v);
                break;
            case Access::best_final_count_r:
            case Access::recalc_largest_r:
                this->gp[ecx] = v;
                break;
            default:
                break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t prolog() {
        this->push(0x38a407u, this->gp[esi]);
        this->push(0x38a408u, this->gp[edi]);
        this->gp[edi] = this->gp[ecx];
        return this->gp[edi];
    }
    bool clear_esi_and_test_zero(std::uint32_t largest) {
        this->gp[esi] = this->flags.logic(this->gp[esi] ^ this->gp[esi], 4);
        this->flags.logic(largest & largest, 4);
        return this->flags.zf;
    }
    void push_ebx() { this->push(0x38a418u, this->gp[ebx]); }
    bool u16_below(std::uint32_t a, std::uint32_t b) {
        this->flags.minus(a & 0xffffu, b & 0xffffu, 2);
        return this->flags.cf;
    }
    bool u16_above(std::uint32_t a, std::uint32_t b) {
        this->flags.minus(a & 0xffffu, b & 0xffffu, 2);
        return !(this->flags.cf || this->flags.zf);
    }
    std::uint32_t set_edx(std::uint32_t v) { this->gp[edx] = v; return v; }
    bool equals32(std::uint32_t a, std::uint32_t b) {
        this->flags.minus(a, b, 4);
        return this->flags.zf;
    }
    bool equals_zero32(std::uint32_t v) {
        this->flags.minus(v, 0u, 4);
        return this->flags.zf;
    }
    bool test_zero32(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return this->flags.zf;
    }
    std::uint32_t set_best(std::uint32_t node) { this->gp[esi] = node; return node; }
    std::uint32_t call_remove_free(std::uint32_t free_node) {
        this->push(0x38a460u, free_node);
        this->call_routed(route, 0x38a463u, 0x38a468u, logic::kRemoveListEntryTarget);
        return this->gp[eax];
    }
    void zero_ecx() { this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4); }
    void push_after_and_rem_count(std::uint32_t best, std::uint32_t orig_cnt, std::uint32_t req) {
        set_low16(this->gp[ecx], this->flags.minus(orig_cnt & 0xffffu, req & 0xffffu, 2));
        this->push(0x38a471u, best);
        this->push(0x38a472u, this->gp[ecx]);
    }
    void call_insert_remainder(std::uint32_t pool, std::uint32_t rem_entry, std::uint32_t orig_start, std::uint32_t req) {
        set_low16(this->gp[ecx], this->flags.plus(orig_start & 0xffffu, req & 0xffffu, 2));
        this->push(0x38a47cu, this->gp[ecx]);
        this->push(0x38a47du, rem_entry);
        this->gp[ecx] = pool;
        this->call_routed(route, 0x38a480u, 0x38a485u, logic::kInsertMappingEntryTarget);
    }
    std::uint32_t sub32(std::uint32_t a, std::uint32_t b) { return this->flags.minus(a, b, 4); }
    std::uint32_t clear32(std::uint32_t v) { return this->flags.logic(v & 0u, 4); }
    void finish_with_ebx() {
        this->gp[ebx] = this->pop(0x38a4d0u);
        finish_no_ebx();
    }
    void finish_no_ebx() {
        this->gp[edi] = this->pop(0x38a4d1u);
        this->gp[eax] = this->gp[esi];
        this->gp[esi] = this->pop(0x38a4d4u);
        this->ret(0x38a4d5u, 8u);
        this->publish(0x38a4d5u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_sdk_alloc_mapping_range::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x38a407u, 0x38a4d5u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_sound_sdk_alloc_mapping_range_detail
