#pragma once
#include "halo2/source_presented_model_pose_tu15.hpp"
#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>
#include <variant>
#include <vector>

namespace halo2 {
// A WORLD completion either owns its history sample or keeps the sealed
// presentation alive. Never borrow BF640 scratch or mutable view storage.
class LocalCompletedPose {
    struct Presented {
        std::shared_ptr<const SourcePresentedModelFrameTu15> frame;
        std::span<const Transform> nodes;
    };
    std::variant<std::vector<Transform>,Presented> storage_;
public:
    LocalCompletedPose()=default;
    explicit LocalCompletedPose(std::vector<Transform>&& nodes):storage_(std::move(nodes)) {}
    LocalCompletedPose(std::shared_ptr<const SourcePresentedModelFrameTu15> frame,std::uint32_t owner) {
        const auto* row=frame?frame->find(owner):nullptr;
        if(!row)throw FormatError("Completed WORLD pose lacks its presented full datum");
        const auto nodes=frame->nodes(*row);
        storage_=Presented{std::move(frame),nodes};
    }
    // Copies for another camera share immutable presented storage. A
    // history, attachment or locally posed bank retains value semantics.
    LocalCompletedPose& operator=(std::vector<Transform> nodes) {
        storage_=std::move(nodes);
        return *this;
    }
    LocalCompletedPose for_view(bool allow_borrow) const {
        if(allow_borrow || !borrowed())return *this;
        const auto source=nodes();
        return LocalCompletedPose(std::vector<Transform>(source.begin(),source.end()));
    }
    bool borrowed() const noexcept {return std::holds_alternative<Presented>(storage_);}
    std::span<const Transform> nodes() const & noexcept {
        if(const auto* shown=std::get_if<Presented>(&storage_))return shown->nodes;
        return std::get<std::vector<Transform>>(storage_);
    }
    std::span<const Transform> nodes() const &&=delete;
    const Transform& at(std::size_t index) const & {
        const auto bank=nodes();
        if(index>=bank.size())throw std::out_of_range("WORLD attachment node exceeds its completed pose");
        return bank[index];
    }
    // IK writes local nodes. Detach first, even if a future caller
    // supplies a presented pose to a mutable lane.
    std::span<Transform> mutable_nodes() & {
        if(borrowed())*this=for_view(false);
        return std::get<std::vector<Transform>>(storage_);
    }
};

// Each later camera sees its own completions first, then earlier WORLD
// completions. Jobs for earlier views never consult a later camera's layer.
class LocalCompletedPoses {
    std::array<std::map<std::uint32_t,LocalCompletedPose>,4> layers_;
public:
    void remember(unsigned layer,std::uint32_t owner,LocalCompletedPose pose) {
        layers_[layer].insert_or_assign(owner,std::move(pose));
    }
    const LocalCompletedPose* pose(unsigned layer,std::uint32_t owner) const {
        for(unsigned k=layer+1;k;) {
            const auto& bank=layers_[--k];
            if(const auto row=bank.find(owner);row!=bank.end())return &row->second;
        }
        return nullptr;
    }
    std::optional<std::span<const Transform>> find(unsigned layer,std::uint32_t owner) const {
        if(const auto* found=pose(layer,owner))return found->nodes();
        return std::nullopt;
    }
};
}
