#pragma once
#include "halo2/physics_contact_record.hpp"

namespace halo2::detail {
struct MaterialPrefix {
    std::uint32_t next{},accepted{},class_rejected{},post_rejected{},shader{};
    unsigned shader_hits{};
    std::uint32_t candidates()const{return accepted+class_rejected+post_rejected;}
};
// The 3BAA0 caller owns a native write lease, ordinary disjoint command
// records and a preflighted stack/output. Stop before any residual callback.
MaterialPrefix select_material_prefix(SourcePhysicsContactMemory&,std::span<const std::byte> records,
    std::uint32_t first,std::uint32_t stack,std::uint32_t category,std::uint32_t layer);
}
