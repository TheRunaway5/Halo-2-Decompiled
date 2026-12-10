#pragma once
// Boundary adapter for UI strings tag resolver, 14AE8D
// (native_tu15_profile_binding_resolve_ui_strings_tag_systems.hpp).
// ABI: void () -> eax=strings_tag_def_or_0, RET 0. Direct child: 14AE25.
// HALO2_REFERENCE_PROFILE_BINDING_RESOLVE_UI_STRINGS_TAG=1 restores the translated body.
// HALO2_VERIFY_PROFILE_BINDING_RESOLVE_UI_STRINGS_TAG=1 records and replays against reference.
#include "input/native_tu15_profile_binding_resolve_ui_strings_tag_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "input/native_tu15_profile_binding_port.hpp"

namespace halo2::native_profile_binding_resolve_ui_strings_tag_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_profile_binding_resolve_ui_strings_tag;
using Access = logic::profile_binding_resolve_ui_strings_tag::Access;
using Outcome = logic::profile_binding_resolve_ui_strings_tag::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_PROFILE_BINDING_RESOLVE_UI_STRINGS_TAG"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_PROFILE_BINDING_RESOLVE_UI_STRINGS_TAG"); return v; }
enum Branch : unsigned { no_globals_tag, invalid_string_handle, resolved_strings_tag, branch_count };
static_assert(unsigned(Outcome::resolved_strings_tag) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Profile binding resolve UI strings tag"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x14ae99u, 0x14aea1u, 0x14aeafu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::strings_definition_read) + 1u);

template<class State, class GlobalsChild, bool PublishInstructions = false>
struct Adapter : native_profile_binding_detail::Port<State, PublishInstructions> {
    GlobalsChild &globals_child;

    Adapter(State &s, std::uint32_t *c, Trace<State> *t, GlobalsChild &gc)
        : native_profile_binding_detail::Port<State, PublishInstructions>(s, c, t, {}), globals_child(gc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    void push_esi_and_zero() {
        this->push(0x14ae8du, this->gp[esi]);
        this->at(0x14ae8eu);
        this->gp[esi] = this->flags.logic(this->gp[esi] ^ this->gp[esi], 4);
    }
    std::uint32_t call_resolve_globals(std::uint32_t target) {
        this->call(0x14ae90u, 0x14ae95u, target, globals_child);
        return this->gp[eax];
    }
    bool is_nonzero32(std::uint32_t v) {
        this->at(0x14ae95u);
        this->flags.logic(v & v, 4);
        this->at(0x14ae97u);
        return !this->flags.zf;
    }
    bool is_equal32(std::uint32_t a, std::uint32_t b) {
        this->at(0x14ae9cu);
        this->flags.minus(a, b, 4);
        this->at(0x14ae9fu);
        return this->flags.zf;
    }
    std::uint32_t tag_index_offset(std::uint32_t handle) {
        this->at(0x14aea7u);
        this->gp[eax] = this->flags.logic(handle & 0xffffu, 4);
        this->at(0x14aeacu);
        this->gp[eax] = this->flags.shift(this->gp[eax], 4u, 4);
        return this->gp[eax];
    }
    void finish(std::uint32_t result) {
        this->at(0x14aeb3u);
        this->gp[eax] = result;
        this->gp[esi] = this->pop(0x14aeb5u);
        this->ret(0x14aeb6u, 0u);
        this->publish(0x14aeb6u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case strings_handle_read: this->gp[eax] = v; break;
        case tag_instances_read: this->gp[ecx] = v; break;
        case strings_definition_read: this->gp[esi] = v; break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::profile_binding_resolve_ui_strings_tag::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class GlobalsChild>
void run_native(State &s, GlobalsChild globals_child) {
    Adapter<State, GlobalsChild, true> owner(s, nullptr, nullptr, globals_child);
    owner.run();
}

template<class State, class Reference, class GlobalsChild>
bool bridge(State &s, Reference reference, GlobalsChild globals_child) {
    return run_owner(s, 0x14ae8du, 0x14aeb6u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, GlobalsChild>(v, c, t, globals_child);
        });
}
} // namespace halo2::native_profile_binding_resolve_ui_strings_tag_detail
