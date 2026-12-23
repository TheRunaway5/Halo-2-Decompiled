#pragma once
#include "halo2/cache.hpp"
#include <algorithm>
#include <cstdlib>
#include <map>
#include <span>
#include <utility>
#include <vector>

namespace halo2 {
inline bool reference_view_section_bindings() {
    static const bool enabled=[] {
        const auto* p=std::getenv("HALO2_REFERENCE_VIEW_SECTION_BINDINGS");return p && *p;
    }();
    return enabled;
}

// The resident SCEN bank fixes which shader record each vertex run uses.
// Material choices still belong to one current view and one section.
class SceneryViewBindings {
    using Key=std::pair<unsigned,unsigned>;
    std::map<Key,unsigned> by_key_;
    std::span<const unsigned> slots_;
    unsigned section_;
    bool reference_;
public:
    struct ShaderPart {
        unsigned section{},part{},material{};float scale=1;std::uint32_t shader{};
        std::size_t first_binding{};
    };
    struct PartRun {
        unsigned section,part;std::size_t first,count;
        unsigned uniform_material;
        std::size_t binding=std::dynamic_extent;
    };
    static void index(std::span<ShaderPart> parts,std::span<PartRun> runs) {
        std::map<Key,std::size_t> first;
        for(std::size_t i=0;i<parts.size();++i) {
            auto& part=parts[i];
            part.first_binding=first.try_emplace({part.section,part.part},i).first->second;
        }
        for(auto& run:runs) {
            const auto it=first.find({run.section,run.part});
            run.binding=it==first.end()?std::dynamic_extent:it->second;
        }
    }
    template<class Select>
    SceneryViewBindings(std::vector<unsigned>& scratch,std::span<const ShaderPart> parts,
        unsigned section,Select select,bool reference=reference_view_section_bindings()):
        section_(section),reference_(reference) {
        if(reference_) {
            for(const auto& part:parts)if(part.section==section)
                by_key_.emplace(Key{part.section,part.part},select(part));
            return;
        }
        scratch.resize(parts.size());
        // Evaluate all matching records, including duplicates, in source order.
        // Each run indexes the first matching record, like map::emplace.
        for(std::size_t i=0;i<parts.size();++i)
            if(parts[i].section==section)scratch[i]=select(parts[i]);
        slots_=scratch;
    }
    unsigned material(const PartRun& run)const {
        if(!reference_) {
            if(run.section==section_ && run.binding<slots_.size())return slots_[run.binding];
        } else if(const auto it=by_key_.find({run.section,run.part});it!=by_key_.end())return it->second;
        throw FormatError("Native SCEN vertex lost its actual shader part");
    }
};

// MACH and BLOC allocate ordinary and PRT material slots separately, then
// store !is_prt alongside each shader LOD's material. Rebasing translates
// both banks together. Only the current run's selected LOD contributes.
inline bool view_section_uses_prt(bool ordinary,unsigned material,const auto& slots,
                                  bool reference=reference_view_section_bindings()) {
    if(!reference)return !ordinary;
    return std::any_of(slots.begin(),slots.end(),[&](const auto& slot){return slot.material==material && slot.prt;});
}
}
