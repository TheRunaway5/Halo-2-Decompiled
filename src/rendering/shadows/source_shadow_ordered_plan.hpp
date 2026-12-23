#pragma once

#include "halo2/source_effect_light_opaque.hpp"
#include <algorithm>
#include <array>
#include <cstdlib>
#include <memory>
#include <mutex>
#include <optional>
#include <vector>

namespace halo2::detail {

// Only immutable entries of a SourceShadowScene can be borrowed across
// displays. A plan never owns a native address, palette, command bank,
// animation result or completed binding. Each incoming phase still supplies
// the actual descriptor order, admitted units, overrides and owner handles.
template<class Section,class Slot> class ShadowOrderedPlans {
public:
    using Word=std::uint32_t;
    using Command=std::array<Word,6>;
    struct ModelKey {
        Word model,section;
        Command command;
        bool operator==(const ModelKey&) const=default;
    };
    struct Draw {
        // The unit ordinal is a lookup into *this* display's bank. Match
        // the selected section and part, never the ordinal in isolation.
        using Key=std::array<Word,7>;
        static Key key(const SourceCullDrawUnit& unit,const Command& command) {
            const auto& u=unit.words;
            return {u[0],u[1],u[3],Word(u[5]!=0),command[2],command[3]&255u,command[5]};
        }
        bool matches(const Key& value) const noexcept {return section && identity==value;}
        void select(const Key& value,const Section& selected,const Slot& pass) {
            identity=value;
            section=&selected;
            slot=&pass;
            ready=false;
        }
        const Section *section{};
        const Slot *slot{};

        // A TU1.5 arena request may alias word zero without advancing used.
        // Validate the actual mask words, including the inactive tail when
        // the source points into it. Empty filtered output is reusable too.
        const SourceOpaquePartRanges& resolve(const SourceCullDrawUnit& unit,
            const SourceBspRangeArena& arena,Word base,bool& hit) {
            const auto& geometry=section->ranges;
            const auto part=identity[5];
            const auto at=unit.words[5];
            const auto offset=std::size_t(at-base)/4u;
            hit=ready && (!ranges.filtered ||
                (base && at>=base && !((at-base)&3u) && offset<=arena.words.size() &&
                 mask.size()<=arena.words.size()-offset &&
                 std::equal(mask.begin(),mask.end(),arena.words.begin()+offset)));
            if(!hit) {
                ranges=source_effect_light_part_ranges(unit,geometry,part,arena,base);
                if(ranges.filtered) {
                    // The original range producer has validated this extent.
                    const auto words=(std::size_t(geometry.subpart_count)+31u)/32u;
                    const auto first=arena.words.begin()+offset;
                    mask.assign(first,first+words);
                } else mask.clear();
                ready=true;
            }
            return ranges;
        }
    private:
        Key identity{};
        bool ready{};
        SourceOpaquePartRanges ranges;
        std::vector<Word> mask;
    };
    struct Root {
        Word owner;
        std::array<std::vector<Draw>,2> phases;
        // The apply bank also contains commands which were never selected
        // by a descriptor. They remain part of the authored model checks.
        std::vector<std::optional<ModelKey>> models;
    };
    static bool reference() {
        static const bool enabled=[] {
            const auto *p=std::getenv("HALO2_REFERENCE_SHADOW_PLANS");
            return p && *p && *p!='0';
        }();
        return enabled;
    }
    // Move a private plan out for collection. No scene lock is held while
    // resolving live model data or calling the bitmap/phase providers.
    std::unique_ptr<Root> take(Word owner) {
        {
            const std::lock_guard lock(mutex_);
            for(auto& root:roots_)if(root && root->owner==owner)return std::move(root);
        }
        auto root=std::make_unique<Root>();
        root->owner=owner;
        return root;
    }
    void publish(std::unique_ptr<Root> completed) {
        const std::lock_guard lock(mutex_);
        auto *vacant=static_cast<std::unique_ptr<Root>*>(nullptr);
        for(auto& root:roots_) {
            if(root && root->owner==completed->owner){root.swap(completed);return;}
            if(!root && !vacant)vacant=&root;
        }
        if(vacant)vacant->swap(completed);
        else {
            roots_[next_].swap(completed);
            next_=(next_+1u)%roots_.size();
        }
    }
private:
    // The original 335D0 selection has at most 32 roots per view.
    std::array<std::unique_ptr<Root>,32> roots_;
    std::mutex mutex_;
    unsigned next_{};
};
} // namespace halo2::detail
