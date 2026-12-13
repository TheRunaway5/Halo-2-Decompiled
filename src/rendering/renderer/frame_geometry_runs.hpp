#pragma once

#include "halo2/cache.hpp"
#include <algorithm>
#include <ranges>
#include <span>
#include <tuple>
#include <vector>

namespace halo2::detail {

using FrameDrawKey=std::tuple<std::uint32_t,std::uint32_t,int,std::uint32_t,std::uint32_t>;
inline FrameDrawKey frame_draw_key(const Vertex& vertex) {
    return {vertex.material,vertex.lightmap,vertex.bsp_cluster,vertex.source_section,vertex.source_part};
}

// Offsets refer to a single immutable input bank in this frame. Keep the
// original spans intact for skinning, byte sharing and upload diagnostics.
struct FrameGeometryRun {
    std::size_t first,count;
};

inline void append_geometry_runs(std::vector<FrameGeometryRun>& runs,std::span<const Vertex> vertices,
                                 bool depth_owner=false) {
    for(std::size_t i=0;i<vertices.size();) {
        const auto key=frame_draw_key(vertices[i]);
        // A change of BSP identity always starts a new run. Check the raw
        // owner bank here even if a hologram later replaces its vertices.
        if(depth_owner && vertices[i].bsp_cluster!=-1)
            throw FormatError("source world depth owner object collides with BSP identity");
        auto end=i+1;
        while(end<vertices.size() && frame_draw_key(vertices[end])==key)++end;
        runs.push_back({i,end-i});
        i=end;
    }
}

template<class Emit>
void group_geometry_runs(std::span<FrameGeometryRun> runs,std::span<const Vertex> vertices,
                         std::size_t materials,std::size_t lightmaps,Emit emit) {
    const auto key_of=[&](const auto& run){return frame_draw_key(vertices[run.first]);};
    for(const auto& run:runs) {
        const auto& v=vertices[run.first];
        if(v.material>=materials || v.lightmap>=lightmaps)
            throw std::runtime_error("invalid dynamic material/lightmap index");
    }
    // Match the original ordered key map, then input order within each key.
    std::sort(runs.begin(),runs.end(),[&](const auto& a,const auto& b) {
        const auto ak=key_of(a),bk=key_of(b);
        return ak==bk?a.first<b.first:ak<bk;
    });
    while(!runs.empty()) {
        const auto key=key_of(runs.front());
        std::size_t end=1,count=runs.front().count;
        while(end<runs.size() && key_of(runs[end])==key)count+=runs[end++].count;
        const auto parts=runs.first(end) | std::views::transform([&](const FrameGeometryRun& run) {
            return vertices.subspan(run.first,run.count);
        });
        emit(key,std::uint32_t(count),parts);
        runs=runs.subspan(end);
    }
}

} // namespace halo2::detail
