#pragma once
// Boundary adapter for Xbox XGetLanguage query, 33A4A6
// (native_tu15_xbox_get_language_systems.hpp).
// ABI: void(void) -> EAX = xbox_language (RET 0); calls direct run_2e101c.
// HALO2_REFERENCE_XBOX_GET_LANGUAGE=1 restores the translated body.
// HALO2_VERIFY_XBOX_GET_LANGUAGE=1 records the native run and replays
// the unmodified translated body against it.
#include "assets/native_tu15_xbox_get_language_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_crt_stack_store.hpp"

namespace halo2::native_xbox_get_language_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_xbox_get_language;
using Access = logic::xbox_get_language::Access;
using Outcome = logic::xbox_get_language::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_XBOX_GET_LANGUAGE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_XBOX_GET_LANGUAGE"); return v; }
enum Branch : unsigned { query_failed, language_in_range, language_fallback_default, branch_count };
static_assert(unsigned(Outcome::language_fallback_default) == Branch::language_fallback_default);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Xbox get language"}; return v; }

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class QueryChild>
void run(State& state, QueryChild query) {
    constexpr auto offset = Image == SourcePhysicsContactImage::MapPack11 ? 0x3b7cu : 0u;
    constexpr auto pc = [](std::uint32_t site) { return site - offset; };
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto& g = port.gp;
    auto& flags = port.flags;
    const auto push = [&](std::uint32_t site, std::uint32_t value) {
        port.at(pc(site));
        native_crt_stack::push(state, pc(site), value);
    };
    const auto push_register = [&](std::uint32_t site, unsigned reg) {
        port.at(pc(site));
        native_crt_stack::push(state, pc(site), g[reg]);
    };
    const auto leave = [&](std::uint32_t site, std::uint32_t ret) {
        port.at(pc(site));
        const auto frame = g[ebp];
        g[ebp] = physics_step_detail::r(state.memory, frame);
        g[esp] = frame + 4u;
        port.ret(pc(ret), 0);
    };

    push_register(0x33a4a6u, ebp);
    port.at(pc(0x33a4a7u)); g[ebp] = g[esp];
    push_register(0x33a4a9u, ecx);
    push_register(0x33a4aau, ecx);
    push(0x33a4abu, 0);
    push(0x33a4adu, logic::value_buffer_bytes);
    port.at(pc(0x33a4afu)); g[eax] = g[ebp] - 4u;
    push_register(0x33a4b2u, eax);
    port.at(pc(0x33a4b3u)); g[eax] = g[ebp] - 8u;
    push_register(0x33a4b6u, eax);
    push(0x33a4b7u, logic::setting_id_language);
    push(0x33a4b9u, pc(0x33a4beu));
    query(state);
    port.at(pc(0x33a4beu)); flags.logic(g[eax], 4);
    port.at(pc(0x33a4c0u));
    if (flags.sf != flags.of) {
        port.at(pc(0x33a4cfu)); g[eax] = flags.logic(0, 4);
    } else {
        port.at(pc(0x33a4c2u)); g[eax] = physics_step_detail::r(state.memory, g[ebp] - 4u);
        port.at(pc(0x33a4c5u)); flags.minus(g[eax], logic::max_valid_language, 4);
        port.at(pc(0x33a4c8u));
        if (!flags.cf && !flags.zf) {
            port.at(pc(0x33a4cau)); g[eax] = flags.logic(0, 4);
            port.at(pc(0x33a4ccu)); g[eax] = flags.increment(g[eax], 4, false);
            leave(0x33a4cdu, 0x33a4ceu);
            return;
        }
    }
    leave(0x33a4d1u, 0x33a4d2u);
}

template<class State, class QueryChild> struct Adapter : Port<State> {
    QueryChild &query_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, QueryChild &qc)
        : Port<State>(s, c, t, {}), query_child(qc) {}

    std::uint32_t instruction(Access, std::uint32_t) const { return 0x33a4c2u; }

    void enter_and_prepare_locals() {
        auto &gp = this->gp;
        this->push(0x33a4a6u, gp[ebp]);
        gp[ebp] = gp[esp];
        this->push(0x33a4a9u, gp[ecx]);
        this->push(0x33a4aau, gp[ecx]);
    }

    std::uint32_t call_nv_query() {
        auto &gp = this->gp;
        this->push(0x33a4abu, 0u);
        this->push(0x33a4adu, logic::value_buffer_bytes);
        gp[eax] = gp[ebp] + 0xfffffffcu;
        this->push(0x33a4b2u, gp[eax]);
        gp[eax] = gp[ebp] + 0xfffffff8u;
        this->push(0x33a4b6u, gp[eax]);
        this->push(0x33a4b7u, logic::setting_id_language);
        this->call(0x33a4b9u, 0x33a4beu, logic::nv_query_target, query_child);
        return gp[eax];
    }

    bool status_failed(std::uint32_t status) {
        this->flags.logic(status & status, 4);
        return this->flags.sf != this->flags.of;
    }

    std::uint32_t value_local_addr() const { return this->gp[ebp] + 0xfffffffcu; }

    bool language_in_range(std::uint32_t lang) {
        this->flags.minus(lang, logic::max_valid_language, 4);
        return this->flags.cf || this->flags.zf;
    }

    void finish_fallback() {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(gp[eax] ^ gp[eax], 4);
        gp[eax] = this->flags.increment(gp[eax], 4, false);
        gp[esp] = gp[ebp];
        gp[ebp] = this->pop(0x33a4cdu);
        this->ret(0x33a4ceu, 0u);
        this->publish(0x33a4ceu);
    }

    void finish_failed() {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(gp[eax] ^ gp[eax], 4);
        gp[esp] = gp[ebp];
        gp[ebp] = this->pop(0x33a4d1u);
        this->ret(0x33a4d2u, 0u);
        this->publish(0x33a4d2u);
    }

    void finish_in_range() {
        auto &gp = this->gp;
        gp[esp] = gp[ebp];
        gp[ebp] = this->pop(0x33a4d1u);
        this->ret(0x33a4d2u, 0u);
        this->publish(0x33a4d2u);
    }

    void loaded(Access, std::uint32_t, std::uint32_t v) { this->gp[eax] = v; }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::xbox_get_language::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class QueryChild>
bool bridge(State &s, Reference reference, QueryChild query_child) {
    return run_owner(s, 0x33a4a6u, 0x33a4d2u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, QueryChild>(v, c, t, query_child);
        });
}
} // namespace halo2::native_xbox_get_language_detail
