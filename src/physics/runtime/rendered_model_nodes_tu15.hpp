#pragma once
#include "halo2/presented_model_node_bank.hpp"
#include <cstring>
#include <map>
#include <optional>
#include <vector>

namespace halo2::detail {
// Only the direct 137800 observer has a sealed source. Physical BF640
// results still need an immediate copy before the next scratch reuse.
// Keep a single lease across every camera in one actual model frame.
class RenderedModelNodesTu15 {
    struct Row {
        std::vector<Transform> owned;
        std::span<const Transform> borrowed;
        bool current{};
    };
    std::shared_ptr<const PresentedModelNodeBank> bank_;
    std::map<std::uint32_t,Row> rows_;
public:
    void clear() {
        rows_.clear();
        bank_.reset();
    }
    void begin_frame() {
        // Preserve owned capacity for one adjacent frame. No reference
        // into a retired presentation may survive the generation change.
        for(auto it=rows_.begin();it!=rows_.end();) {
            auto& row=it->second;
            if(!row.current)it=rows_.erase(it);
            else {row.current=false;row.borrowed={};++it;}
        }
        bank_.reset();
    }
    std::optional<std::span<const Transform>> current(std::uint32_t owner)const {
        const auto found=rows_.find(owner);
        if(found==rows_.end() || !found->second.current)return std::nullopt;
        const auto& row=found->second;
        return row.borrowed.empty()?std::span<const Transform>(row.owned):row.borrowed;
    }
    template<class Read> void physical(std::uint32_t owner,std::size_t count,const Read& bytes) {
        auto& row=rows_[owner];
        row.owned.resize(count);
        if(count)std::memcpy(row.owned.data(),bytes().data(),count*sizeof(Transform));
        row.borrowed={};
        row.current=true;
    }
    bool direct(std::uint32_t owner,const PresentedModelNodeRead& input) {
        const auto nodes=input.nodes();
        if(input.bank() && !input.retained(owner))
            throw FormatError("Rendered WORLD bank has a different full datum");
        // A second presentation binding in this native frame cannot steal
        // the first one's lease. Copy just that input as on the physical path.
        if(!input.bank() || nodes.empty() || (bank_ && bank_!=input.bank())) {
            physical(owner,nodes.size(),[&]{return std::as_bytes(nodes);});
            return false;
        }
        auto& row=rows_[owner];
        if(!bank_)bank_=input.bank();
        row.borrowed=nodes;
        row.current=true;
        return true;
    }
};
}
