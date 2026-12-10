#pragma once
// Boundary adapter for DirectSound SGE mapping pool initialization, 38A37C
// (native_tu15_sound_sdk_initialize_mapping_pool_systems.hpp).
// ABI: thiscall (ECX = pool, [ESP+4] = uint16 page_count) -> HRESULT, RET 4.
#include "audio/native_tu15_sound_sdk_initialize_mapping_pool_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_sdk_initialize_mapping_pool_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_sdk_initialize_mapping_pool;
using Access = logic::sound_sdk_initialize_mapping_pool::Access;
using Outcome = logic::sound_sdk_initialize_mapping_pool::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_SDK_INITIALIZE_MAPPING_POOL"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_SDK_INITIALIZE_MAPPING_POOL"); return v; }
enum Branch : unsigned { oom_alloc, initialized_zero_extra, initialized_with_free_nodes, branch_count };
static_assert(unsigned(Outcome::initialized_with_free_nodes) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound SDK initialize mapping pool"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38a382u, 0x38a388u, 0x38a38bu, 0x38a3b3u, 0x38a3bcu, 0x38a3c9u, 0x38a3d7u,
    0x38a3e1u, 0x38a3e4u, 0x38a3e7u, 0x38a3e7u, 0x38a3ecu, 0x38a3eeu, 0x38a3f1u,
    0x38a3f4u, 0x38a3f7u, 0x38a3fau,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::prev_tail_flink_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::arg_pages_r || a == Access::free_tail_r || a == Access::node_blink_reload_r) this->gp[edi] = v;
        else if (a == Access::counter_ptr_r || a == Access::entries_buf_loop_r) this->gp[eax] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t prolog() {
        this->push(0x38a37cu, this->gp[ebp]);
        this->gp[ebp] = this->gp[esp];
        this->push(0x38a37fu, this->gp[ebx]);
        this->push(0x38a380u, this->gp[esi]);
        this->push(0x38a381u, this->gp[edi]);
        return this->gp[ebp];
    }
    std::uint32_t capture_pool() {
        this->gp[esi] = this->gp[ecx];
        return this->gp[esi];
    }
    std::uint32_t call_alloc_entries(std::uint32_t pages) {
        this->push(0x38a38du, 1u);
        this->gp[eax] = 5u + pages + pages * 4u;
        this->gp[eax] = this->flags.shift(this->gp[eax], 2u, 4);
        this->push(0x38a396u, this->gp[eax]);
        this->push(0x38a397u, logic::kAllocTagDsda);
        this->call_routed(route, 0x38a39cu, 0x38a3a1u, logic::kAllocTrackedTarget);
        return this->gp[eax];
    }
    bool ptr_to_hresult(std::uint32_t buf) {
        this->gp[ebx] = buf;
        this->gp[ebx] = this->flags.minus(0u, this->gp[ebx], 4);
        this->gp[ebx] = this->flags.borrow(this->gp[ebx], this->gp[ebx], 4);
        this->gp[ebx] = this->flags.logic(this->gp[ebx] & 0x7ff8fff2u, 4);
        this->gp[ebx] = this->flags.plus(this->gp[ebx], 0x8007000eu, 4);
        return this->flags.sf;
    }
    void push_active_head(std::uint32_t head) {
        this->gp[ecx] = head;
        this->push(0x38a3bbu, head);
    }
    std::uint32_t call_insert_initial(std::uint32_t pool, std::uint32_t raw_pages, std::uint32_t buf) {
        this->push(0x38a3bcu, raw_pages);
        this->gp[ecx] = pool;
        this->push(0x38a3c1u, 0u);
        this->push(0x38a3c3u, buf);
        this->call_routed(route, 0x38a3c4u, 0x38a3c9u, logic::kInsertMappingEntryTarget);
        return this->gp[eax];
    }
    bool has_extra_nodes(std::uint32_t pages) {
        this->gp[eax] = pages + 1u;
        this->flags.minus(this->gp[eax], 1u, 4);
        return !(this->flags.cf || this->flags.zf);
    }
    std::uint32_t set_free_head(std::uint32_t head) { this->gp[ecx] = head; return head; }
    void init_remaining_counter(std::uint32_t) {
        this->gp[edx] = this->gp[eax] + 0xffffffffu;
    }
    std::uint32_t add_node_addr(std::uint32_t base, std::uint32_t off) {
        this->gp[eax] = this->flags.plus(base, off, 4);
        return this->gp[eax];
    }
    std::uint32_t add_stride(std::uint32_t off) { return this->flags.plus(off, logic::kEntryStride, 4); }
    bool dec_remaining() {
        this->gp[edx] = this->flags.increment(this->gp[edx], 4, true);
        return this->flags.zf;
    }
    void finish() {
        this->gp[edi] = this->pop(0x38a3feu);
        this->gp[esi] = this->pop(0x38a3ffu);
        this->gp[eax] = this->gp[ebx];
        this->gp[ebx] = this->pop(0x38a402u);
        this->gp[ebp] = this->pop(0x38a403u);
        this->ret(0x38a404u, 4u);
        this->publish(0x38a404u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_sdk_initialize_mapping_pool::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x38a37cu, 0x38a404u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_sound_sdk_initialize_mapping_pool_detail
