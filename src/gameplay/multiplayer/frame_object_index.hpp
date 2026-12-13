#pragma once
#include <algorithm>
#include <cstdint>
#include <span>
#include <vector>

namespace halo2 {
// A presentation frame keeps its input arrays immutable until both posing
// lanes finish. Index references only, preserving submission order for equal
// full datums so duplicate definitions still reach the admission checks.
template<class T>
class FrameObjectIndex {
    using Key=std::uint32_t T::*;
    Key key_;
    std::vector<const T*> rows_;

    auto lower(std::uint32_t owner) const {
        return std::lower_bound(rows_.begin(),rows_.end(),owner,
            [this](const T *row,std::uint32_t value){return row->*key_<value;});
    }
public:
    explicit FrameObjectIndex(const std::vector<T> &rows,Key key=&T::object):key_(key) {
        rows_.reserve(rows.size());
        for(const auto &row:rows)rows_.push_back(&row);
        const auto by_owner=[key](const T *a,const T *b){return a->*key < b->*key;};
        if(!std::is_sorted(rows_.begin(),rows_.end(),by_owner))
            std::stable_sort(rows_.begin(),rows_.end(),by_owner);
    }
    const T *find(std::uint32_t owner) const {
        const auto at=lower(owner);
        return at!=rows_.end() && (*at)->*key_==owner?*at:nullptr;
    }
    std::span<const T* const> matches(std::uint32_t owner) const {
        const auto first=lower(owner);
        auto last=first;
        while(last!=rows_.end() && (*last)->*key_==owner)++last;
        return {first,last};
    }
};
}
