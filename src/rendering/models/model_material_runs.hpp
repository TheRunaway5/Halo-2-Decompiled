#pragma once
#include "halo2/cache.hpp"
#include <span>
#include <vector>

namespace halo2 {
// Owned by one immutable selected vertex bank. Keep only transitions, in
// the same order (including disjoint repeats) as the scalar material scan.
class ModelMaterialRuns {
    std::vector<unsigned> materials_;
    std::span<const Vertex> bank_;
public:
    void append(unsigned material) {
        if(material!=(materials_.empty()?~0u:materials_.back()))materials_.push_back(material);
    }
    void publish(std::span<const Vertex> bank) {bank_=bank;}
    std::span<const unsigned> for_vertices(std::span<const Vertex> vertices)const {
        if(vertices.data()!=bank_.data() || vertices.size()!=bank_.size())return {};
        return materials_;
    }
};
}
