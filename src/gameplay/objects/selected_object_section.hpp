#pragma once
#include "rendering/models/model_world_pose_cache.hpp"
#include "rendering/models/model_material_runs.hpp"
#include <algorithm>
#include <limits>
#include <memory>
#include <optional>

namespace halo2 {
struct SelectedObjectSection {
    std::vector<Vertex> vertices;
    std::vector<std::uint32_t> ordinals;
    bool ordinary_lighting{},prt_lighting{};
    ModelMaterialRuns material_runs;
};

// Collect the result of the current view's shader decisions in draw order.
// A section can contain several disjoint runs of the same material.
struct ObjectSectionPlan {
    struct Run {
        std::size_t first,count;
        unsigned material;
        bool operator==(const Run&)const=default;
    };
    std::vector<Run> runs;
    bool ordinary{},prt{};
    std::optional<unsigned> stipple;
    bool operator==(const ObjectSectionPlan&)const=default;

    SelectedObjectSection gather(std::span<const Vertex> pose)const {
        std::size_t size=0;
        for(const auto& run:runs) {
            if(run.first>pose.size() || run.count>pose.size()-run.first ||
               run.count>std::numeric_limits<std::size_t>::max()-size)
                throw FormatError("Selected object section exceeds its WORLD pose");
            size+=run.count;
        }
        SelectedObjectSection result;
        result.ordinary_lighting=ordinary;result.prt_lighting=prt;
        result.vertices.reserve(size);result.ordinals.reserve(size);
        for(const auto& run:runs) {
            const auto source=pose.subspan(run.first,run.count);
            const auto first=result.vertices.size();
            result.vertices.insert(result.vertices.end(),source.begin(),source.end());
            if(run.count)result.material_runs.append(run.material);
            for(std::size_t n=0;n<run.count;++n) {
                auto& vertex=result.vertices[first+n];vertex.material=run.material;
                if(stipple)vertex.source_stipple_level=*stipple;
                result.ordinals.push_back(std::uint32_t(run.first+n));
            }
        }
        result.material_runs.publish(result.vertices);
        return result;
    }
};

// One cache per resident object. The complete WORLD producer has already
// checked its node bytes and arithmetic effects before returning this pose.
// Old views and presentation checkpoints can independently own a selection.
class SelectedObjectSections {
    struct Entry {
        const ModelWorldPoseCache* owner;
        std::uint64_t publication;
        unsigned lod,section;
        ObjectSectionPlan plan;
        std::shared_ptr<const SelectedObjectSection> result;
        bool used;
    };
    std::vector<Entry> entries_;
public:
    void begin_frame() {
        std::erase_if(entries_,[](const auto& e){return !e.used;});
        for(auto& entry:entries_)entry.used=false;
    }
    std::shared_ptr<const SelectedObjectSection> select(const ModelWorldPoseCache* owner,
        unsigned lod,unsigned section,std::span<const Vertex> pose,ObjectSectionPlan plan) {
        static const bool reference=[] {
            const auto* p=std::getenv("HALO2_REFERENCE_FRESH_OBJECT_SECTIONS");return p && *p;
        }();
        if(reference || !owner || !owner->publication())
            return std::make_shared<SelectedObjectSection>(plan.gather(pose));
        const auto found=std::find_if(entries_.begin(),entries_.end(),[&](const auto& entry) {
            return entry.lod==lod && entry.section==section;
        });
        if(found!=entries_.end() && found->owner==owner &&
           found->publication==owner->publication() && found->plan==plan) {
            found->used=true;return found->result;
        }
        auto result=std::make_shared<SelectedObjectSection>(plan.gather(pose));
        Entry fresh{owner,owner->publication(),lod,section,std::move(plan),result,true};
        if(found==entries_.end())entries_.push_back(std::move(fresh));
        else *found=std::move(fresh);
        return result;
    }
};
}
