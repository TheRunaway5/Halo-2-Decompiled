#pragma once
// Boundary adapter for profile binding localized string lookup, 23CBF2
// (native_tu15_profile_binding_lookup_localized_string_systems.hpp).
// ABI: eax=string_id, esi=out_utf16* -> void, RET 0.
// Direct child: 14AE8D. Routed child: 1A9D90.
// HALO2_REFERENCE_PROFILE_BINDING_LOOKUP_LOCALIZED_STRING=1 restores the translated body.
// HALO2_VERIFY_PROFILE_BINDING_LOOKUP_LOCALIZED_STRING=1 records and replays against reference.
#include "input/native_tu15_profile_binding_lookup_localized_string_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "input/native_tu15_profile_binding_port.hpp"

namespace halo2::native_profile_binding_lookup_localized_string_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_profile_binding_lookup_localized_string;
using Access = logic::profile_binding_lookup_localized_string::Access;
using Outcome = logic::profile_binding_lookup_localized_string::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_PROFILE_BINDING_LOOKUP_LOCALIZED_STRING"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_PROFILE_BINDING_LOOKUP_LOCALIZED_STRING"); return v; }
enum Branch : unsigned {
    invalid_input_id,
    no_strings_tag,
    invalid_list_datum,
    fetched_string,
    branch_count,
};
static_assert(unsigned(Outcome::fetched_string) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Profile binding lookup localized string"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x23cbf2u, 0x23cbf2u, 0x23cc07u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::string_list_datum_read) + 1u);

template<class State, class StringsChild, class Route, bool PublishInstructions = false>
struct Adapter : native_profile_binding_detail::Port<State, PublishInstructions> {
    StringsChild &strings_child;
    Route &route;

    Adapter(State &s, std::uint32_t *c, Trace<State> *t, StringsChild &sc, Route &rt)
        : native_profile_binding_detail::Port<State, PublishInstructions>(s, c, t, {}), strings_child(sc), route(rt) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esi_val() const { return this->gp[esi]; }

    std::uint16_t zero_u16(std::uint16_t v) {
        return std::uint16_t(this->flags.logic(std::uint32_t(v) & 0u, 2));
    }
    std::uint32_t push_edi_and_save_id() {
        this->push(0x23cbf6u, this->gp[edi]);
        this->at(0x23cbf7u);
        this->gp[edi] = this->gp[eax];
        return this->gp[edi];
    }
    bool is_equal32(std::uint32_t a, std::uint32_t b, std::uint32_t site) {
        this->at(site);
        this->flags.minus(a, b, 4);
        this->at(site + 3);
        return this->flags.zf;
    }
    std::uint32_t call_resolve_strings(std::uint32_t target) {
        this->call(0x23cbfeu, 0x23cc03u, target, strings_child);
        return this->gp[eax];
    }
    bool is_nonzero32(std::uint32_t v) {
        this->at(0x23cc03u);
        this->flags.logic(v & v, 4);
        this->at(0x23cc05u);
        return !this->flags.zf;
    }
    void call_fetch_string(std::uint32_t dst, std::uint32_t target) {
        this->push(0x23cc12u, dst);
        this->call_routed(route, 0x23cc13u, 0x23cc18u, target);
    }
    void store(std::uint32_t pc, std::uint32_t address, unsigned width, std::uint32_t value) {
        this->store_after_read(pc, address, width, value);
    }
    void finish() {
        this->gp[edi] = this->pop(0x23cc18u);
        this->ret(0x23cc19u, 0u);
        this->publish(0x23cc19u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::string_list_datum_read) this->gp[eax] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::profile_binding_lookup_localized_string::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class StringsChild, class Route>
void run_native(State &s, StringsChild strings_child, Route route) {
    Adapter<State, StringsChild, Route, true> owner(s, nullptr, nullptr, strings_child, route);
    owner.run();
}

template<class State, class Reference, class StringsChild, class Route>
bool bridge(State &s, Reference reference, StringsChild strings_child, Route route) {
    return run_owner(s, 0x23cbf2u, 0x23cc19u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, StringsChild, Route>(v, c, t, strings_child, route);
        });
}
} // namespace halo2::native_profile_binding_lookup_localized_string_detail
