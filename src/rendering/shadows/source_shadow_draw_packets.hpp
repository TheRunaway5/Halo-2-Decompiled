#pragma once

#include "halo2/source_shadow_scene.hpp"
#include <exception>
#include <type_traits>

namespace halo2::detail {

// One private Generate or Apply phase, collected while the native root is
// current. The sealed root pins the Scene's immutable passes and its own
// completed materials. A binding already owns the section, layout, actual
// palette, compression rows and all 192 vectors, including any entry camera.
// No command, phase input, callback or arena is borrowed from live storage.
class ShadowDrawPackets {
    struct Batch {
        unsigned slot;
        const SourceShadowMaterial& material;
        const MenuWorldSourcePass& pass;
        MenuWorldSourceBinding binding;
        SourceShadowRawCommandTu15 proof;
        std::array<float,4> clip;
        std::size_t earlier_end;
    };
    struct Owners {
        std::size_t batch;
        std::optional<SourceShadowBitmapFrameOwnerTu15> frames;
        std::optional<SourceShadowRawEntryOwnerTu15> entry;
    };
    std::vector<Batch> batches_;
    // A single-range descriptor needs only its admitted binding. Fan-out
    // keeps just the earlier ranges, in order, until packet construction.
    std::vector<MenuWorldSourceIndexRange> earlier_;
    std::vector<Owners> owners_;
    SourceShadowRawRasterInput controls_{};
    MenuWorldRasterPacket raster_{};
    std::array<float,2> fog_{},surface_{};
    // The caller has an admitted whole-part binding and selected the same
    // topology. Keep the exact original range and triangle guards here, so
    // the native callback already knows which descriptors submit nothing.
    bool select(MenuWorldSourceBinding& binding,
        std::span<const MenuWorldSourceIndexRange> ranges) {
        std::optional<MenuWorldSourceIndexRange> last;
        for(const auto& range:ranges) {
            if(!range.count)continue;
            binding.set_index_range(range);
            if(!binding.draw().triangle_count())continue;
            if(last)earlier_.push_back(*last);
            last=range;
        }
        if(!last)return false;
        // A trailing 1- or 2-index strip was validated but cannot emit.
        if(binding.draw().range!=last)binding.set_index_range(last);
        return true;
    }
public:
    ShadowDrawPackets()=default;
    ShadowDrawPackets(const ShadowDrawPackets&)=delete;
    ShadowDrawPackets& operator=(const ShadowDrawPackets&)=delete;
    void reserve(std::size_t records) {batches_.reserve(records);}
    bool empty() const {return batches_.empty();}

    // Reference and changed-topology ranges arrive independently bound.
    // In both paths the live phase provider has admitted this descriptor.
    bool append(unsigned slot,const SourceShadowMaterial& material,
        const MenuWorldSourcePass& pass,MenuWorldSourceBinding binding,
        SourceShadowRawCommandTu15 proof,const SourceShadowScenePhaseInput& input,
        std::array<float,4> clip,const std::optional<SourceShadowBitmapFrameOwnerTu15>& frames,
        const std::optional<SourceShadowRawEntryOwnerTu15>& entry,
        std::optional<std::span<const MenuWorldSourceIndexRange>> ranges={}) {
        if(ranges && !select(binding,*ranges))return false;
        if(batches_.empty()) {
            // The live owner exposes one immutable bank per phase. Only the
            // per-entry clip and projection can vary within that phase.
            controls_=input.controls;
            raster_=input.raster;
            fog_=input.fog_parameters;
            surface_=input.surface_size;
        }
        if(frames || entry)owners_.push_back({batches_.size(),frames,entry});
        batches_.push_back({slot,material,pass,std::move(binding),std::move(proof),clip,earlier_.size()});
        return true;
    }
    // This is deliberately the ordinary raw factory, including every
    // command, pass, bitmap, projection and uploaded-constant check.
    void finish(std::vector<SourceShadowRawDraw>& draws,const SourceShadowUniforms& uniforms) && {
        build(std::span{batches_},draws,uniforms);
    }
    void finish(std::vector<SourceShadowRawDraw>& draws,const SourceShadowUniforms& uniforms) const & {
        build(std::span{batches_},draws,uniforms);
    }
private:
    template<class Record>
    void build(std::span<Record> batches,std::vector<SourceShadowRawDraw>& draws,
               const SourceShadowUniforms& uniforms) const {
        draws.reserve(batches.size()+earlier_.size());
        auto owner=owners_.begin();
        std::size_t next{};
        for(std::size_t index=0;index<batches.size();++index) {
            auto& batch=batches[index];
            const auto* extra=owner!=owners_.end() && owner->batch==index?&*owner++:nullptr;
            const auto emit=[&](MenuWorldSourceBinding binding,SourceShadowRawCommandTu15 command) {
                draws.push_back(source_shadow_raw_draw(batch.slot,batch.material,batch.pass,
                    std::move(binding),std::move(command),uniforms,controls_,raster_,batch.clip,
                    fog_,surface_,extra?extra->frames:std::nullopt,extra?extra->entry:std::nullopt));
            };
            while(next<batch.earlier_end) {
                auto binding=batch.binding;
                binding.set_index_range(earlier_[next++]);
                emit(std::move(binding),batch.proof);
            }
            // A tentative job preserves the last range for a possible
            // replay. The ordinary job still transfers that binding once.
            if constexpr(std::is_const_v<Record>)emit(batch.binding,batch.proof);
            else emit(std::move(batch.binding),std::move(batch.proof));
        }
    }
};

// Materialization may fail in either phase. Keep the failure with the
// private output so the display publishes every earlier root first, and
// an earlier camera or plan failure still takes precedence.
class ShadowPacketResult {
    std::vector<SourceShadowRawDraw> casters_,receivers_;
    std::exception_ptr failure_;
public:
    ShadowPacketResult(std::array<ShadowDrawPackets,2>& phases,
                       const SourceShadowUniforms& uniforms) noexcept {
        try {
            std::move(phases[0]).finish(casters_,uniforms);
            std::move(phases[1]).finish(receivers_,uniforms);
        } catch(...) {failure_=std::current_exception();}
    }
    ShadowPacketResult(const std::array<ShadowDrawPackets,2>& phases,
                       const SourceShadowUniforms& uniforms) noexcept {
        try {
            phases[0].finish(casters_,uniforms);
            phases[1].finish(receivers_,uniforms);
        } catch(...) {failure_=std::current_exception();}
    }
    ShadowPacketResult(ShadowPacketResult&&) noexcept=default;
    void publish(std::vector<SourceShadowRawDraw>& casters,
                 std::vector<SourceShadowRawDraw>& receivers) && {
        if(failure_)std::rethrow_exception(failure_);
        casters=std::move(casters_);
        receivers=std::move(receivers_);
    }
};
}

namespace halo2 {
// A draft owns exactly one attempt. Jobs are joined before the display
// can adopt it. Discarding a draft cannot publish the root or its plan.
class SourceShadowScene::PacketJob::Draft {
    friend class PacketJob;
    std::shared_ptr<const SourceShadowSealedRoot::Impl> input_;
    std::optional<detail::ShadowPacketResult> prepared_;
    explicit Draft(std::shared_ptr<const SourceShadowSealedRoot::Impl>);
public:
    Draft(Draft&&) noexcept=default;
};
}
