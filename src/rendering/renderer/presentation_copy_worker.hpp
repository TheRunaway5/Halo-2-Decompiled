#pragma once
#include "rendering/renderer/frame_vertex_upload_plan.hpp"
#include <algorithm>
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <thread>

namespace halo2 {
// One renderer owns this persistent, single-job byte-copy service. It never
// calls source owners or Vulkan. Only one ticket may be outstanding. It joins before borrowed frame data or
// mapped destination storage can be edited, unmapped or destroyed.
class PresentationCopyWorker {
    friend struct PresentationCopyWorkerTestAccess;
    struct Impl;
    std::shared_ptr<Impl> impl_;
    using Copy=void(*)(FrameVertexChunks,void*,std::size_t);
public:
    // A block belongs to the current prefix if any of its actual vertex
    // bytes were uploaded. The last block may also contain editable UI.
    struct Changes {
        static constexpr std::size_t bytes=16u*1024u*1024u;
        static constexpr std::size_t block=64;
        std::bitset<bytes/(block*sizeof(Vertex))+1> dirty;
        void changed(std::size_t first,std::size_t count)noexcept {
            if(!count || first>=bytes/sizeof(Vertex))return;
            const auto last=first+std::min(count,bytes/sizeof(Vertex)-first)-1;
            for(auto i=first/block;i<=last/block;++i)dirty[i]=true;
        }
        // Copy only blocks with new inputs or previously deformed vertices.
        // Always restore the late tail. Both buffers use identical offsets.
        template<class Emit>
        void ranges(std::size_t prefix,std::size_t total,Emit emit)const {
            if(prefix>total || total>bytes/sizeof(Vertex))throw FormatError("skin transfer escapes its input buffer");
            std::size_t start{},i{};
            for(;i*block<prefix;++i) {
                if(dirty[i])continue;
                if(start<i*block)emit(start,i*block-start);
                start=std::min(prefix,(i+1)*block);
            }
            if(start<total)emit(start,total-start);
        }
    };
    struct Result {
        std::thread::id executor;
        std::size_t vertices{},uploaded_vertices{};
        std::uint64_t begin_ns{},end_ns{};
        Changes changes;
    };
    class Ticket {
        friend class PresentationCopyWorker;
        std::shared_ptr<Impl> impl_;
        std::uint64_t serial_{};
        Ticket(std::shared_ptr<Impl>,std::uint64_t);
    public:
        Ticket()=default;
        Ticket(const Ticket&)=delete;
        Ticket& operator=(const Ticket&)=delete;
        Ticket(Ticket&&)noexcept;
        Ticket& operator=(Ticket&&)noexcept;
        ~Ticket();
        explicit operator bool()const noexcept{return bool(impl_);}
        Result finish();
        void join()noexcept;
    };
    PresentationCopyWorker();
    ~PresentationCopyWorker();
    PresentationCopyWorker(const PresentationCopyWorker&)=delete;
    PresentationCopyWorker& operator=(const PresentationCopyWorker&)=delete;
    // A nonzero generation identifies a single destination allocation whose
    // prior reads have retired. A new allocation requires a new generation,
    // even for reused handles. Zero always copies and discards the history.
    // Only finish() commits a prefix. Abandoned tickets invalidate it.
    template<class Key> Ticket start(FrameVertexUploadPlan<Key>& plan,
                                    void *destination,std::size_t prefix,std::size_t late_ranges=0,
                                    std::uint64_t generation=0) {
        if(prefix>plan.size())throw FormatError("worker vertex prefix escapes its plan");
        if(prefix && !destination)throw FormatError("worker vertex prefix lacks its destination");
        return enqueue(plan.freeze_chunks(late_ranges),destination,prefix,[](FrameVertexChunks chunks,void *out,std::size_t count) {
            copy_frame_vertex_chunks(chunks,out,0,count);
        },generation);
    }
    // Owner-thread operations between tickets. Report any external writes,
    // including GPU and fallback CPU skinning, in destination vertex units.
    void invalidate()noexcept;
    void invalidate_range(std::size_t first,std::size_t count)noexcept;
    std::size_t retained_bytes()const noexcept;
private:
    Ticket enqueue(FrameVertexChunks,void*,std::size_t,Copy,std::uint64_t generation=0);
};
}
