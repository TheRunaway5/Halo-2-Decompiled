#pragma once
#include "halo2/model_skin_submission.hpp"
#include "rendering/renderer/frame_geometry_runs.hpp"

namespace halo2 {
// A retained pair publishes its own immutable vertex storage and the draw
// runs derived from that storage. The two source owners remain independent,
// so the next pose can still update each palette after the frame retires.
class RetainedForegroundLayout {
    friend struct RetainedForegroundPair;
    std::weak_ptr<const ModelSkinGeometry> arms_,gun_;
    std::vector<Vertex> vertices_;
    std::vector<detail::FrameGeometryRun> runs_;

    RetainedForegroundLayout(const std::shared_ptr<const ModelSkinGeometry> &arms,
                             const std::shared_ptr<const ModelSkinGeometry> &gun)
        : arms_(arms),gun_(gun) {
        vertices_.reserve(arms->vertices.size()+gun->vertices.size());
        vertices_.assign(arms->vertices.begin(),arms->vertices.end());
        vertices_.insert(vertices_.end(),gun->vertices.begin(),gun->vertices.end());
        // A run may straddle the join. Grouping each owner separately would
        // change the parts handed to the skin planner.
        detail::append_geometry_runs(runs_,vertices_);
    }
    RetainedForegroundLayout(const RetainedForegroundLayout&)=delete;
    bool same_owners(const std::shared_ptr<const ModelSkinGeometry> &arms,
                     const std::shared_ptr<const ModelSkinGeometry> &gun)const {
        // Check both the control block and the aliased object address.
        return !arms_.owner_before(arms) && !arms.owner_before(arms_) && arms_.lock()==arms &&
               !gun_.owner_before(gun) && !gun.owner_before(gun_) && gun_.lock()==gun;
    }
public:
    bool matches(std::span<const Vertex> vertices,std::span<const ModelSkinSubmission> draws)const {
        return draws.size()==2 && draws[0].foreground_layout.get()==this &&
            draws[1].foreground_layout.get()==this && vertices.data()==vertices_.data() &&
            vertices.size()==vertices_.size() && !draws[0].first &&
            draws[0].geometry && draws[1].geometry &&
            draws[1].first==draws[0].geometry->vertices.size() &&
            same_owners(draws[0].geometry,draws[1].geometry);
    }
    std::span<const detail::FrameGeometryRun> runs()const{return runs_;}
};
}
