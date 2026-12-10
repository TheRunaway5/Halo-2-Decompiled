#pragma once
// Boundary adapter for final startup init core storage (1CB130).
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "platform/native_tu15_final_startup_init_core_storage_systems.hpp"
#include <atomic>
#include <cstdint>

namespace halo2::native_final_startup_init_core_storage_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_final_startup_init_core_storage;
using Access = logic::Access;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_FINAL_STARTUP_INIT_CORE_STORAGE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_FINAL_STARTUP_INIT_CORE_STORAGE"); return v; }

enum Branch : unsigned { initialized, branch_count };

inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Final startup init core storage"}; return v; }

inline constexpr std::uint32_t sites[]{ 0x1cb131u, 0x1cb136u, 0x1cb148u, 0x1cb156u, 0x1cb15fu, 0x1cb165u };
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::core_flag_zero_write) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, unsigned, std::uint32_t v) {
        if (a == Access::cursor_read) this->gp[Register::eax] = v;
        else if (a == Access::base_read) this->gp[Register::ecx] = v;
    }

    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[Register::esp] + off; }
    std::uint32_t current_eax() const { return this->gp[Register::eax]; }
    void push_ecx() { this->push(0x1cb130u, this->gp[Register::ecx]); }
    std::uint32_t push_esi_edi_compute_block(std::uint32_t cursor, std::uint32_t base) {
        auto &gp = this->gp;
        this->push(0x1cb13cu, gp[Register::esi]);
        this->push(0x1cb13du, gp[Register::edi]);
        gp[Register::edi] = 4u;
        gp[Register::esi] = cursor + base;
        gp[Register::eax] = this->flags.plus(cursor, gp[Register::edi], 4);
        return gp[Register::esi];
    }
    void prepare_heap_check() {
        this->push(0x1cb14du, logic::heap_guard_addr);
        this->gp[Register::eax] = this->gp[Register::esp] + 0xcu;
    }
    void call_check_heap() {
        this->call(0x1cb15au, 0x1cb15fu, logic::check_heap_target,
                   [&](State &v) { route(v, logic::check_heap_target, 0x1cb15au); });
    }
    void call_subsystems_and_return() {
        this->reached(Branch::initialized);
        this->call(0x1cb16bu, 0x1cb170u, logic::hud_storage_target, [&](State &v) { route(v, logic::hud_storage_target, 0x1cb16bu); });
        this->call(0x1cb170u, 0x1cb175u, logic::cinematic_data_target, [&](State &v) { route(v, logic::cinematic_data_target, 0x1cb170u); });
        this->call(0x1cb175u, 0x1cb17au, logic::script_data_target, [&](State &v) { route(v, logic::script_data_target, 0x1cb175u); });
        this->call(0x1cb17au, 0x1cb17fu, logic::alloc_pool_target, [&](State &v) { route(v, logic::alloc_pool_target, 0x1cb17au); });
        this->call(0x1cb17fu, 0x1cb184u, logic::init_pool_target, [&](State &v) { route(v, logic::init_pool_target, 0x1cb17fu); });
        auto &gp = this->gp;
        gp[Register::edi] = this->pop(0x1cb184u);
        gp[Register::esi] = this->pop(0x1cb185u);
        gp[Register::ecx] = this->pop(0x1cb186u);
        this->ret(0x1cb187u, 0u);
        this->publish(0x1cb187u);
    }
    using Port<State>::read;
    template<unsigned N, class A>
    std::uint32_t read(A a, std::uint32_t addr) {
        const auto v = Port<State>::read(this->instruction(a, addr), addr, N);
        if constexpr (requires(Adapter &self) { self.loaded(a, addr, N, v); }) this->loaded(a, addr, N, v);
        return v;
    }
    template<unsigned N, class A>
    void write(A a, std::uint32_t addr, std::uint32_t val) {
        Port<State>::store(this->instruction(a, addr), addr, N, val);
    }
    void run() {
        logic::Runtime::run(*this);
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x1cb130u, 0x1cb187u, reference_mode(), verify_mode(), coverage(), summary(), reference,
                     [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}

} // namespace halo2::native_final_startup_init_core_storage_detail
