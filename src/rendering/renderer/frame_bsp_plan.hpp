#pragma once

#include "halo2/source_bsp_resident_plan.hpp"
#include <algorithm>

namespace halo2::detail {

// One view of the renderer's immutable resident atlas. Reset on scene reload.
// The merged plan owns its BSP overrides. Object tokens are only offsets into
// the current frame, so a different pose or backing allocation is safe when
// every vertex still belongs to the same draw.
class FrameBspPlan {
    SourceBspMergedDrawPlan plan_;
    const SourceBspResidentPlan* resident_{};
    std::vector<SourceBspPartBinding> bindings_;
    unsigned materials_{},lightmaps_{};
    bool borrowed_{};

    bool matching_objects(std::span<const Vertex> objects)const {
        if(objects.size()!=plan_.borrowed_object_vertices)return false;
        if(objects.empty())return true;
        const auto matches=[&](const SourceBspDrawKey& key,unsigned first,unsigned count) {
            for(const auto& v:objects.subspan(first,count))
                if(SourceBspDrawKey{v.material,v.lightmap,v.bsp_cluster,v.source_section,v.source_part}!=key)
                    return false;
            return true;
        };
        for(const auto& draw:plan_.draws) {
            if(draw.storage==SourceBspVertexStorage::objects) {
                if(!matches(draw.key,draw.first,draw.count))return false;
            } else if(draw.storage==SourceBspVertexStorage::object_runs) {
                for(const auto& run:std::span{plan_.borrowed_runs}.subspan(draw.first,draw.run_count))
                    if(!matches(draw.key,run.first,run.count))return false;
            }
        }
        return true;
    }
public:
    const SourceBspMergedDrawPlan& plan()const {return plan_;}
    bool prepare(const SourceBspResidentPlan& resident,std::span<const SourceBspPartBinding> bindings,
                 std::span<const Vertex> objects,unsigned materials,unsigned lightmaps,bool borrow_objects) {
        if(resident_==&resident && materials_==materials && lightmaps_==lightmaps && borrowed_==borrow_objects &&
           std::ranges::equal(bindings_,bindings,[](const auto& a,const auto& b) {
               return a.material==b.material && a.stipple==b.stipple;
           }) && matching_objects(objects))return true;

        // Never publish a partially rebuilt plan, including after an invalid
        // material. A collision between an object and a BSP key copies object
        // bytes into the dynamic bank and must rebuild even for identical keys.
        resident_=nullptr;
        resident.merge_into(plan_,bindings,objects,materials,lightmaps,0,0,borrow_objects);
        if(plan_.borrowed_object_vertices==objects.size()) {
            bindings_.assign(bindings.begin(),bindings.end());
            materials_=materials;lightmaps_=lightmaps;borrowed_=borrow_objects;
            resident_=&resident;
        }
        return false;
    }
};

} // namespace halo2::detail
