#pragma once
#include "local_view_jobs.hpp"
#include <array>
#include <chrono>
#include <functional>
#include <optional>
#include <stdexcept>
#include <thread>

namespace halo2 {

// The display's scene adapters keep their executor and their order. A local
// frame can finish their fallback poses and material slots after releasing
// the native receipt. Every callback borrows the enclosing frame, never a
// per-view stack or a live command bank.
class LocalScenePreparation final {
    using Clock=std::chrono::steady_clock;
public:
    struct Totals {
        std::uint64_t frames{},calls{},ns{};
    };
private:
    const std::thread::id owner_=std::this_thread::get_id();
    Totals* times_;
    bool deferred_{},finished_{};
    std::array<std::function<void()>,6> tasks_;
    std::size_t count_{};
#if defined(__x86_64__) && !defined(_MSC_VER)
    struct Environment {
        int error=errno;
        LocalJobFlags flags;
        std::fenv_t fp;
        bool capture() noexcept {
            std::uint16_t control;
            asm volatile("fnstcw %0":"=m"(control)::"memory");
            return (control&0x3fu)==0x3fu && (flags.sse&0x1f80u)==0x1f80u &&
                   std::fegetenv(&fp)==0;
        }
    };
    std::optional<Environment> launch_;
    // Restore the caller even when an adapter throws. Later errno changes
    // win, and only exceptions newly raised by these operations are merged.
    struct Restore {
        const Environment& launch;
        int error=errno;
        std::fenv_t saved;
        explicit Restore(const Environment& context):launch(context) {
            if(std::fegetenv(&saved)!=0 || std::fesetenv(&launch.fp)!=0)
                throw std::runtime_error("Cannot install display scene arithmetic");
            errno=launch.error;
        }
        ~Restore() {
            const auto result=errno;
            LocalJobFlags added;
            added.x87&=~launch.flags.x87;
            added.sse&=~launch.flags.sse;
            if(std::fesetenv(&saved)!=0)std::terminate();
            added.merge();
            errno=error==launch.error?result:error;
        }
    };
#endif
    void require_open() const {
        if(owner_!=std::this_thread::get_id() || finished_)
            throw std::logic_error("Foreign or retired local scene preparation");
    }
    template<class Work> void invoke(const Work& work) {
        if(!times_){work();return;}
        const auto start=Clock::now();
        work();
        times_->ns+=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-start).count();
        ++times_->calls;
    }
public:
    explicit LocalScenePreparation(bool defer,Totals* ordered=nullptr,Totals* delayed=nullptr) {
#if defined(__x86_64__) && !defined(_MSC_VER)
        if(defer)deferred_=launch_.emplace().capture();
#else
        (void)defer;
#endif
        times_=deferred_?delayed:ordered;
        if(times_)++times_->frames;
    }
    LocalScenePreparation(const LocalScenePreparation&)=delete;
    LocalScenePreparation& operator=(const LocalScenePreparation&)=delete;

    bool deferred() const noexcept {return deferred_;}
    template<class Work> void add(Work work) {
        require_open();
        if(!deferred_){invoke(work);return;}
        if(count_>=tasks_.size())throw std::logic_error("Too many local scene preparation stages");
        tasks_[count_++]=std::move(work);
    }
    void finish() {
        require_open();
        finished_=true;
        if(!deferred_)return;
#if defined(__x86_64__) && !defined(_MSC_VER)
        const Restore restore(*launch_);
        for(std::size_t i=0;i<count_;++i)invoke(tasks_[i]);
#endif
    }
};

} // namespace halo2
