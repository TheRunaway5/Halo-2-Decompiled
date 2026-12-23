#pragma once
#include <cstddef>
#include <cstdlib>
#include <span>

namespace halo2 {
// A scene appends a block of resident materials in owner order. Keep row
// numbers, never live handles or pointers. A fork can change its active
// objects and a campaign transfer can rebase the whole block.
class SceneMaterialRows {
    bool dense_{};
public:
    template<class Slots> void bind(const Slots& slots) {
        dense_=false;
        if(const auto *p=std::getenv("HALO2_REFERENCE_SCENE_MATERIAL_WALKS");p && *p)return;
        for(std::size_t n=0;n<slots.size();++n)
            if(slots[n].material<slots.front().material ||
               slots[n].material-slots.front().material!=n)return;
        dense_=true;
    }

    template<class Slots,class Rows>
    auto candidates(unsigned material,const Slots& slots,const Rows& rows) const {
        const auto all=std::span{rows};
        // Sparse and shared ranges keep the first matching live owner.
        if(!dense_)return all;
        if(slots.empty() || material<slots.front().material)return all.first(0);
        const auto offset=material-slots.front().material;
        if(offset>=slots.size())return all.first(0);
        return all.subspan(slots[offset].row,1);
    }
};
} // namespace halo2
