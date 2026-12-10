#pragma once
// Boundary adapter for startup sound dialog storage allocator, 18B5C0
// (native_tu15_startup_sound_alloc_dialog_storage_systems.hpp).
// ABI: void () -> void, RET 0. Routed calls: vtable[0], 16E450, 166A80.
// HALO2_REFERENCE_STARTUP_SOUND_ALLOC_DIALOG_STORAGE=1 restores the translated body.
// HALO2_VERIFY_STARTUP_SOUND_ALLOC_DIALOG_STORAGE=1 records and replays against reference.
#include "audio/native_tu15_startup_sound_alloc_dialog_storage_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_startup_sound_alloc_dialog_storage_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_startup_sound_alloc_dialog_storage;
using Access = logic::startup_sound_alloc_dialog_storage::Access;
using Outcome = logic::startup_sound_alloc_dialog_storage::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_STARTUP_SOUND_ALLOC_DIALOG_STORAGE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_STARTUP_SOUND_ALLOC_DIALOG_STORAGE"); return v; }
enum Branch : unsigned { dialog_table_null, dialog_table_initialized, branch_count };
static_assert(unsigned(Outcome::dialog_table_initialized) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Startup sound alloc dialog storage"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x18b5c1u, 0x18b5c7u, 0x18b5d2u, 0x18b5f3u, 0x18b5f3u,
    0x18b5f8u, 0x18b5fdu, 0x18b603u, 0x18b611u, 0x18b624u, 0x18b632u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::dialog_state_write) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;

    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &rt)
        : Port<State>(s, c, t, {}), route(rt) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    void push_ecx() { this->push(0x18b5c0u, this->gp[ecx]); }
    void push_esi_edi_and_alloc_arg(std::uint32_t bytes, std::uint32_t allocator) {
        this->push(0x18b5c9u, this->gp[esi]);
        this->push(0x18b5cau, this->gp[edi]);
        this->push(0x18b5cbu, bytes);
        this->gp[edi] = allocator;
    }
    std::uint32_t call_vtable_alloc(std::uint32_t target) {
        this->call_routed(route, 0x18b5d2u, 0x18b5d4u, target);
        this->gp[esi] = this->gp[eax];
        return this->gp[esi];
    }
    bool is_nonzero_esi(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }
    void call_init_table(std::uint32_t allocator, std::uint32_t name, std::uint32_t table,
                         std::uint32_t stride, std::uint32_t count, std::uint32_t target) {
        this->push(0x18b5dau, this->gp[ebx]);
        this->push(0x18b5dbu, allocator);
        this->push(0x18b5dcu, name);
        this->push(0x18b5e1u, table);
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
        this->gp[edx] = stride;
        this->gp[ebx] = count;
        this->call_routed(route, 0x18b5eeu, 0x18b5f3u, target);
    }
    std::uint8_t or_byte_flag(std::uint8_t cur, std::uint8_t mask) {
        return std::uint8_t(this->flags.logic(std::uint32_t(cur) | std::uint32_t(mask), 1));
    }
    void pop_ebx() { this->gp[ebx] = this->pop(0x18b5f7u); }
    std::uint32_t compute_state_ptr_and_advance(std::uint32_t off, std::uint32_t base, std::uint32_t bytes) {
        this->gp[esi] = off + base;
        this->gp[eax] = this->flags.plus(off, bytes, 4);
        return this->gp[esi];
    }
    std::uint32_t prepare_account_call(std::uint32_t tag) {
        this->push(0x18b616u, tag);
        this->gp[edi] = 4u;
        this->gp[eax] = this->gp[esp] + 0xcu;
        return this->gp[eax];
    }
    void call_account(std::uint32_t target) {
        this->call_routed(route, 0x18b62cu, 0x18b631u, target);
    }
    void pop_edi() { this->gp[edi] = this->pop(0x18b631u); }
    void finish() {
        this->gp[esi] = this->pop(0x18b638u);
        this->gp[ecx] = this->pop(0x18b639u);
        this->ret(0x18b63au, 0u);
        this->publish(0x18b63au);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case allocator_ptr_read:
        case arena_base_read: this->gp[ecx] = v; break;
        case allocator_vtable_read:
        case arena_offset_read: this->gp[eax] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::startup_sound_alloc_dialog_storage::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x18b5c0u, 0x18b63au, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route>(v, c, t, route);
        });
}
} // namespace halo2::native_startup_sound_alloc_dialog_storage_detail
