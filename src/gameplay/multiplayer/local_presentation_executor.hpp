#pragma once

#include "halo2/native_execution_lane.hpp"
#include "halo2/native_parallel.hpp"
#ifdef HALO2_ACCOUNT_NATIVE_FRAME
#include "halo2/detail/native_frame_accounting.hpp"
#endif
#include "local_view_jobs.hpp"
#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <cfenv>
#include <condition_variable>
#include <exception>
#include <functional>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

namespace halo2 {

// Optional diagnostics. Record each executor independently until join. Only
// count a match step's intersection with CPU preparation before Renderer::draw.
struct LocalPreparationIntervals {
    using Time=std::chrono::steady_clock::time_point;
    Time begin{},released{},submit{},finished{};
    Time command_begin{},command_ready{},command_end{};
    // Optional per-frame timing. The display records its endpoint after
    // the packet's local owners have retired and before signalling done.
    Time audio_end{},feedback_end{},display_end{},joined{};
    struct Sample {
        std::uint64_t jobs{},compute_ns{},overlap_ns{},wait_ns{},retries{};
    } sample;
    LocalViewJobTimes jobs;
    std::vector<std::pair<Time,Time>> steps;
    unsigned packets{},independent_packets{},sealed_roots{},pending_listeners{};
    // The renderer displays a previously prepared command. On this same
    // iteration gameplay can start another command after feedback and audio.
    // Track the two decisions separately, including catch-up steps.
    bool display_stepped{};
    struct Handoffs {
        std::uint64_t frames{},release_ns{},ready_ns{},prepare_ns{};
    };
    struct Totals {
        std::uint64_t frames{},steps{},overlapping_steps{},during_draw{};
        std::uint64_t packets{},independent_packets{},sealed_roots{},pending_listeners{};
        std::uint64_t prepare_ns{},independent_ns{},step_ns{},overlap_ns{},draw_overlap_ns{};
        std::uint64_t wake_ns{},ready_ns{},command_first{},display_first{};
        Handoffs stepped,repeated,command_stepped,command_idle;
        std::uint64_t post_ready_steps{};
        Sample sample;
        LocalViewJobTimes jobs;
    };
    void packet() {
        ++packets;
        independent_packets+=released!=Time{};
    }
    static std::uint64_t ns(Time first,Time last) {
        if(last<=first)return 0;
        return std::chrono::duration_cast<std::chrono::nanoseconds>(last-first).count();
    }
    void record(Totals& totals) const {
        if(begin==Time{} || released<begin || submit<released || finished<submit)
            throw std::logic_error("Unordered local preparation intervals");
        ++totals.frames;
        totals.packets+=packets;
        totals.independent_packets+=independent_packets;
        totals.sealed_roots+=sealed_roots;
        totals.pending_listeners+=pending_listeners;
        totals.prepare_ns+=ns(begin,submit);
        totals.independent_ns+=ns(released,submit);
        totals.jobs.add(jobs);
        totals.sample.jobs+=sample.jobs;
        totals.sample.compute_ns+=sample.compute_ns;
        totals.sample.overlap_ns+=sample.overlap_ns;
        totals.sample.wait_ns+=sample.wait_ns;
        totals.sample.retries+=sample.retries;
        if(command_begin!=Time{}) {
            if(command_begin<released || command_ready<command_begin || command_end<command_ready)
                throw std::logic_error("Unordered gameplay handoff");
            totals.wake_ns+=ns(released,command_begin);
            totals.ready_ns+=ns(begin,command_ready);
            totals.command_first+=command_end<=finished;
            totals.display_first+=command_end>finished;
            const auto handoff=[&](Handoffs& group) {
                ++group.frames;
                group.release_ns+=ns(begin,released);
                group.ready_ns+=ns(begin,command_ready);
                group.prepare_ns+=ns(begin,submit);
            };
            handoff(display_stepped?totals.stepped:totals.repeated);
            // Startup and deadline recovery can add steps to this same
            // vector before display preparation. Only a later step uses the
            // command handoff whose release and wake we just measured.
            const auto post=std::count_if(steps.begin(),steps.end(),
                [&](const auto& step){return step.first>=command_ready;});
            totals.post_ready_steps+=post;
            handoff(post?totals.command_stepped:totals.command_idle);
        }
        for(const auto& [start,stop]:steps) {
            if(stop<start)throw std::logic_error("Unordered local simulation step");
            const auto cpu=ns(std::max(start,released),std::min(submit,stop));
            const auto draw=ns(std::max(start,submit),std::min(finished,stop));
            ++totals.steps;
            totals.step_ns+=ns(start,stop);
            totals.overlapping_steps+=cpu!=0;
            totals.overlap_ns+=cpu;
            totals.during_draw+=draw!=0;
            totals.draw_overlap_ns+=draw;
        }
    }
};

// Preserve the display's arithmetic environment when an ordered operation
// is transferred to the command owner. No native state or input is borrowed.
struct LocalCommandContext {
    std::fenv_t environment;
    int error_number;
    LocalCommandContext() noexcept {capture();}
    void capture() noexcept {error_number=errno;std::fegetenv(&environment);}
    void restore() const noexcept {std::fesetenv(&environment);errno=error_number;}
};

// The command and display owners keep their native thread identities, including
// when audio must run between two display operations. Prior to release the
// display can lend a stack-bound request to the command owner. After release
// there can be no more requests, even if the command joins for a pause/resize.
class LocalPresentationExecutor final {
public:
    enum class FinishOrder { concurrent, command_first, display_first };
private:
    const std::thread::id command_=std::this_thread::get_id();
    std::unique_ptr<NativeExecutionLane> lane_;
    std::mutex mutex_;
    std::condition_variable wake_;
    struct Call {
        const std::function<void()>& work;
#ifdef HALO2_ACCOUNT_NATIVE_FRAME
        const execution_accounting::FrameScope::Phase phase=execution_accounting::FrameScope::current;
#endif
        std::exception_ptr error;
        LocalCommandContext context;
        explicit Call(const std::function<void()>& task):work(task) {}
        void invoke() noexcept {
#ifdef HALO2_ACCOUNT_NATIVE_FRAME
            // A borrowed command callback belongs to the display's
            // issuing phase. Restore the command owner before its next step.
            execution_accounting::FrameScope inherited(phase);
#endif
            context.restore();
            try {work();} catch(...) {error=std::current_exception();}
            context.capture();
        }
    };
    Call* request_{};
    // A new, immutable scene can be sampled on the command owner while
    // its native changes are applied on the display owner. The command
    // has no access to the live display. Its result and any exception
    // remain private until that adoption has succeeded.
    struct Sample {
        using Clock=std::chrono::steady_clock;
        LocalPreparationIntervals* times;
        Clock::time_point begin{},end{};
        std::exception_ptr error;
        bool ready{},claimed{},prepared{};
        explicit Sample(LocalPreparationIntervals* stats):times(stats){}
#if defined(__x86_64__) && !defined(_MSC_VER)
        struct State {
            int number=errno;
            LocalJobFlags flags;
            std::uint16_t control;
            State() noexcept {
                asm volatile("fnstcw %0":"=m"(control)::"memory");
            }
            bool masked() const noexcept {
                return (control&0x3fu)==0x3fu && (flags.sse&0x1f80u)==0x1f80u;
            }
            bool compatible(const State& next) const noexcept {
                return control==next.control && ((flags.sse^next.flags.sse)&~0x3fu)==0 &&
                    !(flags.sse&~next.flags.sse&0x3fu) && !(flags.x87&~next.flags.x87&0x3fu);
            }
        };
        std::optional<State> initial,result;
#endif
        void compute(const std::function<bool()>& work) noexcept {
#if defined(__x86_64__) && !defined(_MSC_VER)
            const LocalCommandContext command;
            if(times)begin=Clock::now();
            initial.emplace();
            if(initial->masked()) {
                try {prepared=work();}
                catch(...) {error=std::current_exception();}
                result.emplace();
            }
            if(times)end=Clock::now();
            command.restore();
#endif
        }
        bool accept(bool allowed) {
#if defined(__x86_64__) && !defined(_MSC_VER)
            const State display;
            // A native callback may have changed the display environment.
            // In that case replay on the display, with its actual controls.
            if(!allowed || !result || (!prepared && !error) || initial->number!=display.number ||
               !initial->compatible(display) || !initial->compatible(*result))return false;
            result->flags.merge();
            errno=result->number;
            if(error)std::rethrow_exception(std::exchange(error,nullptr));
            return true;
#else
            return false;
#endif
        }
    };
    std::optional<Sample> sample_;
    bool active_{},released_{},done_{},advanced_{};
    FinishOrder order_=FinishOrder::concurrent;

