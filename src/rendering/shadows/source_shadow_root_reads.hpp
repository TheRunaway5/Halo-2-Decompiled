#pragma once
#include "halo2/menu_world_source_binding.hpp"
#include "halo2/source_draw_unit.hpp"
#include <algorithm>

namespace halo2::detail {
// A collected root holds an immutable, dense unit bank. Its model contexts,
// palettes, BSP parts and implementation addresses are live until the next
// source call. A bitmap-function call ends the read interval even if it
// happens to leave the same values in the World.
class ShadowRootReads {
public:
    struct Unit {
        unsigned interval{};
        std::optional<std::uint32_t> object;
        bool geometry{};
        MenuWorldSourceOwner owner;
        std::vector<std::array<float,12>> palette;
    };
    explicit ShadowRootReads(unsigned count,bool reuse=true,std::size_t draws=0):count_(count),reuse_(reuse) {
        if(count>indices_.size())throw FormatError("shadow read bank exceeds the collected unit capacity");
        std::fill_n(indices_.begin(),count,0);
        units_.reserve(std::min<std::size_t>(count,draws));
    }
    unsigned interval()const{return interval_;}
    void source_call() {++interval_;}
    Unit& unit(unsigned ordinal) {
        if(ordinal>=count_)throw FormatError("shadow read ordinal escapes the collected unit bank");
        auto& index=indices_[ordinal];
        if(!index) {
            auto& result=units_.emplace_back();
            index=std::uint16_t(units_.size());
            result.interval=interval_;
            return result;
        }
        auto& result=units_[index-1u];
        if(!reuse_ || result.interval!=interval_) {
            result=Unit{};
            result.interval=interval_;
        }
        return result;
    }
private:
    // Only touched ordinals own rows. A callback invalidates future reads
    // without releasing the palette being consumed by the current descriptor.
    static constexpr auto capacity=std::tuple_size_v<decltype(SourceDrawUnitState::units)>;
    static_assert(capacity<=65535);
    unsigned count_,interval_{1};
    bool reuse_;
    std::array<std::uint16_t,capacity> indices_;
    std::vector<Unit> units_;
};
} // namespace halo2::detail
