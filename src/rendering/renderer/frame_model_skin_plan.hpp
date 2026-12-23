#pragma once
#include "halo2/model_skin_submission.hpp"
#include "rendering/models/model_skin_gpu.hpp"
#include "rendering/models/retained_foreground_layout.hpp"
#include "halo2/native_parallel.hpp"
#include <atomic>
#include <bit>
#include <algorithm>
#include <cstring>
#include <functional>
#include <limits>
#include <map>
#include <numeric>

namespace halo2 {
// Immediate-frame provenance for the bytes actually appended to debug_buffer.
// Registered banks must remain alive and unchanged through the final upload.
// Shared geometry/bindings/palettes must remain immutable; the plan retains
// their owner. Equal local bytes never merge poses.
// Register all banks before appending, disable byte dedup for contains(parts),
// and append every actual copied part at its final destination before validate.
class FrameModelSkinPlan {
    struct AddressRange {std::uintptr_t first{},end{};};
    struct Source {
        std::span<const Vertex> vertices;
        std::shared_ptr<const ModelSkinGeometry> geometry;
        std::uint32_t palette{};
        std::vector<std::uint64_t> mapped;
        unsigned view{};
        std::shared_ptr<const RetainedForegroundLayout> layout;
        std::size_t copies{},weighted{};
    };
    struct DestinationRange {std::uint64_t first{},end{};};
    struct PendingRun {
        std::size_t source{},vertex{},count{};
        DestinationRange destination;
    };
    std::vector<Source> sources_;
    std::map<const ModelSkinGeometry*,std::uint32_t> palettes_;
    std::vector<std::array<float,12>> palette_;
    std::vector<ModelSkinGpuRecord> records_;
    std::vector<DestinationRange> destinations_;
    std::size_t expected_{},mapped_{},weighted_{},post_identity_{};
    bool appending_{},frame_active_{};
    void clear_frame(std::size_t retain_limit)noexcept {
        // Release every borrowed source and shared owner, including rejected
        // frames. Only empty vector storage can cross a frame boundary.
        sources_.clear();palettes_.clear();palette_.clear();records_.clear();destinations_.clear();
        expected_=mapped_=weighted_=post_identity_=0;appending_=false;
        if(retained_bytes()>retain_limit) {
            decltype(sources_){}.swap(sources_);decltype(palette_){}.swap(palette_);
            decltype(records_){}.swap(records_);decltype(destinations_){}.swap(destinations_);
        }
    }

