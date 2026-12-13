#pragma once
#include "rendering/renderer/frame_vertex_upload_plan.hpp"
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
    struct Result {
        std::thread::id executor;
        std::size_t vertices{},uploaded_vertices{};
        std::uint64_t begin_ns{},end_ns{};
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
