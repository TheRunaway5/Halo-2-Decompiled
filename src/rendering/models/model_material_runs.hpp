#pragma once
#include "halo2/cache.hpp"
#include "../renderer/frame_geometry_runs.hpp"
#include <span>
#include <vector>

namespace halo2 {
// Owned by one immutable selected vertex bank. Keep only transitions, in
// the same order (including disjoint repeats) as the scalar material scan.
class ModelMaterialRuns {
    // A new pose of the same immutable selection can copy the runs and
    // bind them to its own vertex bank before publishing it.
    friend struct RetainedModelDraws;
    std::vector<unsigned> materials_;
    std::vector<detail::FrameGeometryRun> geometry_;
    std::span<const Vertex> bank_;
public:
    void append(unsigned material) {
        if(material!=(materials_.empty()?~0u:materials_.back()))materials_.push_back(material);
    }
    void publish(std::span<const Vertex> bank) {
        // Material transitions alone cannot establish a draw boundary.
        // Capture lightmap, cluster, section and part transitions as well.
        bank_={};
        geometry_.clear();
        detail::append_geometry_runs(geometry_,bank);
        bank_=bank;
    }
    bool append_geometry(std::span<const Vertex> vertices,std::vector<detail::FrameGeometryRun>& runs,
                         bool depth_owner) const {
        if(vertices.data()!=bank_.data() || vertices.size()!=bank_.size() || geometry_.empty())return false;
        // Validate the original bank even when a later hologram or depth
        // owner will substitute a different stream. Each run has one cluster.
        if(depth_owner)for(const auto& run:geometry_)if(vertices[run.first].bsp_cluster!=-1)
            throw FormatError("source world depth owner object collides with BSP identity");
        // Grouping sorts the caller's private copy. Other views can retain
        // the immutable authored order concurrently.
        runs.insert(runs.end(),geometry_.begin(),geometry_.end());
        return true;
    }
    std::span<const unsigned> for_vertices(std::span<const Vertex> vertices)const {
        if(vertices.data()!=bank_.data() || vertices.size()!=bank_.size())return {};
        return materials_;
    }
};
}
