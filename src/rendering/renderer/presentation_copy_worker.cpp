#include "rendering/renderer/presentation_copy_worker.hpp"
#include <bit>
#include <bitset>
#include <chrono>
#include <condition_variable>
#include <exception>
#include <mutex>
#include <new>
#include <utility>

namespace halo2 {
namespace {
// The device allocation is write-only here. Match each frozen source piece
// against owned bytes at its physical vertex offset, independent of how the
// caller split or grouped the same stream this frame.
class VertexPrefix {
    using Changes=PresentationCopyWorker::Changes;
    static constexpr auto limit=Changes::bytes,block=Changes::block;
    std::bitset<limit/(block*sizeof(Vertex))+1> invalid_;
    static constexpr std::size_t maximum=(limit-sizeof(invalid_))/sizeof(Vertex);
    std::unique_ptr<std::byte[]> bytes_;
    std::size_t capacity_{},length_{};
    std::uint64_t generation_{};
public:
    void invalidate()noexcept {length_=0;}
    void invalidate_range(std::size_t first,std::size_t count)noexcept {
        if(!count || first>=length_)return;
        const auto last=first+std::min(count,length_-first)-1;
        for(auto i=first/block;i<=last/block;++i)invalid_[i]=true;
    }
    std::size_t retained_bytes()const noexcept {return capacity_*sizeof(Vertex);}
    bool prepare(std::uint64_t generation,std::size_t count)noexcept {
        if(!generation || !count || count>maximum){invalidate();return false;}
        if(generation_!=generation)invalidate();
        generation_=generation;
        if(count>capacity_) {
            // Release before growing so a replacement also respects the cap.
            invalidate();bytes_.reset();capacity_=0;
            const auto next=std::min(maximum,std::bit_ceil(count));
            bytes_.reset(new(std::nothrow) std::byte[next*sizeof(Vertex)]);
            if(!bytes_)return false;
            capacity_=next;
        }
        return true;
    }
    std::size_t upload(FrameVertexChunks chunks,void* destination,std::size_t count,Changes &changes) {
        auto* out=static_cast<std::byte*>(destination);
        std::size_t first{},written{};
        for(auto part:chunks) {
            while(!part.empty() && first<count) {
                const auto n=std::min({part.size(),count-first,block-first%block});
                const auto offset=first*sizeof(Vertex),size=n*sizeof(Vertex);
                auto* saved=bytes_.get()+offset;
                if(first+n>length_ || invalid_[first/block] || std::memcmp(saved,part.data(),size)) {
                    std::memcpy(out+offset,part.data(),size);
                    std::memcpy(saved,part.data(),size);
                    written+=n;
                    changes.dirty[first/block]=true;
                }
                first+=n;part=part.subspan(n);
            }
            if(first==count)break;
        }
        if(first!=count)throw FormatError("frame vertex copy exceeds its frozen chunks");
        // Shrinking retires the entire tail. It may be overwritten by UI or
        // late receiver uploads before the next frame grows again.
        length_=count;invalid_.reset();
        return written;
    }
};
}
struct PresentationCopyWorker::Impl {
    std::mutex mutex;
    std::condition_variable ready,done;
    std::uint64_t serial{},generation{};
    VertexPrefix prefix;
    bool occupied{},pending{},complete{},stopping{};
    FrameVertexChunks source{};
    void *destination{};
    std::size_t count{};
    Copy copy{};
    Result result;
    std::exception_ptr error;
    std::thread thread;
    Impl():thread([this]{run();}){}
    ~Impl(){stop();}
    static std::uint64_t now() {
        return std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count();
    }
    void run()noexcept {
        std::unique_lock lock(mutex);
        for(;;) {
            ready.wait(lock,[&]{return pending || stopping;});
            if(!pending)return;
            const auto job_source=source;auto *job_destination=destination;
            const auto job_count=count;const auto job_copy=copy;const auto job_generation=generation;
            pending=false;
            lock.unlock();
            const auto begin=now();std::exception_ptr failure;
            std::size_t uploaded=job_count;
            Changes changes;
            try {
                if(prefix.prepare(job_generation,job_count))uploaded=prefix.upload(job_source,job_destination,job_count,changes);
                else {job_copy(job_source,job_destination,job_count);changes.dirty.set();}
            } catch(...) {prefix.invalidate();failure=std::current_exception();}
            const Result finished{std::this_thread::get_id(),job_count,uploaded,begin,now(),changes};
            lock.lock();
            result=finished;error=failure;complete=true;
            done.notify_all();
        }
    }
    Result finish(std::uint64_t expected,bool commit=true) {
        std::unique_lock lock(mutex);
        if(!occupied || serial!=expected)throw FormatError("presentation copy ticket differs from its outstanding job");
        done.wait(lock,[&]{return complete;});
        const auto finished=result;const auto failure=error;
        if(!commit)prefix.invalidate();
        occupied=false;source={};destination=nullptr;copy=nullptr;
        lock.unlock();
        if(failure)std::rethrow_exception(failure);
        return finished;
    }
    void stop()noexcept {
        {
            std::lock_guard lock(mutex);stopping=true;
        }
        ready.notify_one();
        if(thread.joinable())thread.join();
    }
};
PresentationCopyWorker::Ticket::Ticket(std::shared_ptr<Impl> p,std::uint64_t n):impl_(std::move(p)),serial_(n){}
PresentationCopyWorker::Ticket::Ticket(Ticket&& b)noexcept:impl_(std::move(b.impl_)),serial_(b.serial_){}
auto PresentationCopyWorker::Ticket::operator=(Ticket&& b)noexcept->Ticket& {
    if(this!=&b){join();impl_=std::move(b.impl_);serial_=b.serial_;}return *this;
}
PresentationCopyWorker::Ticket::~Ticket(){join();}
auto PresentationCopyWorker::Ticket::finish()->Result {
    auto p=std::exchange(impl_,{});return p?p->finish(serial_):Result{};
}
void PresentationCopyWorker::Ticket::join()noexcept {
    auto p=std::exchange(impl_,{});
    if(p)try{(void)p->finish(serial_,false);}catch(...){/* Explicit finish observes errors; teardown still joins. */}
}
PresentationCopyWorker::PresentationCopyWorker():impl_(std::make_shared<Impl>()){}
PresentationCopyWorker::~PresentationCopyWorker(){impl_->stop();}
void PresentationCopyWorker::invalidate()noexcept {impl_->prefix.invalidate();}
void PresentationCopyWorker::invalidate_range(std::size_t first,std::size_t count)noexcept {
    impl_->prefix.invalidate_range(first,count);
}
std::size_t PresentationCopyWorker::retained_bytes()const noexcept {return impl_->prefix.retained_bytes();}
auto PresentationCopyWorker::enqueue(FrameVertexChunks source,void *destination,std::size_t count,Copy copy,
                                     std::uint64_t generation)->Ticket {
    std::unique_lock lock(impl_->mutex);
    if(impl_->stopping)throw FormatError("presentation copy worker has stopped");
    if(impl_->occupied)throw FormatError("presentation copy still owns an outstanding ticket");
    const auto serial=++impl_->serial;
    impl_->source=source;impl_->destination=destination;impl_->count=count;impl_->copy=copy;impl_->generation=generation;
    impl_->occupied=true;impl_->pending=true;impl_->complete=false;impl_->error=nullptr;
    lock.unlock();impl_->ready.notify_one();
    return Ticket{impl_,serial};
}
}
