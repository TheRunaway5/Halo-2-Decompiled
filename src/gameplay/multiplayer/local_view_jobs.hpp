#pragma once
#include "halo2/native_parallel.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <cerrno>
#include <cfenv>
#include <chrono>
#include <cstdint>
#include <exception>
#include <functional>
#include <optional>
#include <stdexcept>
#include <thread>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>
#if defined(__x86_64__) && !defined(_MSC_VER)
#include <xmmintrin.h>
#endif

namespace halo2 {
#if defined(__x86_64__) && !defined(_MSC_VER)
// fenv's aggregate exception mask cannot distinguish x87 and SSE faults.
// Keep both sets when a producer and its consumer use different threads.
struct LocalJobFlags {
    unsigned sse=_mm_getcsr();
    std::uint16_t x87;
    LocalJobFlags() noexcept {
        asm volatile("fnstsw %0":"=m"(x87)::"memory");
    }
    void merge() const noexcept {
        if(sse&0x3fu)_mm_setcsr(_mm_getcsr()|(sse&0x3fu));
        if(x87&0x3fu) {
            // In the 28-byte x87 environment, status starts at byte 4.
            std::array<std::uint32_t,7> saved;
            asm volatile("fnstenv %0":"=m"(saved)::"memory");
            saved[1]|=x87&0x3fu;
            asm volatile("fldenv %0"::"m"(saved):"memory");
        }
    }
};
#endif
struct LocalViewJobTimes {
    std::uint64_t jobs{},remote{},batch_ns{},wait_ns{},compute_ns{};
    std::uint64_t scene_batches{},scene_jobs{},scene_retries{},scene_overlap_ns{};
    void add(const LocalViewJobTimes& t) {
        jobs+=t.jobs;remote+=t.remote;batch_ns+=t.batch_ns;
        wait_ns+=t.wait_ns;compute_ns+=t.compute_ns;
        scene_batches+=t.scene_batches;scene_jobs+=t.scene_jobs;
        scene_retries+=t.scene_retries;scene_overlap_ns+=t.scene_overlap_ns;
    }
};

// The producers own immutable inputs and write disjoint results. Only the
// display executor runs the publishers. Each camera's stack remains live
// through finish() in prepare_local_views, including on an exception.
template<class... Results>
class LocalViewJobs {
    // One ordered batch for different camera products. A separate fork/join
    // per type would serialize one-view effects, water and hand poses.
    using Result=std::variant<Results...>;
    using Clock=std::chrono::steady_clock;
    using Time=Clock::time_point;
    // A persistent worker can have another producer's errno and flags.
    // Give each producer the same launch context, even on the caller.
    // Work which consumes a preceding job's side effects stays ordered.
    struct Environment {
        int error=errno;
        std::fenv_t fp{};
        Environment() {
            if(std::fegetenv(&fp)!=0)throw std::runtime_error("Cannot save camera arithmetic context");
        }
        void restore() const noexcept {
            if(std::fesetenv(&fp)!=0)std::terminate();
            errno=error;
        }
    };
#if defined(__x86_64__) && !defined(_MSC_VER)
    struct Launch : Environment {
        LocalJobFlags flags;
        std::uint16_t control;
        Launch() {asm volatile("fnstcw %0":"=m"(control)::"memory");}
        bool masked() const noexcept {
            return (control&0x3fu)==0x3fu && (flags.sse&0x1f80u)==0x1f80u;
        }
        bool matches(const Launch& next) const noexcept {
            return this->error==next.error && control==next.control && flags.sse==next.flags.sse &&
                   ((flags.x87^next.flags.x87)&0x3fu)==0;
        }
    };
#endif
    struct Producer {
        const Environment& launch;
        std::optional<int>& changed;
        const Environment worker{};
        ~Producer() {
            if(errno!=launch.error)changed=errno;
            // Preserve exception flags for native_parallel_for's merge.
            // feupdateenv can route x87 conditions to SSE or vice versa.
#if defined(__x86_64__) && !defined(_MSC_VER)
            const LocalJobFlags flags;
            worker.restore();
            flags.merge();
#else
            if(std::feupdateenv(&worker.fp)!=0)std::terminate();
            errno=worker.error;
#endif
        }
    };
    struct Task {
        unsigned camera;
        std::function<Result()> compute;
        std::function<void(Result&&)> publish;
        std::optional<Result> result;
        Time begin{},end{};
        bool remote{};
        std::optional<int> changed_errno{};
        bool replayable{};
#if defined(__x86_64__) && !defined(_MSC_VER)
        bool early{};
        std::optional<LocalJobFlags> flags{};
        std::exception_ptr failure{};
        // Keep tentative outputs, exceptions and arithmetic side effects
        // local. In particular, native_parallel_for must not merge flags
        // from an invalidated result or a failed display prerequisite.
        void prepare(const Launch& context) noexcept {
            try {
                const Environment saved;
                context.restore();
                try {result.emplace(compute());}
                catch(...) {failure=std::current_exception();}
                if(errno!=context.error)changed_errno=errno;
                flags.emplace();
                saved.restore();
            } catch(...) {failure=std::current_exception();}
        }
#endif
    };
    std::vector<Task> jobs_;
    bool sealed_{};
    static std::uint64_t ns(Time start,Time end) {
        return std::chrono::duration_cast<std::chrono::nanoseconds>(end-start).count();
    }
    void publish() {
        for(auto& job:jobs_)job.publish(std::move(*job.result));
        jobs_.clear();
    }
public:
    template<class Compute,class Publish>
    void add(unsigned camera,Compute compute,Publish publish) {
        if(sealed_ || camera>=4 || (!jobs_.empty() && camera<jobs_.back().camera))
            throw std::logic_error("Unordered local camera job");
        using Product=std::invoke_result_t<Compute&>;
        jobs_.push_back({camera,std::move(compute),
            [publish=std::move(publish)](Result&& result) mutable {
                publish(std::get<Product>(std::move(result)));
            },{}});
    }
    // Only repeatable reads over immutable, independent input qualify.
    // Persistent view plans, mutable banks and one-shot inputs use add().
    template<class Compute,class Publish>
    void add_replayable(unsigned camera,Compute compute,Publish publish) {
        static_assert(std::is_invocable_v<const Compute&>);
        add(camera,std::move(compute),std::move(publish));
        jobs_.back().replayable=true;
    }
    void finish(LocalViewJobTimes *times=nullptr) {
        if(std::exchange(sealed_,true))throw std::logic_error("Repeated local camera job batch");
        finish_sealed(times);
    }
private:
    void finish_sealed(LocalViewJobTimes* times) {
        if(jobs_.empty())return;
        const auto owner=std::this_thread::get_id();
        const auto start=times?Clock::now():Time{};
        {
            const Environment launch;
            // The native join finishes all producers before returning or
            // throwing. Apply errno changes in camera order in both cases.
            struct Merge {
                const std::vector<Task>& jobs;
                int initial;
                ~Merge() {
                    errno=initial;
                    for(const auto& job:jobs)if(job.changed_errno)errno=*job.changed_errno;
                }
            } merge{jobs_,launch.error};
            native_parallel_for(jobs_.size(),[&](std::size_t i) {
                auto& job=jobs_[i];
                if(times) {
                    job.remote=std::this_thread::get_id()!=owner;
                    job.begin=Clock::now();
                }
                Producer producer{launch,job.changed_errno};
                launch.restore();
                job.result.emplace(job.compute());
                if(times)job.end=Clock::now();
            });
        }
        if(times) {
            const auto joined=Clock::now();
            auto last=start;
            for(const auto& job:jobs_) {
                ++times->jobs;
                times->remote+=job.remote;
                times->compute_ns+=ns(job.begin,job.end);
                if(!job.remote)last=std::max(last,job.end);
            }
            times->batch_ns+=ns(start,joined);
            times->wait_ns+=ns(last,joined);
        }
        publish();
    }
public:
    // The display still owns all prerequisite writes. Only independent
    // products can start early. The ready edge also publishes the exact
    // arithmetic environment at the point the original batch would start.
    template<class Scene>
    void finish_with_scene(Scene&& scene,LocalViewJobTimes* times=nullptr,
                           [[maybe_unused]] bool keep_single_on_owner=false) {
        // The serial fallback also runs user code in scene(). Close the
        // batch before that callback can add work or submit it recursively.
        if(std::exchange(sealed_,true))throw std::logic_error("Repeated local camera job batch");
#if defined(__x86_64__) && !defined(_MSC_VER)
        if(std::any_of(jobs_.begin(),jobs_.end(),[](const Task& job){return job.replayable;}) &&
           native_parallel_workers()) {
            const Launch before;
            if(before.masked()) {
                const auto owner=std::this_thread::get_id();
                const auto start=times?Clock::now():Time{};
                Time scene_start{},scene_end{};
                std::atomic<bool> ready{};
                std::optional<Launch> launch;
                std::vector<Task*> dispatch;
                bool submitted{};
                try {
                    dispatch.reserve(jobs_.size());
                    for(auto& job:jobs_)if(job.replayable)dispatch.push_back(&job);
                    const auto independent=dispatch.size();
                    for(auto& job:jobs_)if(!job.replayable)dispatch.push_back(&job);
                    // A sole dependent job has no sibling to overlap after
                    // the scene. Let its producer continue on the display
                    // lane instead of waking a worker just to wait for it.
                    const bool owner_job=keep_single_on_owner && dispatch.size()==independent+1;
                    native_parallel_for_owner_first(dispatch.size()+1-owner_job,[&](std::size_t slot) {
                        if(!slot) {
                            submitted=true;
                            struct Release {
                                std::atomic<bool>& ready;
                                ~Release() {
                                    const int saved=errno;
                                    ready.store(true,std::memory_order_release);
                                    ready.notify_all();
                                    errno=saved;
                                }
                            };
                            {
                                Release release{ready};
                                if(times)scene_start=Clock::now();
                                scene();
                                launch.emplace();
                                if(times)scene_end=Clock::now();
                            }
                            if(!owner_job)return;
                            // The last dispatch entry was withheld from
                            // the pool. Run the ordinary context capture,
                            // failure staging and timing once, after ready.
                            slot=dispatch.size();
                        }
                        auto& job=*dispatch[slot-1];
                        if(!job.replayable && !owner_job) {
                            // A futex racing the display's wake can set
                            // EAGAIN. It is not a camera error, especially
                            // if the failed scene never opened this task.
                            const int saved=errno;
                            ready.wait(false,std::memory_order_acquire);
                            errno=saved;
                        }
                        job.early=!ready.load(std::memory_order_acquire);
                        if(!job.early && !launch)return; // Scene failure takes precedence.
                        if(times) {
                            job.remote=std::this_thread::get_id()!=owner;
                            job.begin=Clock::now();
                        }
                        job.prepare(job.early?before:*launch);
                        if(times)job.end=Clock::now();
                    });
                } catch(...) {
                    // Queue allocation failed before the display callback.
                    if(!submitted)scene();
                    throw;
                }
                if(times) {
                    ++times->scene_batches;
                    const auto joined=Clock::now();
                    auto last=scene_end,covered=scene_start;
                    std::sort(dispatch.begin(),dispatch.end(),[](auto a,auto b){return a->begin<b->begin;});
                    for(const auto* job:dispatch) {
                        ++times->jobs;
                        times->remote+=job->remote;
                        times->compute_ns+=ns(job->begin,job->end);
                        if(!job->remote)last=std::max(last,job->end);
                        if(job->early)++times->scene_jobs;
                        // Count the union of overlapping time, not the sum
                        // of CPU time on workers running simultaneously.
                        auto begin=std::max(covered,job->begin),end=std::min(scene_end,job->end);
                        if(begin<end) {
                            times->scene_overlap_ns+=ns(begin,end);
                            covered=end;
                        }
                    }
                    times->batch_ns+=ns(start,joined)-ns(scene_start,scene_end);
                    times->wait_ns+=ns(last,joined);
                }
                if(!before.matches(*launch))for(auto& job:jobs_)if(job.early) {
                    job.result.reset();
                    job.failure=nullptr;
                    job.changed_errno.reset();
                    job.flags.reset();
                    const auto retry=times?Clock::now():Time{};
                    job.prepare(*launch);
                    if(times) {
                        ++times->scene_retries;
                        const auto spent=ns(retry,Clock::now());
                        times->compute_ns+=spent;
                        times->batch_ns+=spent;
                    }
                }
                launch->restore();
                for(const auto& job:jobs_) {
                    if(job.changed_errno)errno=*job.changed_errno;
                    if(job.flags)job.flags->merge();
                }
                for(const auto& job:jobs_)if(job.failure)std::rethrow_exception(job.failure);
                publish();
                return;
            }
        }
#endif
        scene();
        finish_sealed(times);
    }
};
}
