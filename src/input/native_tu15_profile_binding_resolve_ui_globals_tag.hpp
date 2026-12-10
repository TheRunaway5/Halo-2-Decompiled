#pragma once
// Boundary adapter for UI globals tag resolver, 14AE25
// (native_tu15_profile_binding_resolve_ui_globals_tag_systems.hpp).
// ABI: void () -> eax=tag_definition_ptr_or_0, RET 0.
// HALO2_REFERENCE_PROFILE_BINDING_RESOLVE_UI_GLOBALS_TAG=1 restores the translated body.
// HALO2_VERIFY_PROFILE_BINDING_RESOLVE_UI_GLOBALS_TAG=1 records and replays against reference.
#include "input/native_tu15_profile_binding_resolve_ui_globals_tag_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "input/native_tu15_profile_binding_port.hpp"

namespace halo2::native_profile_binding_resolve_ui_globals_tag_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_profile_binding_resolve_ui_globals_tag;
using Access = logic::profile_binding_resolve_ui_globals_tag::Access;
using Outcome = logic::profile_binding_resolve_ui_globals_tag::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_PROFILE_BINDING_RESOLVE_UI_GLOBALS_TAG"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_PROFILE_BINDING_RESOLVE_UI_GLOBALS_TAG"); return v; }
enum Branch : unsigned {
    missing_globals_or_block,
    unsupported_scenario_type,
    resolved_type0_8c,
    resolved_type1_94,
    resolved_type2_84,
    branch_count,
};
static_assert(unsigned(Outcome::resolved_type2_84) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Profile binding resolve UI globals tag"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x14ae25u, 0x14ae31u, 0x14ae3bu, 0x14ae43u, 0x14ae51u,
    0x14ae5fu, 0x14ae67u, 0x14ae6fu, 0x14ae7au, 0x14ae88u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::tag_definition_read) + 1u);

template<class State, bool PublishInstructions = false>
struct Adapter : native_profile_binding_detail::Port<State, PublishInstructions> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : native_profile_binding_detail::Port<State, PublishInstructions>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    bool zero_eax_and_cmp_nz(std::uint32_t v) {
        this->at(0x14ae2bu);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->at(0x14ae2du);
        this->flags.minus(v, this->gp[eax], 4);
        this->at(0x14ae2fu);
        return !this->flags.zf;
    }
    bool cmp_eax_nz(std::uint32_t v, std::uint32_t site, std::uint32_t branch) {
        if (site) this->at(site);
        this->flags.minus(v, this->gp[eax], 4);
        this->at(branch);
        return !this->flags.zf;
    }
    void zero_ecx() {
        this->at(0x14ae4bu);
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
    }
    bool sub_type_is_zero(std::uint16_t) {
        this->at(0x14ae55u);
        this->gp[edx] = this->flags.minus(this->gp[edx], this->gp[eax], 4);
        this->at(0x14ae57u);
        return this->flags.zf;
    }
    bool dec_type_is_zero(std::uint32_t site) {
        this->at(site);
        this->gp[edx] = this->flags.increment(this->gp[edx], 4, true);
        this->at(site + 1);
        return this->flags.zf;
    }
    bool is_equal32(std::uint32_t a, std::uint32_t b) {
        this->at(0x14ae75u);
        this->flags.minus(a, b, 4);
        this->at(0x14ae78u);
        return this->flags.zf;
    }
    std::uint32_t tag_index_offset(std::uint32_t handle) {
        this->at(0x14ae7fu);
        this->gp[ecx] = this->flags.logic(handle & 0xffffu, 4);
        this->at(0x14ae85u);
        this->gp[ecx] = this->flags.shift(this->gp[ecx], 4u, 4);
        return this->gp[ecx];
    }
    void finish() {
        this->ret(0x14ae8cu, 0u);
        this->publish(0x14ae8cu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case map_header_read: this->gp[edx] = v; break;
        case scenario_type_read:
            this->gp[edx] = std::uint32_t(std::int32_t(std::int16_t(std::uint16_t(v))));
            break;
        case scenario_meta_read:
        case ui_block_read:
        case type0_handle_read:
        case type1_handle_read:
        case type2_handle_read: this->gp[ecx] = v; break;
        case tag_instances_read:
        case tag_definition_read: this->gp[eax] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::profile_binding_resolve_ui_globals_tag::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State>
void run_native(State &s) {
    Adapter<State, true> owner(s, nullptr, nullptr);
    owner.run();
}

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x14ae25u, 0x14ae8cu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State>(v, c, t);
        });
}
} // namespace halo2::native_profile_binding_resolve_ui_globals_tag_detail
