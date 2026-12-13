#pragma once
#include "halo2/cache.hpp"
#include <optional>
#include <vector>

namespace halo2 {
// Only the ranges are fixed at scene creation. Resolve the current local
// player, held definition, hand and shader inputs at the time of the draw.
class MultiplayerMaterialBindings {
public:
    struct Binding {
        std::uint32_t definition;
        unsigned slot; // local view for foreground, object slot otherwise
        bool secondary,foreground;
    };
private:
    static constexpr unsigned none=~0u;
    struct Link {Binding binding;unsigned next=none;};
    struct MaterialSlot {
        unsigned first=none;
        std::uint32_t frame{};
        float camouflage{};
    };
    std::vector<MaterialSlot> materials_;
    std::vector<Link> links_;
    std::uint32_t frame_{1};
public:
    explicit MultiplayerMaterialBindings(std::size_t count):materials_(count){}
    void bind(unsigned first,std::size_t count,Binding binding) {
        if(!count)return;
        if(first>materials_.size() || count>materials_.size()-first)
            throw FormatError("Weapon material range outside native bank");
        for(std::size_t n=0;n<count;++n) {
            const auto index=unsigned(links_.size());
            links_.push_back({binding});
            auto* link=&materials_[first+n].first;
            while(*link!=none)link=&links_[*link].next;
            // A shared range must visit every owner in original bank order.
            *link=index;
        }
    }
    template<class F>void visit(unsigned material,F&& apply)const {
        for(auto i=materials_.at(material).first;i!=none;i=links_[i].next)
            apply(links_[i].binding);
    }
    void begin_frame() {
        if(++frame_==0) {
            for(auto& slot:materials_)slot.frame=0;
            frame_=1;
        }
    }
    void camouflage(unsigned first,unsigned count,float value) {
        if(first>materials_.size() || count>materials_.size()-first)
            throw FormatError("Camouflage owner material range outside native bank");
        for(std::size_t i=first;i<std::size_t(first)+count;++i) {
            materials_[i].frame=frame_;materials_[i].camouflage=value;
        }
    }
    std::optional<float> camouflage(unsigned material)const {
        const auto& slot=materials_.at(material);
        if(slot.frame==frame_)return slot.camouflage;
        return {};
    }
};
}
