#include "rendering/renderer/presentation_copy_worker.hpp"
#include <array>
#include <cerrno>
#include <cfenv>
#include <cstring>
#include <iostream>
#include <latch>
#include <optional>
#include <stdexcept>
#if defined(__SSE2__)
#include <xmmintrin.h>
#endif
using namespace halo2;
namespace halo2 {
// Exercise exception propagation and an in-flight shutdown deterministically;
// ordinary callers can submit only the fixed immutable-plan byte copier.
struct PresentationCopyWorkerTestAccess {
    static auto start(PresentationCopyWorker &worker,FrameVertexChunks source,void *destination,
                      void(*copy)(FrameVertexChunks,void*,std::size_t)) {
        return worker.enqueue(source,destination,1,copy);
    }
    static auto truncated(PresentationCopyWorker &worker,FrameVertexChunks source,void *destination) {
        return worker.enqueue(source,destination,2,[](FrameVertexChunks chunks,void *out,std::size_t n) {
            copy_frame_vertex_chunks(chunks,out,0,n);
        },7);
    }
};
}
namespace {
void need(bool ok,const char *message){if(!ok)throw std::runtime_error(message);}
struct Fp {
    std::fenv_t saved{};int rounding{},flags{},error{};unsigned mxcsr{};
    Fp(){error=errno;std::fegetenv(&saved);rounding=std::fegetround();flags=std::fetestexcept(FE_ALL_EXCEPT);
#if defined(__SSE2__)
        mxcsr=_mm_getcsr();
#endif
    }
    bool same()const {Fp now;return rounding==now.rounding && flags==now.flags && error==now.error && mxcsr==now.mxcsr;}
    void restore()const {std::fesetenv(&saved);errno=error;}
};
void retained_prefix_tests() {
    PresentationCopyWorker::Changes overwritten;
    overwritten.changed(63,2);
    overwritten.changed(192,std::size_t(-1));
    std::vector<std::pair<std::size_t,std::size_t>> ranges;
    overwritten.ranges(193,200,[&](auto i,auto n){ranges.emplace_back(i,n);});
    need(ranges==decltype(ranges){{0,128},{192,8}},"Old skin or editable tail missing from next transfer");
    PresentationCopyWorker worker;
    constexpr std::size_t count=193,limit=16u*1024u*1024u;
    std::vector<Vertex> source(count),out(count+1);
    for(std::size_t i=0;i<count;++i)source[i].material=unsigned(i);
    const auto submit=[&](std::size_t prefix,std::uint64_t generation,bool split=false) {
        // Recreate the chunks from a fresh owner and keep an untouched tail
        // guard even when the requested prefix ends inside a chunk.
        const auto fresh=source;
        FrameVertexUploadPlan<unsigned> plan(false);
        auto part=std::span{fresh};
        if(split)for(auto n:{1u,17u,67u,8u,19u}) {
            plan.append_raw(part.first(n));part=part.subspan(n);
        }
        plan.append_raw(part);
        const auto before=out;
        const Fp fp;
        const auto result=worker.start(plan,out.data(),prefix,0,generation).finish();
        need(fp.same(),"Retained prefix affected the caller FP/errno state");
        need(result.vertices==prefix && result.uploaded_vertices<=prefix,"Invalid retained prefix traffic");
        need(!std::memcmp(out.data(),source.data(),prefix*sizeof(Vertex)),"Retained prefix changed input bytes");
        need(!std::memcmp(out.data()+prefix,before.data()+prefix,(out.size()-prefix)*sizeof(Vertex)),
            "Retained prefix touched the editable tail or guard");
        auto copy=before;
        std::size_t replaced{},last{};
        result.changes.ranges(prefix,count,[&](auto first,auto n) {
            need(first>=last && n && first+n<=count,"Invalid transfer range");
            std::memcpy(copy.data()+first,out.data()+first,n*sizeof(Vertex));
            last=first+n;replaced+=n;
        });
        need(!std::memcmp(copy.data(),out.data(),count*sizeof(Vertex)),"Selective transfer lost a changed vertex");
        need(replaced>=result.uploaded_vertices+count-prefix,"Selective transfer lost UI or prefix");
        if(!result.uploaded_vertices)need(replaced==count-prefix,"Unmodified prefix was transferred");
        return result.uploaded_vertices;
    };
    need(!worker.retained_bytes(),"Unused worker allocated a vertex shadow");
    need(submit(count,7)==count && submit(count,7,true)==0,"Equal resegmented prefix was recopied");
    need(worker.retained_bytes()>=count*sizeof(Vertex) && worker.retained_bytes()<=limit,
        "Retained prefix storage is outside its budget");
    source[72].position.x=-0.f;
    source[192].source_part_flags^=1;
    need(submit(count,7)==65,"Signed zero or metadata change missed its physical block");
    need(submit(count,7,true)==0,"Stable changed prefix missed reuse");

    // Compute and CPU fallback both mutate the shared destination. Include
    // an overlong range ending outside the allocation to exercise clipping.
    out[63].normal.z=123;out[64].position.x=45;
    worker.invalidate_range(63,2);
    need(submit(count,7,true)==128,"Skinned destinations were reused as local vertices");
    out[192].position.x=7;worker.invalidate_range(192,std::size_t(-1));
    need(submit(count,7)==1,"CPU fallback destination retained stale WORLD bytes");
    worker.invalidate_range(8,0);worker.invalidate_range(std::size_t(-1),2);
    need(submit(count,7)==0,"Out-of-prefix invalidation touched valid blocks");
    need(submit(97,7,true)==0,"Shorter identical prefix changed");
    for(std::size_t i=97;i<count;++i)out[i].material=~0u;
    need(submit(count,7,true)>=count-97,"An overwritten partial UI tail was reused");
    out[0].material=~0u;
    need(submit(count,8)==count,"New buffer generation reused old destination bytes");
    worker.invalidate();
    need(submit(count,8)==count,"Explicit invalidation retained stale bytes");
    need(submit(count,0)==count && submit(count,8)==count,"An uncached copy left a live shadow");
    need(submit(0,8)==0 && submit(count,8)==count,"Empty prefix retained an obsolete tail");
    {
        FrameVertexUploadPlan<unsigned> plan(false);plan.append_raw(source);
        auto abandoned=worker.start(plan,out.data(),count,0,8);
    }
    need(submit(count,8)==count,"Abandoned ticket committed a retained prefix");
    const std::array<std::span<const Vertex>,1> short_input{std::span{source}.first(1)};
    bool rejected=false;
    try{(void)PresentationCopyWorkerTestAccess::truncated(worker,short_input,out.data()).finish();}
    catch(const FormatError&){rejected=true;}
    need(rejected && submit(count,7)==count,"Failed retained copy left a partial prefix");
    {
        // Oversize jobs stream the entire requested input and retain no proof.
        constexpr auto large=limit/sizeof(Vertex)+1;
        std::vector<Vertex> destination(large);
        FrameVertexUploadPlan<unsigned> plan(false);
        while(plan.size()<large)plan.append_raw(source);
        const auto result=worker.start(plan,destination.data(),large,0,9).finish();
        need(result.uploaded_vertices==large && worker.retained_bytes()<=limit,
            "Oversize prefix exceeded the cap or skipped a full upload");
        for(std::size_t i=0;i<large;++i)
            need(!std::memcmp(&destination[i],&source[i%count],sizeof(Vertex)),"Oversize fallback lost vertex data");
    }
    need(submit(count,7)==count,"Oversize fallback retained a stale prefix");
}
}
int main()try {
    Fp initial;
    retained_prefix_tests();
    std::vector<Vertex> a(17),b(19),ui(6);unsigned seed=0x1376c0;
    for(auto *bank:{&a,&b,&ui})for(auto &x:std::as_writable_bytes(std::span{*bank})) {
        seed=seed*1664525u+1013904223u;x=std::byte(seed>>24);
    }
    PresentationCopyWorker worker;std::optional<std::thread::id> executor;
    unsigned checks{};
    for(unsigned frame=0;frame<64;++frame) {
        FrameVertexUploadPlan<unsigned> plan(frame%2);
        plan.append(0,a);plan.append(0,a);plan.append(1,b);
        const auto prefix=plan.size();plan.append_raw(ui);
        std::vector<Vertex> actual(plan.size()),expected(plan.size());
        std::fesetround(frame%2?FE_DOWNWARD:FE_TONEAREST);errno=EDOM;const Fp before;
        auto copy=worker.start(plan,actual.data(),prefix);
        ui.front().material=frame; // Only the excluded UI tail is editable.
        const auto result=copy.finish();
        need(before.same(),"Presentation copy changed render-owner FP/errno state");
        plan.copy_to(actual.data()+prefix,prefix,plan.size()-prefix);plan.copy_to(expected.data());
        need(!std::memcmp(actual.data(),expected.data(),actual.size()*sizeof(Vertex)),"Worker prefix/UI tail changed complete upload bytes");
        need(result.executor!=std::this_thread::get_id(),"Presentation copy still executes on the render-owner thread");
        if(executor)need(*executor==result.executor,"Presentation worker was recreated between frames");else executor=result.executor;
        need(result.vertices==prefix && result.uploaded_vertices==prefix && result.end_ns>=result.begin_ns,
            "Worker completion lost its actual copied range/timing");
        ++checks;
    }
    FrameVertexUploadPlan<unsigned> empty(false);auto zero=worker.start(empty,nullptr,0);need(zero.finish().vertices==0,"Empty worker copy changed extent");
    bool rejected{};try{(void)worker.start(empty,nullptr,1);}catch(const FormatError&){rejected=true;}
    need(rejected,"Worker published an invalid borrowed range");
    FrameVertexUploadPlan<unsigned> plan(false);plan.append_raw(a);std::vector<Vertex> out(a.size());
    plan.copy_to(nullptr,0,0);plan.copy_to(nullptr,plan.size(),0);
    rejected=false;try{plan.copy_to(nullptr,0,1);}catch(const FormatError&){rejected=true;}
    need(rejected,"Ranged upload accepted a null nonempty destination");
    rejected=false;try{plan.copy_to(out.data(),plan.size(),1);}catch(const FormatError&){rejected=true;}
    need(rejected,"Ranged upload accepted an escaping tail");
    {
        auto pending=worker.start(plan,out.data(),plan.size());
        rejected=false;try{(void)worker.start(empty,nullptr,0);}catch(const FormatError&){rejected=true;}
        need(rejected,"A new handoff overwrote an outstanding ticket");
        auto moved=std::move(pending);need(!pending && bool(moved),"Moving the ticket duplicated its borrowed lifetime");
        (void)moved.finish();need(!moved,"Finished ticket still owns its frame");
    }
    FrameVertexUploadPlan<unsigned> segmented(false);segmented.append_raw(a);segmented.append_raw(b);segmented.append_raw(ui);
    std::vector<Vertex> all(segmented.size());segmented.copy_to(all.data());
    for(std::size_t first=0;first<=all.size();++first)for(std::size_t count=0;count<=all.size()-first;++count) {
        std::vector<Vertex> sub(count);segmented.copy_to(sub.data(),first,count);
        need(!count || !std::memcmp(sub.data(),all.data()+first,count*sizeof(Vertex)),"Segmented subrange changed vertex bytes at a chunk boundary");
    }
    {
        // The renderer publishes geometry before UI adjustment and pStencil
        // receiver expansion. Late appends must not extend the worker's span.
        FrameVertexUploadPlan<unsigned> late(false);
        late.append_raw(a);late.append_raw(b);
        const auto prefix=late.size()-1; // Exercise a boundary inside a chunk too.
        late.append_raw(ui);
        const auto at_launch=late.size();
        std::vector<Vertex> actual(at_launch+a.size()+b.size()+1),expected(actual.size());
        for(auto* storage:{&actual,&expected})
            for(auto& byte:std::as_writable_bytes(std::span{*storage}))byte=std::byte{0xa5};
        const auto frozen=late.freeze_chunks(2);
        auto pending=worker.start(late,actual.data(),prefix,2);
        ui.front().material^=7;
        late.append_raw(a);late.append_raw(b);
        need(pending.finish().vertices==prefix,"Late receivers changed the submitted copy length");
        need(frozen.size()==3 && frozen[2].data()==ui.data(),"Late receiver invalidated frozen chunk storage");
        rejected=false;
        try{(void)late.freeze_chunks(std::size_t(-1));}catch(const FormatError&){rejected=true;}
        need(rejected,"A second reservation could relocate frozen chunk storage");
        need(!std::memcmp(actual.data()+prefix,expected.data()+prefix,(actual.size()-prefix)*sizeof(Vertex)),
            "Worker touched the still-editable tail");
        late.copy_to(actual.data()+prefix,prefix,late.size()-prefix);
        late.copy_to(expected.data());
        need(!std::memcmp(actual.data(),expected.data(),actual.size()*sizeof(Vertex)),
            "Worker prefix and owner-appended tail differ from the complete plan or overwrote the guard");
    }
    {
        auto owner=std::make_unique<PresentationCopyWorker>();auto pending=owner->start(plan,out.data(),plan.size());
        owner.reset();need(pending.finish().vertices==a.size(),"Shutdown lost an outstanding copy");
    }
    need(!std::memcmp(out.data(),a.data(),a.size()*sizeof(Vertex)),"Shutdown freed a borrowed copy before completion");
    try{auto pending=worker.start(plan,out.data(),plan.size());throw 1;}catch(int){}
    need(!std::memcmp(out.data(),a.data(),a.size()*sizeof(Vertex)),"Exceptional scope failed to join its presentation copy");
    {
        const Fp before;
        auto failing=PresentationCopyWorkerTestAccess::start(worker,{},nullptr,[](FrameVertexChunks,void*,std::size_t) {
            errno=EFAULT;std::fesetround(FE_UPWARD);throw std::runtime_error("worker copy sentinel");
        });
        bool observed=false;try{(void)failing.finish();}catch(const std::runtime_error &error) {
            observed=std::string_view(error.what())=="worker copy sentinel";
        }
        need(observed,"Worker lost an asynchronous copy exception");
        need(before.same(),"Worker failure changed its render owner's FP/errno");
        auto recovery=worker.start(plan,out.data(),plan.size());(void)recovery.finish();
    }
    {
        struct HeldCopy {std::latch entered{1},release{1};bool finished{};} held;
        auto owner=std::make_unique<PresentationCopyWorker>();
        auto pending=PresentationCopyWorkerTestAccess::start(*owner,{},&held,[](FrameVertexChunks,void *p,std::size_t) {
            auto &h=*static_cast<HeldCopy*>(p);
            h.entered.count_down();h.release.wait();h.finished=true;
        });
        held.entered.wait(); // Handoff returned while the worker is still in its job.
        std::thread release([&]{held.release.count_down();});
        owner.reset();release.join();
        need(held.finished,"Worker teardown returned while a job still borrowed its frame");
        need(pending.finish().vertices==1,"Shutdown lost the joined job's completion");
    }
    initial.restore();std::cout<<"PASS "<<checks<<" exact segmented/deduplicated prefix+editable-tail frames, persistent separate executor, FP/errno, empty/error, unwind and pending shutdown\n";
    return 0;
}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}