    static AddressRange address(std::span<const Vertex> vertices) {
        if(vertices.empty())return {};
        const auto first=reinterpret_cast<std::uintptr_t>(vertices.data());
        if(!first || first%alignof(Vertex) ||
           vertices.size()>(std::numeric_limits<std::uintptr_t>::max()-first)/sizeof(Vertex))
            throw FormatError("frame model skin source has an invalid address range");
        return {first,first+vertices.size()*sizeof(Vertex)};
    }
    static bool overlaps(AddressRange a,AddressRange b) {
        return a.first<b.end && b.first<a.end;
    }
    static bool same_local(const Vertex &a,const Vertex &b) {
        return !std::memcmp(&a.position,&b.position,sizeof(Vec3)) &&
            !std::memcmp(&a.normal,&b.normal,sizeof(Vec3)) &&
            !std::memcmp(&a.tangent,&b.tangent,sizeof(Vec3)) &&
            !std::memcmp(&a.binormal,&b.binormal,sizeof(Vec3)) &&
            a.source_section==b.source_section && a.source_part==b.source_part;
    }
    static bool same_binding(const SkinBinding &a,const SkinBinding &b) {
        return a.bones==b.bones &&
            !std::memcmp(a.weights.data(),b.weights.data(),sizeof(a.weights));
    }
    static void geometry_valid(const ModelSkinGeometry &geometry) {
        const auto count=geometry.vertices.size();
        if(geometry.bindings.size()!=count || geometry.source_vertices.size()!=count)
            throw FormatError("frame model skin geometry lost its parallel bindings/source ordinals");
        if(geometry.palette.size()>std::numeric_limits<std::uint32_t>::max() ||
           !(geometry.arithmetic_admitted ||
             model_skin_gpu_arithmetic_admitted(geometry.vertices,geometry.bindings,geometry.palette)))
            throw FormatError("frame model skin geometry leaves its admitted palette/local domain");
        // A section can appear repeatedly, with a different selected material.
        // Its original expanded ordinal must still name the same deformation.
        const auto compare=[&](std::size_t first,std::size_t next) {
            if(!same_local(geometry.vertices[first],geometry.vertices[next]) ||
               !same_binding(geometry.bindings[first],geometry.bindings[next]))
                throw FormatError("frame model skin repeated source ordinal changes its local vertex/binding");
        };
        // The common filtered source stream is strictly increasing. This
        // proves uniqueness directly, even for sparse or very high ordinals.
        const auto &ids=geometry.source_vertices;
        if(std::adjacent_find(ids.begin(),ids.end(),std::greater_equal<>{})==ids.end())return;
        const auto largest=*std::max_element(geometry.source_vertices.begin(),geometry.source_vertices.end());
        // Expanded ordinals normally occupy a compact original vertex bank.
        // One dense index avoids a heap node for every vertex. Sparse/malformed
        // ordinal banks still receive the identical duplicate check without an
        // allocation controlled by an arbitrary uint32 ordinal.
        if(std::uint64_t(largest)+1<=std::uint64_t(count)*8) {
            constexpr auto absent=std::numeric_limits<std::size_t>::max();
            std::vector<std::size_t> ordinals(std::size_t(largest)+1,absent);
            for(std::size_t i=0;i<count;++i) {
                auto &first=ordinals[geometry.source_vertices[i]];
                if(first==absent)first=i;else compare(first,i);
            }
        } else {
            std::vector<std::size_t> order(count);std::iota(order.begin(),order.end(),0);
            std::sort(order.begin(),order.end(),[&](auto a,auto b) {
                const auto first=geometry.source_vertices[a],next=geometry.source_vertices[b];
                return first<next || (first==next && a<b);
            });
            for(std::size_t i=1;i<count;++i)
                if(geometry.source_vertices[order[i-1]]==geometry.source_vertices[order[i]])
                    compare(order[i-1],order[i]);
        }
    }
public:
    static constexpr std::size_t retained_capacity_limit=8u*1024u*1024u;
    // Exact bytes of the vector capacities retained after a frame closes.
    // Source.mapped buffers and every map node are released by clear_frame;
    // temporary per-append run vectors never outlive their append call.
    std::size_t retained_bytes()const noexcept {
        std::size_t bytes{};
        const auto add=[&](std::size_t count,std::size_t size) {
            const auto maximum=std::numeric_limits<std::size_t>::max();
            if(count>(maximum-bytes)/size)bytes=maximum;else bytes+=count*size;
        };
        add(sources_.capacity(),sizeof(Source));add(palette_.capacity(),sizeof(palette_[0]));
        add(records_.capacity(),sizeof(records_[0]));add(destinations_.capacity(),sizeof(DestinationRange));
        return bytes;
    }
    class FrameScope {
        FrameModelSkinPlan &plan_;
        std::size_t limit_;
    public:
        explicit FrameScope(FrameModelSkinPlan &plan,std::size_t limit):plan_(plan),
            limit_(std::min(limit,retained_capacity_limit)) {
            if(plan_.frame_active_)throw FormatError("frame model skin scratch is already borrowed");
            plan_.clear_frame(limit_);plan_.frame_active_=true;
        }
        ~FrameScope() {plan_.clear_frame(limit_);plan_.frame_active_=false;}
        FrameScope(const FrameScope&)=delete;
        FrameScope& operator=(const FrameScope&)=delete;
    };
    // A smaller retention limit supports low-memory callers; no caller can
    // raise the per-planner 8 MiB cap. Clearing/retirement performs no FP math.
    FrameScope frame_scope(std::size_t retain_limit=retained_capacity_limit) {
        return FrameScope(*this,retain_limit);
    }
    void add_bank(std::span<const Vertex> vertices,std::span<const ModelSkinSubmission> submissions,unsigned view=0) {
        register_bank(vertices,submissions,view,{});
    }
    std::span<const detail::FrameGeometryRun> add_foreground_bank(std::span<const Vertex> vertices,
        std::span<const ModelSkinSubmission> submissions,unsigned view=0) {
        const auto layout=submissions.size()==2?submissions.front().foreground_layout:nullptr;
        if(!layout || !layout->matches(vertices,submissions)) {
            add_bank(vertices,submissions,view);
            return {};
        }
        register_bank(vertices,submissions,view,layout);
        return layout->runs();
    }
private:
    void register_bank(std::span<const Vertex> vertices,std::span<const ModelSkinSubmission> submissions,
                       unsigned view,const std::shared_ptr<const RetainedForegroundLayout> &layout) {
        if(appending_)throw FormatError("frame model skin bank registered after append began");
        address(vertices);
        if(submissions.empty())return;
        // Complete structural validation before adding any of this bank.
        std::vector<Source> pending;
        auto palettes=palettes_;
        std::vector<std::shared_ptr<const ModelSkinGeometry>> new_palettes;
        std::size_t palette_size=palette_.size(),expected=expected_;
        for(const auto &submission:submissions) {
            if(!submission.geometry)throw FormatError("frame model skin submission has no geometry owner");
            const auto &geometry=*submission.geometry;
            const auto count=geometry.vertices.size();
            if(submission.first>vertices.size() || count>vertices.size()-submission.first)
                throw FormatError("frame model skin submission escapes its source bank");
            // The shared geometry is immutable for this entire frame. A
            // palette identity already admitted in this plan need not repeat
            // its arithmetic and expanded-ordinal scan for another bank.
            if(!palettes.contains(&geometry))geometry_valid(geometry);
            const auto source=vertices.subspan(submission.first,count);
            // A joined layout owns this exact copy of both immutable source
            // banks. All other distinct copies still need the attribute check.
            if(!layout && source.data()!=geometry.vertices.data()) {
                constexpr std::size_t band=4096;
                const auto bands=(count+band-1)/band;
                std::atomic<bool> mismatch{false};
                native_parallel_for(bands,[&](std::size_t b) {
                    const auto first=b*band,last=std::min(count,first+band);
                    for(std::size_t i=first;i<last;++i)
                        if(!same_local(source[i],geometry.vertices[i])){mismatch.store(true,std::memory_order_relaxed);return;}
                });
                if(mismatch.load())throw FormatError("frame model skin source differs from its admitted local attributes");
            }
            if(!count)continue;
            const auto range=address(source);
            for(const auto &prior:sources_)if(overlaps(range,address(prior.vertices)))
                throw FormatError("frame model skin source aliases another submission");
            for(const auto &prior:pending)if(overlaps(range,address(prior.vertices)))
                throw FormatError("frame model skin source aliases another submission");
            auto palette=palettes.find(&geometry);
            if(palette==palettes.end()) {
                if(geometry.palette.size()>std::numeric_limits<std::uint32_t>::max()-palette_size)
                    throw FormatError("frame model skin merged palette exceeds its index width");
                palette=palettes.emplace(&geometry,std::uint32_t(palette_size)).first;
                palette_size+=geometry.palette.size();new_palettes.push_back(submission.geometry);
            }
            if(count>std::numeric_limits<std::size_t>::max()-expected)
                throw FormatError("frame model skin source count overflows");
            expected+=count;
            pending.push_back({source,submission.geometry,palette->second,
                               std::vector<std::uint64_t>(count/64+bool(count%64)),view,layout});
        }
        if(pending.size()>sources_.max_size()-sources_.size())
            throw FormatError("frame model skin source count exceeds its storage width");
        const auto source_required=sources_.size()+pending.size();
        if(source_required>sources_.capacity()) {
            const auto capacity=sources_.capacity();
            const auto grown=capacity<=sources_.max_size()/2?capacity*2:sources_.max_size();
            sources_.reserve(std::max(source_required,grown));
        }
        if(palette_size>palette_.capacity()) {
            const auto capacity=palette_.capacity();
            const auto grown=capacity<=palette_.max_size()/2?capacity*2:palette_.max_size();
            palette_.reserve(std::max(palette_size,grown));
        }
        for(const auto &geometry:new_palettes)
            palette_.insert(palette_.end(),geometry->palette.begin(),geometry->palette.end());
        for(auto &source:pending)sources_.push_back(std::move(source));
        palettes_=std::move(palettes);expected_=expected;
    }
public:
    bool contains(std::span<const Vertex> vertices)const {
        const auto range=address(vertices);
        for(const auto &source:sources_)if(overlaps(range,address(source.vertices)))return true;
        return false;
    }
    template<class Parts> bool contains_parts(const Parts &parts)const {
        for(const auto part:parts)if(contains(part))return true;
        return false;
    }
    void append(std::span<const Vertex> vertices,std::size_t destination_first) {
        appending_=true;
        const auto part=address(vertices);
        if(vertices.size()>std::numeric_limits<std::size_t>::max()-destination_first)
            throw FormatError("frame model skin append destination overflows");
        std::vector<PendingRun> pending;
        std::size_t additional{};
        for(std::size_t s=0;s<sources_.size();++s) {
            const auto &source=sources_[s];const auto range=address(source.vertices);
            if(!overlaps(part,range))continue;
            const auto first=std::max(part.first,range.first),end=std::min(part.end,range.end);
            if((first-part.first)%sizeof(Vertex) || (first-range.first)%sizeof(Vertex))
                throw FormatError("frame model skin append cuts through a source vertex");
            const auto input=(first-range.first)/sizeof(Vertex),offset=(first-part.first)/sizeof(Vertex);
            const auto count=(end-first)/sizeof(Vertex),destination=destination_first+offset;
            if(count && (destination>std::numeric_limits<std::uint32_t>::max() ||
                count-1>std::numeric_limits<std::uint32_t>::max()-destination))
                throw FormatError("frame model skin destination exceeds its index width");
            if(!source.layout && source.vertices.data()!=source.geometry->vertices.data())
                for(std::size_t i=0;i<count;++i)
                    if(!same_local(source.vertices[input+i],source.geometry->vertices[input+i]))
                        throw FormatError("frame model skin source changed after registration");
            if(count>records_.max_size()-additional || records_.size()>records_.max_size()-additional-count)
                throw FormatError("frame model skin record count exceeds its storage width");
            additional+=count;
            pending.push_back({s,input,count,{destination,std::uint64_t(destination)+count}});
        }
        // Source registration order need not match the renderer's grouping.
        std::sort(pending.begin(),pending.end(),[](const auto &a,const auto &b){return a.destination.first<b.destination.first;});
        for(std::size_t i=0;i<pending.size();++i) {
            const auto range=pending[i].destination;
            const auto next=std::lower_bound(destinations_.begin(),destinations_.end(),range.first,
                [](const auto &prior,auto first){return prior.first<first;});
            if((i && pending[i-1].destination.end>range.first) ||
               (next!=destinations_.end() && next->first<range.end) ||
               (next!=destinations_.begin() && (next-1)->end>range.first))
                throw FormatError("frame model skin append aliases an existing GPU destination");
        }
        if(pending.empty())return;
        const auto required=records_.size()+additional;
        if(required>records_.capacity()) {
            // Exact reserve(size+run) on every material append repeatedly
            // copied all previous records. Retain bounded geometric growth.
            const auto capacity=records_.capacity();
            const auto grown=capacity<=records_.max_size()/2?capacity*2:records_.max_size();
            records_.reserve(std::max(required,grown));
        }
        if(pending.size()>destinations_.max_size()-destinations_.size())
            throw FormatError("frame model skin destination range count exceeds its storage width");
        const auto range_required=destinations_.size()+pending.size();
        if(range_required>destinations_.capacity()) {
            const auto capacity=destinations_.capacity();
            const auto grown=capacity<=destinations_.max_size()/2?capacity*2:destinations_.max_size();
            destinations_.reserve(std::max(range_required,grown));
        }
        for(const auto &entry:pending) {
            auto &source=sources_[entry.source];
            const auto count=entry.count;
            const auto *bindings=source.geometry->bindings.data()+entry.vertex;
            const auto palette=source.palette;
            const auto palette_count=std::uint32_t(source.geometry->palette.size());
            const auto post=std::uint32_t(source.geometry->post_identity_placement);
            const auto first=std::uint32_t(entry.destination.first);
            std::size_t weighted{};
            const auto start=records_.size();
            records_.resize(start+count);
            auto *out=records_.data()+start;
            for(std::size_t i=0;i<count;++i) {
                const auto &b=bindings[i];
                out[i]={std::uint32_t(first+i),palette,{b.bones[0],b.bones[1],b.bones[2],b.bones[3]},
                        b.weights,post,palette_count};
                // Either signed zero is inert. Keep the original bit test on all four lanes.
                const auto bits=std::bit_cast<std::array<std::uint32_t,4>>(b.weights);
                weighted+=((bits[0]|bits[1]|bits[2]|bits[3])&0x7fffffffu)!=0;
            }
            source.copies+=count;source.weighted+=weighted;
            weighted_+=weighted;
            if(post)post_identity_+=count;
            // Every draw contributes records, even if an earlier part already
            // used these vertices. Source coverage needs just one bit per ordinal.
            const auto end=entry.vertex+count;
            for(auto index=entry.vertex;index<end;) {
                const auto offset=index%64,remaining=std::min(end-index,64-offset);
                const auto mask=(~std::uint64_t{}>>(64-remaining))<<offset;
                auto &bits=source.mapped[index/64];
                mapped_+=std::popcount(mask&~bits);
                bits|=mask;index+=remaining;
            }
            const auto range=entry.destination;
            auto next=std::lower_bound(destinations_.begin(),destinations_.end(),range.first,
                [](const auto &prior,auto first){return prior.first<first;});
            if(next!=destinations_.begin() && (next-1)->end==range.first) {
                auto prior=next-1;prior->end=range.end;
                if(next!=destinations_.end() && next->first==range.end) {
                    prior->end=next->end;destinations_.erase(next);
                }
            } else if(next!=destinations_.end() && next->first==range.end)next->first=range.first;
            else destinations_.insert(next,range);
        }
    }
    template<class Parts> void append_parts(const Parts &parts,std::size_t destination_first) {
        for(const auto part:parts) {
            append(part,destination_first);
            if(part.size()>std::numeric_limits<std::size_t>::max()-destination_first)
                throw FormatError("frame model skin append destination overflows");
            destination_first+=part.size();
        }
    }
    std::span<const ModelSkinGpuRecord> records()const{return records_;}
    // Physical ranges modified in-place by either compute or CPU fallback.
    // Disjoint adjacent runs have already been merged during append.
    std::span<const DestinationRange> destinations()const noexcept{return destinations_;}
    std::span<const std::array<float,12>> palette()const{return palette_;}
    std::size_t expected_vertices()const{return expected_;}
    std::size_t mapped_vertices()const{return mapped_;}
    std::size_t weighted_vertices()const{return weighted_;}
    std::size_t post_identity_vertices()const{return post_identity_;}
    template<class Observer> void observe_mapped_owners(const Observer &observe)const {
        for(const auto &source:sources_) {
            if(source.copies)observe(source.view,*source.geometry,source.copies,source.weighted);
        }
    }
    void validate_complete()const {
        if(mapped_!=expected_)throw FormatError("frame model skin grouping omitted a registered source vertex");
    }
};
}
