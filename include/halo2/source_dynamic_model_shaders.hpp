#pragma once
#include "halo2/model.hpp"
#include "halo2/source_model_shader.hpp"
#include <functional>
#include <map>

namespace halo2 {
// Resident shader banks for a caller's already selected geometry. The caller
// supplies the original lighting classification (ordinary default2 or3).
// This service does not select
// an owner, pose, geometry LOD, collector ordering or attachment lifetime.
class SourceDynamicModelShaders {
public:
    // A source model with section-owned inputs (PRT) prepares each section's
    // material independently. The callback retains the selected shader LOD.
    using MaterialPreparer=std::function<bool(Material &,unsigned section)>;
    SourceDynamicModelShaders(const Cache &,RenderModel &,std::uint32_t render_model,
                              unsigned lighting_implementation = 2,
                              std::optional<float> camouflage = {},MaterialPreparer = {});
    std::vector<unsigned> material_slots(unsigned section)const;
    // Vertices remain model-local until the caller composes the actual pose.
    // Attached and first-person callers supply the root's copied collector.
    void select(std::vector<Vertex> &,const SourceModelShaderCollector &,
                const SourceModelShaderView &)const;
    // Apply the identical part/material selection while retaining each
    // expanded source ordinal in parallel. Neither bank may alias the other.
    void select_indexed(std::vector<Vertex>&,std::vector<std::uint32_t>&,
                const SourceModelShaderCollector&,const SourceModelShaderView&)const;
    struct SelectedOrdinals {
        std::span<const std::uint32_t> source;
        std::vector<std::uint32_t> &output;
    };
    // Append selected parts from a retained pose without copying that pose
    // into an intermediate mutable vector. If supplied, the ordinals stay
    // parallel to the vertices. Source spans must not alias output.
    void append_selected(std::vector<Vertex> &output,std::span<const Vertex> source,
                const SourceModelShaderCollector &,const SourceModelShaderView &,
                unsigned material_base = 0,std::optional<SelectedOrdinals> ordinals = {})const;
private:
    friend struct RetainedModelDraws;
    friend struct RetainedForegroundSkin;
    // Resolve shader and material identities once. Bank indices remain valid
    // when an owning model copies or moves its resident shader state.
    using PartIdentity=std::pair<unsigned,unsigned>;
    struct Part {float scale;std::size_t definition,slot_bank;};
    using Parts=std::vector<std::pair<PartIdentity,Part>>;
    Parts parts_;
    std::vector<SourceShaderLodDefinition> definitions_;
    std::vector<std::vector<unsigned>> slots_;
    // Per-view selected slots or NONE, parallel to the sorted resident parts.
    using PartSlots=std::vector<unsigned>;
    PartSlots select_parts(const SourceModelShaderCollector &,const SourceModelShaderView &)const;
    // Selected slot for one vertex; consecutive vertices of a part reuse the
    // previous lookup. A part absent from the model throws.
    struct PartLookup {
        const Parts &parts;
        const PartSlots &slots;
        PartIdentity identity{~0u,~0u};
        unsigned slot{};bool valid{};
        unsigned operator()(const Vertex &);
    };
};
}
