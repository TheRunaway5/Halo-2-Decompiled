#pragma once
// Pure domain logic for TU1.5 Havok BV-tree agent updateShapeCollectionFilter (2F3260).
// Iterates active child agent entries, evaluates the collision filter predicate for each
// child shape, creates/updates child agents when enabled, or cleans up and replaces with
// the null agent (0x30BAD0) when filtered out.
#include <cstdint>

namespace halo2::native_collision_query_bv_tree_update_filter {

namespace globals {
inline constexpr std::uint32_t kNullAgentTarget = 0x30bad0u;
} // namespace globals

inline constexpr std::uint32_t kFrameBytes = 0x124u;
inline constexpr std::uint32_t kEntryStride = 0xcu;
inline constexpr std::uint32_t kCreateAgentTableOff = 0x18cu;
inline constexpr std::uint32_t kVtableGetChildShapeOff = 0x34u;
inline constexpr std::uint32_t kVtableFilterEnabledOff = 0x0u;
inline constexpr std::uint32_t kVtableGetTypeOff = 0x14u;
inline constexpr std::uint32_t kVtableUpdateFilterOff = 0x1cu;
inline constexpr std::uint32_t kVtableCleanupOff = 0x14u;

namespace collision_query_bv_tree_update_filter {
enum class Outcome : unsigned {
    empty_list,
    filtered_already_null,
    filtered_cleaned_up,
    enabled_created_agent,
    enabled_updated_agent,
};

template<class Port>
Outcome run(Port &port) {
    if (!port.prologue_and_check_count()) {
        port.epilogue();
        return Outcome::empty_list;
    }
    Outcome last = Outcome::filtered_already_null;
    bool first = true;
    for (;;) {
        if (!first) {
            port.reload_loop_vars();
        }
        first = false;
        if (port.query_child_and_filter()) {
            if (port.check_agent_is_null_for_enable()) {
                port.create_child_agent();
                last = Outcome::enabled_created_agent;
            } else {
                port.update_existing_agent();
                last = Outcome::enabled_updated_agent;
            }
        } else {
            if (port.cleanup_agent_if_non_null()) {
                last = Outcome::filtered_cleaned_up;
            } else {
                last = Outcome::filtered_already_null;
            }
        }
        if (!port.advance_loop()) break;
    }
    port.epilogue();
    return last;
}
} // namespace collision_query_bv_tree_update_filter

} // namespace halo2::native_collision_query_bv_tree_update_filter