    void complete() {
        {
            std::lock_guard lock(mutex_);
            done_=true;
        }
        wake_.notify_one();
    }
    void serve(const std::function<void()>& advance) {
        std::unique_lock lock(mutex_);
        for(;;) {
            wake_.wait(lock,[&]{return request_ || released_ || done_;});
            if(released_) {
                if(order_==FinishOrder::display_first)
                    wake_.wait(lock,[&]{return done_;});
                lock.unlock();
                if(order_!=FinishOrder::command_first)advance();
                else {
                    // Guarantee progress on failures too, including a
                    // command fault after the display has lent its stack.
                    struct Notify {
                        LocalPresentationExecutor& owner;
                        ~Notify() {
                            std::lock_guard guard(owner.mutex_);
                            owner.advanced_=true;
                            owner.wake_.notify_one();
                        }
                    } notify{*this};
                    advance();
                }
                return;
            }
            if(done_)return;
            auto* call=request_;
            lock.unlock();
            call->invoke();
            lock.lock();
            request_=nullptr;
            wake_.notify_one();
        }
    }
public:
    explicit LocalPresentationExecutor(bool enabled) {
        if(enabled && NativeExecutionLane::available())lane_=std::make_unique<NativeExecutionLane>();
    }
    bool parallel() const noexcept {return bool(lane_);}
    // For finite scripted validation only. Interactive command callbacks
    // such as a resize can explicitly join the display.
    void test_finish_order(FinishOrder order) {
        require_joined();
        order_=order;
    }
    std::thread::id display() const noexcept {return lane_?lane_->executor():command_;}
    void require_display() const {
        if(std::this_thread::get_id()!=display())
            throw std::logic_error("Local presentation outside its display executor");
    }
    void require_command() const {
        if(std::this_thread::get_id()!=command_)
            throw std::logic_error("Local gameplay outside its command executor");
    }
    // A command may capture a successor during the independent tail. A
    // two-bank operation (new publication or lens retirement) must instead
    // wait for this frame's display and command work to have joined.
    void require_joined() const {
        require_command();
        if(active_)throw std::logic_error("Local presentation frame has not joined");
    }
    // Construction, retirement and isolated native operations. No borrowed
    // callbacks are admitted during these calls.
    void invoke(const std::function<void()>& work) {
        require_command();
        if(active_)throw std::logic_error("Nested local display invocation");
        if(lane_)lane_->run(work,[]{});
        else work();
    }
    void run(const std::function<void()>& frame,const std::function<void()>& advance,
             const std::function<bool()>& prepare={},LocalPreparationIntervals* times=nullptr) {
        require_command();
        if(active_)throw std::logic_error("Nested local presentation frame");
        active_=true;
        struct Reset {
            LocalPresentationExecutor& owner;
            ~Reset(){owner.sample_.reset();owner.active_=false;}
        } reset{*this};
        done_=released_=advanced_=false;
        if(!lane_) {
            frame();
            if(times)times->display_end=std::chrono::steady_clock::now();
            if(released_)advance();
            return;
        }
        if(prepare)sample_.emplace(times);
        lane_->run([&] {
            struct Finish {LocalPresentationExecutor& lane;~Finish(){lane.complete();}} finish{*this};
            frame();
            if(times)times->display_end=std::chrono::steady_clock::now();
        },[&]{
            if(sample_) {
                sample_->compute(prepare);
                {
                    std::lock_guard lock(mutex_);
                    sample_->ready=true;
                }
                wake_.notify_one();
            }
            serve(advance);
        });
    }
    // The display calls this immediately after validating the scene it
    // adopted. A false return keeps the ordinary inline sampling path.
    bool accept_sample(bool allowed=true) {
        require_display();
        if(!active_ || released_ || (sample_ && sample_->claimed))
            throw std::logic_error("Late or repeated local sample adoption");
        if(!sample_)return false;
        auto& sample=*sample_;
        auto* times=sample.times;
        const int saved=errno;
        const auto before=times?Sample::Clock::now():Sample::Clock::time_point{};
        {
            std::unique_lock lock(mutex_);
            wake_.wait(lock,[&]{return sample.ready;});
        }
        sample.claimed=true;
        if(times) {
            const auto ns=LocalPreparationIntervals::ns;
            ++times->sample.jobs;
            times->sample.compute_ns+=ns(sample.begin,sample.end);
            times->sample.overlap_ns+=ns(std::max(sample.begin,times->begin),std::min(before,sample.end));
            times->sample.wait_ns+=ns(before,Sample::Clock::now());
        }
        errno=saved;
        const bool accepted=sample.accept(allowed);
        if(times && !accepted)++times->sample.retries;
        return accepted;
    }
    void command(const std::function<void()>& work) {
        require_display();
        if(!active_ || released_ || (sample_ && !sample_->claimed))
            throw std::logic_error("Unordered local command request");
        if(!lane_) {work();return;}
        Call call(work);
        {
            std::unique_lock lock(mutex_);
            request_=&call;
            wake_.notify_one();
            wake_.wait(lock,[&]{return !request_;});
        }
        call.context.restore();
        if(call.error)std::rethrow_exception(call.error);
    }
    // Once feedback is accepted, no command work can wait for the host
    // packet, including post-step callbacks and a second catch-up tick.
    void release() {
        require_display();
        std::unique_lock lock(mutex_);
        if(!active_ || released_ || (sample_ && !sample_->claimed))
            throw std::logic_error("Unordered local presentation release");
        released_=true;
        wake_.notify_one();
        if(lane_ && order_==FinishOrder::command_first &&
           !wake_.wait_for(lock,std::chrono::seconds(30),[&]{return advanced_;}))
            throw std::runtime_error("Scripted gameplay did not retire before display");
    }
};

} // namespace halo2
