#pragma once
#include "halo2/detail/source_runtime_physical_guard.hpp"
#include <cstddef>

namespace halo2 {
class SourceRuntimeHostPhysicalMemory;
class SourceRuntimeMemory;

namespace source_runtime_detail {
// Identifies pages allocated by the live physical owner. An arbitrary
// mounted buffer at the same Xbox address cannot supply this deleter.
class PhysicalPagesDelete final {
    friend class halo2::SourceRuntimeHostPhysicalMemory;
    const SourceRuntimeMemory* memory_;
    std::uint32_t allocation_,bytes_;
    std::weak_ptr<const detail::PhysicalProtection> protection_;
    PhysicalPagesDelete(const SourceRuntimeMemory& memory,std::uint32_t allocation,std::uint32_t bytes,
                        const std::shared_ptr<detail::PhysicalProtection>& protection)
        :memory_(&memory),allocation_(allocation),bytes_(bytes),protection_(protection) {}
public:
    void operator()(void*) const noexcept;
    std::shared_ptr<const detail::PhysicalProtection> owner(const SourceRuntimeMemory& memory,
            std::uint32_t base,std::size_t bytes) const noexcept {
        if(&memory!=memory_ || allocation_!=base || bytes_!=bytes)return {};
        return protection_.lock();
    }
};

// Each preparation owns a distinct policy. Only the callback installed by
// that preparation sees its commit. An older or abandoned token cannot change
// a replacement backing's guard, even at the same source or host address.
struct StagedPhysicalProtection {
    std::set<std::uint32_t> read_only;
    const SourceRuntimeMemory* destination{};
    std::weak_ptr<const detail::PhysicalProtection> physical;
};

class StagedPhysicalWriteGuard final {
    friend class halo2::SourceRuntimeHostPhysicalMemory;
    std::shared_ptr<const StagedPhysicalProtection> policy_;
    explicit StagedPhysicalWriteGuard(const std::shared_ptr<StagedPhysicalProtection>& policy)
        :policy_(policy) {}
public:
    void operator()(std::uint32_t address,std::size_t bytes) const {
        if(policy_->destination || !bytes)return;
        const auto first=policy_->read_only.lower_bound(address&~0xfffu);
        if(first!=policy_->read_only.end() && *first<std::uint64_t(address)+bytes)
            throw std::runtime_error("Original runtime write to read-only staged physical page");
    }
    // This proves only that this backing's staging callback is inert. A
    // native window must still acquire its ordinary registry lease and pin
    // the live physical pages. Other backing callbacks always refuse.
    bool committed(const SourceRuntimeMemory& memory,std::uint32_t address,std::size_t bytes) const noexcept {
        if(policy_->destination!=&memory || address<0x80000000u)return false;
        const auto owner=policy_->physical.lock();
        return owner && !owner->protected_in(address,std::uint64_t(address)+bytes);
    }
    std::shared_ptr<const detail::PhysicalProtection> owner(const SourceRuntimeMemory& memory) const noexcept {
        if(policy_->destination!=&memory)return {};
        return policy_->physical.lock();
    }
};
} // namespace source_runtime_detail
} // namespace halo2
