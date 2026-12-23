#pragma once
#include <chrono>
#include <cstdint>

namespace halo2 {
// A bounded input capture can exercise the same published tick at several
// interpolation fractions. The requested reference fraction is the phase
// within each sample, so a phase of 0.5 visits each interval's midpoint.
class ReferenceRenderSamples {
    unsigned count_{1},index_{};
public:
    explicit ReferenceRenderSamples(unsigned count):count_(count),index_(count-1) {}
    bool advance() {
        if(++index_==count_)index_=0;
        return index_==0;
    }
    float fraction(float phase)const{return (float(index_)+phase)/float(count_);}
    float elapsed(float period)const{return period/float(count_);}
    bool multiple()const{return count_>1;}
    unsigned sample_number()const{return index_+1;}
};

// Offline multiplayer advances at the title's 30 Hz. Count absolute deadlines
// rather than adding rounded per-frame seconds. Presentation may clamp its
// particle / camera delta independently of the pending input commands.
class LocalSimulationClock {
    using Clock=std::chrono::steady_clock;
    using Tick=std::chrono::duration<std::int64_t,std::ratio<1,30>>;
    using Phase=std::chrono::duration<std::int64_t,std::ratio<1,30000000000LL>>;
    static constexpr auto period=std::chrono::duration_cast<Phase>(Tick{1}).count();
    Clock::time_point origin_;
    std::int64_t available_{},consumed_{},phase_{};
public:
    explicit LocalSimulationClock(Clock::time_point origin):origin_(origin) {}
    void sample(Clock::time_point now) {
        const auto elapsed=std::chrono::duration_cast<Phase>(now-origin_).count();
        available_=elapsed/period;
        phase_=elapsed%period;
    }
    bool due() const {return consumed_<available_;}
    void consumed() {++consumed_;}
    Clock::time_point deadline() const {
        return origin_+std::chrono::ceil<Clock::duration>(Tick{consumed_+1});
    }
    // Rendering borrows the two completed endpoints. Measure the phase at
    // presentation time, independently of the last input poll. A deadline
    // reached during preparation may expose the new endpoint, never extrapolate
    // beyond it or acknowledge a command that hasn't been simulated.
    double presentation_fraction(Clock::time_point at) const {
        const auto phase=std::chrono::duration_cast<Phase>(at-origin_).count()-consumed_*period;
        if(phase<=0)return 0.;
        return phase>=period?1.:double(phase)/double(period);
    }
    // A minimized or unavailable drawable may throttle window polling, but
    // it must never schedule a sleep across the next command boundary.
    Clock::time_point poll_by(Clock::time_point now,std::chrono::milliseconds maximum) const {
        const auto next=deadline();
        return next<now+maximum?next:now+maximum;
    }
    // Completion may become visible after a deadline. An update can itself
    // span the next deadline. Drain those commands before sampling a view,
    // without waiting on the same completion again or for a future tick.
    template<class Wait,class Now,class Ready,class Service>
    bool service(Wait&& wait,Now&& now,Ready&& ready,Service&& advance) const {
        bool advanced=false,done=false;
        while(ready()) {
            const auto next=deadline();
            if(!done)done=wait(next);
            if(done && now()<next)break;
            advance();
            advanced=true;
            if(done && deadline()==next)break;
        }
        return advanced;
    }
    // A capture boundary can stop a batch with more ticks already due.
    double fraction() const {return due()?1.:double(phase_)/double(period);}
};
}
