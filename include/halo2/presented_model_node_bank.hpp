#pragma once
#include "halo2/transform.hpp"
#include <cstdint>
#include <memory>
#include <span>
#include <utility>

namespace halo2 {
// A sealed presentation sample. Each full owner has one immutable node bank
// shared by every view. Returned references remain valid with this lease.
class PresentedModelNodeBank {
    // Admission relies on a checked full hierarchy without reading it all.
    // Only the publisher that enforces those bounds can issue this lease.
    friend class LocalRenderWorldFrame;
    PresentedModelNodeBank()=default;
public:
    PresentedModelNodeBank(const PresentedModelNodeBank&)=delete;
    PresentedModelNodeBank& operator=(const PresentedModelNodeBank&)=delete;
    virtual ~PresentedModelNodeBank()=default;
    virtual std::span<const Transform> nodes(std::uint32_t owner) const=0;
    virtual const Transform& first(std::uint32_t owner) const=0;
    virtual unsigned count(std::uint32_t owner) const=0;
};

// Carry provenance through palette admission. An unleased read is valid
// for that synchronous call only. A leased read obtains its span directly
// from the sealed bank, so it cannot certify unrelated scratch or a slot
// occupied by another salt.
class PresentedModelNodeRead {
    std::shared_ptr<const PresentedModelNodeBank> bank_;
    std::span<const Transform> nodes_;
    std::uint32_t owner_=~0u;
public:
    PresentedModelNodeRead()=default;
    PresentedModelNodeRead(std::span<const Transform> nodes):nodes_(nodes) {}
    PresentedModelNodeRead(std::shared_ptr<const PresentedModelNodeBank> bank,std::uint32_t owner)
        :bank_(std::move(bank)),nodes_(bank_?bank_->nodes(owner):std::span<const Transform>{}),owner_(owner) {}
    std::span<const Transform> nodes() const noexcept {return nodes_;}
    bool retained(std::uint32_t owner) const noexcept {return bank_ && owner_==owner;}
    const std::shared_ptr<const PresentedModelNodeBank>& bank() const noexcept {return bank_;}
};
}
