#pragma once
// Boundary adapter for DirectSound MCPX APU core initialization, 389378
// (native_tu15_sound_sdk_initialize_apu_core_systems.hpp).
// ABI: thiscall (ECX = apu) -> HRESULT, RET 0.
#include "audio/native_tu15_sound_sdk_initialize_apu_core_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_sdk_initialize_apu_core_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_sdk_initialize_apu_core;
using Access = logic::sound_sdk_initialize_apu_core::Access;
using Outcome = logic::sound_sdk_initialize_apu_core::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_SDK_INITIALIZE_APU_CORE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_SDK_INITIALIZE_APU_CORE"); return v; }
enum Branch : unsigned { hw_init_failed, pool_init_failed, connect_interrupt_failed, initialized_ok, branch_count };
static_assert(unsigned(Outcome::initialized_ok) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound SDK initialize APU core"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x3893aau, 0x3893c8u, 0x3893e4u, 0x3893eeu, 0x3893ffu, 0x389406u, 0x38941du, 0x389435u, 0x38943bu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::reg_shutdown_fn_r) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::init_dpc_fn_r) this->gp[ebx] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t prolog() {
        this->push(0x389378u, this->gp[ecx]);
        this->push(0x389379u, this->gp[ebx]);
        this->push(0x38937au, this->gp[ebp]);
        this->push(0x38937bu, this->gp[esi]);
        this->gp[esi] = this->gp[ecx];
        this->gp[ebp] = this->gp[esi] + 8u;
        this->push(0x389381u, this->gp[edi]);
        this->gp[ecx] = this->gp[ebp];
        return this->gp[esi];
    }
    bool init_hw_failed() {
        this->call_routed(route, 0x389384u, 0x389389u, logic::kInitApuHwTarget);
        this->gp[edi] = this->gp[eax];
        this->flags.logic(this->gp[edi] & this->gp[edi], 4);
        return this->flags.sf != this->flags.of;
    }
    bool init_pool_failed(std::uint32_t pool_addr) {
        this->push(0x389393u, 0x7ffu);
        this->gp[ecx] = pool_addr;
        this->call_routed(route, 0x38939bu, 0x3893a0u, logic::kInitMappingPoolTarget);
        this->gp[edi] = this->gp[eax];
        this->flags.logic(this->gp[edi] & this->gp[edi], 4);
        return this->flags.sf != this->flags.of;
    }
    void call_init_dpc1(std::uint32_t fn, std::uint32_t apu) {
        this->push(0x3893b0u, apu);
        this->push(0x3893b1u, logic::kDpcCallback1Addr);
        this->gp[eax] = apu + 0x4c8u;
        this->push(0x3893bcu, this->gp[eax]);
        this->call_routed(route, 0x3893bdu, 0x3893bfu, fn);
    }
    void prepare_init_timer(std::uint32_t apu) {
        this->push(0x3893bfu, 0u);
        this->gp[eax] = apu + 0x4e8u;
        this->push(0x3893c7u, this->gp[eax]);
    }
    void call_init_timer(std::uint32_t fn) {
        this->call_routed(route, 0x3893c8u, 0x3893ceu, fn);
    }
    void call_init_dpc2(std::uint32_t fn, std::uint32_t apu) {
        this->push(0x3893ceu, apu);
        this->push(0x3893cfu, logic::kDpcCallback2Addr);
        this->gp[eax] = apu + 0x510u;
        this->push(0x3893dau, this->gp[eax]);
        this->call_routed(route, 0x3893dbu, 0x3893ddu, fn);
    }
    void prepare_get_vector() {
        this->gp[eax] = this->gp[Register::esp] + 0x10u;
        this->push(0x3893e1u, this->gp[eax]);
        this->push(0x3893e2u, 5u);
    }
    std::uint32_t call_get_vector(std::uint32_t fn) {
        this->call_routed(route, 0x3893e4u, 0x3893eau, fn);
        return this->gp[eax];
    }
    void push_int_tail_args() {
        this->push(0x3893eau, 1u);
        this->push(0x3893ecu, 0u);
    }
    void push_int_head_args(std::uint32_t irql, std::uint32_t vec, std::uint32_t apu) {
        this->push(0x3893eeu, irql);
        this->gp[ebx] = logic::kInterruptObjAddr;
        this->push(0x3893f7u, vec);
        this->push(0x3893f8u, apu);
        this->push(0x3893f9u, logic::kIsrCallbackAddr);
        this->push(0x3893feu, this->gp[ebx]);
    }
    void call_init_interrupt(std::uint32_t fn) {
        this->call_routed(route, 0x3893ffu, 0x389405u, fn);
    }
    void push_connect_arg() { this->push(0x389405u, this->gp[ebx]); }
    std::uint32_t call_connect_interrupt(std::uint32_t fn) {
        this->call_routed(route, 0x389406u, 0x38940cu, fn);
        return this->gp[eax];
    }
    bool test_zero8(std::uint32_t v) {
        this->flags.logic((v & 0xffu) & (v & 0xffu), 1);
        return this->flags.zf;
    }
    void set_fail_hr() { this->gp[edi] = logic::kHresultFail; }
    bool hr_failed() {
        this->flags.logic(this->gp[edi] & this->gp[edi], 4);
        return this->flags.sf != this->flags.of;
    }
    void prepare_enable_int(std::uint32_t hw) {
        this->push(0x389419u, 1u);
        this->gp[ecx] = hw;
    }
    void call_enable_int() {
        this->call_routed(route, 0x389427u, 0x38942cu, logic::kEnableInterruptsTarget);
    }
    std::uint32_t prepare_shutdown(std::uint32_t apu) {
        this->gp[eax] = apu + 0x52cu;
        this->push(0x389432u, 1u);
        this->push(0x389434u, this->gp[eax]);
        return this->gp[eax];
    }
    void call_register_shutdown(std::uint32_t fn) {
        this->call_routed(route, 0x38943bu, 0x389441u, fn);
    }
    void call_headroom_default(std::uint32_t apu) {
        this->push(0x389441u, 0u);
        this->gp[ecx] = apu;
        this->call_routed(route, 0x389445u, 0x38944au, logic::kSetHeadroomDefaultTarget);
        this->gp[edi] = this->gp[eax];
    }
    void zero_ebx() { this->gp[ebx] = this->flags.logic(this->gp[ebx] ^ this->gp[ebx], 4); }
    bool step_mixbin_init(std::uint32_t apu) {
        this->push(0x389452u, this->gp[ebx]);
        this->gp[ecx] = apu;
        this->call_routed(route, 0x389455u, 0x38945au, logic::kInitMixBinHeadroomTarget);
        this->gp[ebx] = this->flags.increment(this->gp[ebx], 4, false);
        this->flags.minus(this->gp[ebx], 0x20u, 4);
        this->gp[edi] = this->gp[eax];
        return this->flags.cf;
    }
    void finish() {
        this->gp[eax] = this->gp[edi];
        this->gp[edi] = this->pop(0x389464u);
        this->gp[esi] = this->pop(0x389465u);
        this->gp[ebp] = this->pop(0x389466u);
        this->gp[ebx] = this->pop(0x389467u);
        this->gp[ecx] = this->pop(0x389468u);
        this->ret(0x389469u, 0u);
        this->publish(0x389469u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_sdk_initialize_apu_core::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x389378u, 0x389469u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_sound_sdk_initialize_apu_core_detail
