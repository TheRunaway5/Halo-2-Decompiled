#pragma once

#include "physics/runtime/native_tu15_required_owner_policy.hpp"
#include "physics/runtime/native_tu15_solver_hull_facet_search_frame.hpp"
#include "physics/runtime/native_tu15_solver_hull_facet_ring_source_frame.hpp"
#include "physics/runtime/native_tu15_solver_hull_facet_slots_frame.hpp"
#include "physics/runtime/native_tu15_solver_hull_tetrahedron_source_frame.hpp"
#include <cstdlib>

namespace halo2::native_solver_hull_facets {
using Word = std::uint32_t;

template<class Cursor> bool tracing(const Cursor &cursor) {
    return (cursor.first_trace && *cursor.first_trace) || (cursor.second_trace && *cursor.second_trace);
}

// The seed projection uses State::fp and the original SSE operand order.
// Clip and Plane own their floating-point admission at the child call sites.
template<class State> bool admitted(const State &s) {
    if (s.image != SourcePhysicsContactImage::TitleUpdate15 ||
        !native_required_owner_policy_detail::preserves_instruction_policy(s.services)) return false;
    if (!s.services.instruction) return !s.instruction_cursor && !s.observe;
    const auto *cursor = s.live_instruction_cursor();
    return s.literal_service_sites && cursor && s.has_literal_service_sites(*cursor) &&
           !tracing(*cursor) && (!s.observe || cursor->observation_only_stores);
}

// A provider or an observed store can enable tracing or change a mutable
// cursor. Resume at the instruction after the completed access, never at
// function entry. Unrelated exceptions must propagate unmodified.
template<Word Entry, class State, class Call>
Word run(State &s, Call call) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    static const bool reference = std::getenv("HALO2_REFERENCE_HULL_FACETS") != nullptr;
    if (reference || !admitted(s)) return 0;
    struct Resume { const void *owner; Word retired; };
    const auto *stable = s.immutable_cursor.cursor;
    const auto check = [&](State &current, Word pc) {
        if (stable ? tracing(*stable) : !admitted(current)) throw Resume{&s, pc};
    };
    try {
        if constexpr (Entry == 0x314d80u) native_solver_hull_tetrahedron_source_detail::run_seed(s, call, check);
        else if constexpr (Entry == 0x313ab0u) native_solver_hull_tetrahedron_source_detail::run_tetrahedron(s, call, check);
        else if constexpr (Entry == 0x3148e0u) native_solver_hull_facet_visit_detail::run_private_source(s, call, check);
        else if constexpr (Entry == 0x314c40u) native_solver_hull_facet_search_detail::run_private_source(s, call, check);
        else if constexpr (Entry == 0x314cb0u) native_solver_hull_facet_ring_detail::run_private_source(s, call, check);
        else {
            static_assert(Entry == 0x3149b0u);
            native_solver_hull_facet_slots_detail::run_private_source(s, check);
        }
        return 1;
    } catch (const Resume &resume) {
        if (resume.owner != &s) throw;
        return resume.retired;
    }
#else
    (void)s;
    (void)call;
    return 0;
#endif
}
} // namespace halo2::native_solver_hull_facets
