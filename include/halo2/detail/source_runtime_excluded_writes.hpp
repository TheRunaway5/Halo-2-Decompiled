#pragma once

#include "halo2/source_runtime_write_protection.hpp"
#include "halo2/detail/source_runtime_render_fields.hpp"
#include <algorithm>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace halo2::detail {
// A presentation journal owns simulation inputs but does not own the
// reusable source caller stack. Keep the exclusion on the callback itself
// so recursive dispatch and uncached calls obey the same range check.
class SourceRuntimeExcludedWrites {
public:
    struct Store {std::uint32_t address;std::size_t offset,size;};
    // Presentation fields remain individual stores in source order. Only
    // the registry borrow can be shared across a callback-free prefix.
    struct Field {std::uint32_t address;std::span<const std::byte> value;};
    static void publish(SourceRuntimeMemory&,std::span<const Field>);
    struct Range {std::uint32_t first;std::uint64_t end;};
    // A private rollback journal may accept a validated preimage without
    // another bank lookup. Only the single-owner, allocation-free case is
    // eligible. Ordinary dispatch handles growth, resource writes, errors,
    // callback reentry and changes to the registered observer set.
    struct Preimages {
        std::span<const Range> persistent; // sorted, non-overlapping
        std::vector<Store> &stores;
        std::vector<std::byte> &arena;
        std::size_t &bytes;
        std::size_t limit;
    };
    SourceRuntimeExcludedWrites(std::uint32_t first,std::uint32_t end,SourceRuntimeWriteGuard notify)
        :first_(first),end_(end),notify_(std::move(notify)) {}
    bool excludes(std::uint32_t address,std::size_t size) const noexcept {
        return address>=first_ && address<end_ && size<=end_-address;
    }
    void capture_into(Preimages journal) noexcept {
        fields_=nullptr;
        journal_.emplace(journal);
    }
    void capture_into(SourceRuntimeRenderFields& fields,std::span<const Range> persistent) noexcept {
        journal_.reset();
        fields_=&fields;
        persistent_=persistent;
    }
    // The presentation owner calls this only after retiring the capturing
    // observer. Later renderer writes can overlap, so undo every store in
    // reverse order and check the live write policy again at restoration.
    static void restore(SourceRuntimeMemory &,std::span<const Store>,std::span<const std::byte> arena);
    bool can_capture(std::uint32_t address,std::size_t size,std::size_t *hint=nullptr) const noexcept {
        if(!journal_ || !size || journal_->bytes>journal_->limit ||
           size>journal_->limit-journal_->bytes ||
           journal_->stores.size()==journal_->stores.capacity() ||
           size>journal_->arena.capacity()-journal_->arena.size())return false;
        return temporary(journal_->persistent,address,size,hint);
    }
    bool try_capture(std::uint32_t address,std::span<const std::byte> before,std::size_t *hint) const noexcept {
        if(fields_)return temporary(persistent_,address,before.size(),hint) &&
            fields_->claim_retained(address,before.data(),before.size());
        if(!can_capture(address,before.size(),hint))return false;
        capture(address,before);
        return true;
    }
    void capture(std::uint32_t address,std::span<const std::byte> before) const noexcept {
        auto &j=*journal_;
        j.stores.push_back({address,j.arena.size(),before.size()});
        j.arena.insert(j.arena.end(),before.begin(),before.end());
        j.bytes+=before.size();
    }
    void operator()(std::uint32_t address,std::size_t size) const {
        if(!excludes(address,size))notify_(address,size);
    }
private:
    friend class halo2::SourceRuntimeNativeWriteWindow;
    // A native block cannot straddle the excluded stack or a persistent
    // resource. The retained-field check also verifies the destination
    // pointer belongs to the journal's active, private output page.
    bool capture_fields(const SourceRuntimeMemory &memory,std::uint32_t address,
                        std::span<const std::byte> destination) const noexcept {
        return SourceRuntimeRenderFields::active_on(memory,fields_) &&
            (address>=end_ || std::uint64_t(address)+destination.size()<=first_) &&
            try_capture(address,destination,nullptr);
    }
    // No observer, resource or backing transition can occur under the
    // caller's lease. Validate both runs before claiming either one.
    bool capture_nodes(const SourceRuntimeMemory &memory,std::span<const SourceRuntimeNativeWriteRange> rows,
                       std::span<const std::byte> destination) const noexcept {
        if(!SourceRuntimeRenderFields::active_on(memory,fields_))return false;
        const auto base=rows.front().address;
        if(base<0x80000000u || (base&4095u)+destination.size()>4096u)return false;
        std::uint64_t prior=base;
        for(const auto &[at,n]:rows) {
            if(!n || n%52u || at<prior || (at-base)%52u || (at<end_ && std::uint64_t(at)+n>first_) ||
               !temporary(persistent_,at,n,nullptr))return false;
            prior=std::uint64_t(at)+n;
        }
        return fields_->claim_nodes(rows,destination);
    }
    bool owns_fields(const SourceRuntimeMemory &memory,std::uint32_t address,std::size_t size) const noexcept {
        return SourceRuntimeRenderFields::active_on(memory,fields_) &&
            (address>=end_ || std::uint64_t(address)+size<=first_) &&
            temporary(persistent_,address,size,nullptr) && SourceRuntimeRenderFields::owns(memory,address,size);
    }
    static bool temporary(std::span<const Range> ranges,std::uint32_t address,std::size_t size,
                          std::size_t *hint) noexcept {
        if(ranges.empty())return true;
        // Consecutive writes to a body often fall between the same two
        // resources. The index is only a suggestion, including after an
        // owner change. Check both current neighbors and the full extent.
        const auto end=std::uint64_t(address)+size;
        if(hint && *hint<=ranges.size()) {
            const auto i=*hint;
            if((!i || address>=ranges[i-1].end) &&
               (i==ranges.size() || end<=ranges[i].first))return true;
        }
        const auto next=std::upper_bound(ranges.begin(),ranges.end(),address,
            [](auto at,const auto &range){return at<range.end;});
        if(hint)*hint=std::size_t(next-ranges.begin());
        return next==ranges.end() || end<=next->first;
    }
    std::uint32_t first_,end_;
    SourceRuntimeWriteGuard notify_;
    std::optional<Preimages> journal_;
    SourceRuntimeRenderFields *fields_{};
    std::span<const Range> persistent_;
};
} // namespace halo2::detail
