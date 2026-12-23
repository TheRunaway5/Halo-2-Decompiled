#pragma once
#include "halo2/source_object_admission.hpp"
#include <map>

namespace halo2 {
// Current object data-array header and the two literal source cluster-list
// head/data-array pairs. The caller selects the correct title-update globals.
struct SourceObjectAdmissionMemory {
    std::uint32_t objects{},collidable_heads{},collidable_entries{},
        noncollidable_heads{},noncollidable_entries{};
    std::function<std::span<const std::byte>(std::uint32_t,std::size_t)> read;
    // Only a synchronous owner whose spans remain immutable and valid
    // through every subsequent read can defer walking the cluster links.
    bool retained_immutable_views{};
};
// Read-only admission over current original-layout banks. Retains actual head
// links, orphan entries and full salted handles; no re-registration or sorted
// scene reconstruction. Query lifetime/epoch and rendering remain caller owned.
SourceObjectAdmission source_object_admission_memory(const SourcePortalVisibilitySet&,
    const SourceObjectAdmissionMemory&,const SourceObjectAdmissionInput&,
    std::span<const std::array<std::uint32_t,4>> prior_associations={});
namespace detail {
struct RetainedObjectClusterLists {
    std::span<const std::byte> heads,entries;
};
// The reader checked the declared 0xAC body size and proved access
// through the last required byte at offset 0xAA. The range expires at
// the end of this synchronous admission, before any bank can be rebound.
struct RetainedObjectBounds {
    std::uint32_t full_handle;
    const std::byte *body;
};
SourceObjectAdmission admit_retained_object_lists(const SourcePortalVisibilitySet&,
    RetainedObjectClusterLists,RetainedObjectClusterLists,
    std::span<const RetainedObjectBounds>,const SourceObjectAdmissionInput&,
    std::span<const std::array<std::uint32_t,4>> prior);
}
using SourceObjectClusterMemberships=std::map<std::uint32_t,std::vector<std::int16_t>>;
// Read actual linked entries in both pools, including orphan entries after
// reference allocation failure. Empty membership means no source registration;
// object+60 alone cannot establish this. No source state is changed.
SourceObjectClusterMemberships source_object_cluster_memberships(
    const SourceObjectAdmissionMemory&,std::size_t cluster_count);
}
