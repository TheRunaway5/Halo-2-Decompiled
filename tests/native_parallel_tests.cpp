#include "halo2/native_execution_lane.hpp"
#include "halo2/native_parallel.hpp"
#include <array>
#include <atomic>
#include <chrono>
#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>
#include <xmmintrin.h>

namespace {
int failures=0;
void need(bool condition,const std::string& message) {
    if(!condition){++failures;std::cerr<<"FAIL: "<<message<<'\n';}
}
float divide(float a,float b){volatile float x=a,y=b;volatile float z=x/y;return z;}
std::uint16_t x87_status(){std::uint16_t word;asm volatile("fnstsw %0":"=m"(word));return word;}
long double x87_divide(long double a,long double b){volatile long double x=a,y=b;volatile long double z=x/y;return z;}

void error_retirement() {
    using namespace halo2;
    struct Payload {
        unsigned index;
        std::weak_ptr<std::atomic<unsigned>> cleanup;
        ~Payload() {
            if(index==0)return;
            if(auto calls=cleanup.lock()) {
                // The discarded error can release owners that use the pool.
                native_parallel_for(4,[&](std::size_t){++*calls;});
                _mm_setcsr((_mm_getcsr()^0x6000u)&~0x3fu);
                asm volatile("fnclex");
                errno=EIO;
            }
        }
    };
    NativeExecutionLane lane;
    const auto saved=_mm_getcsr();
    for(unsigned mode=0;mode<3;++mode) {
        auto cleanup=std::make_shared<std::atomic<unsigned>>(0);
        std::array<std::weak_ptr<Payload>,2> errors;
        const auto fail=[&](std::size_t i) {
            auto p=std::make_shared<Payload>(unsigned(i),cleanup);
            errors[i]=p;
            if(!i) {
                (void)divide(1.f,0.f);
                (void)x87_divide(1.L,0.L);
                errno=EDOM;
            }
            throw p;
        };
        _mm_setcsr(saved&~0x3fu);
        asm volatile("fnclex");
        errno=0;
        try {
            if(mode==0)native_parallel_for_owner_first(2,fail);
            if(mode==1)native_overlap_run([&]{fail(0);},[&]{fail(1);});
            if(mode==2)lane.run([&]{fail(0);},[&]{fail(1);});
            need(false,"task error lost");
        }catch(const std::shared_ptr<Payload>& first) {
            const auto flags=_mm_getcsr();
            need(errno==EDOM && (flags&0x6004u)==((saved&0x6000u)|4u) &&
                 (x87_status()&4u),"error cleanup changed the merged job environment");
            need(first->index==0 && *cleanup==4,"retire discarded errors before rethrow");
        }
        need(errors[0].expired() && errors[1].expired(),"error survived the completed submission");
    }
    _mm_setcsr(saved);
    asm volatile("fnclex");
    errno=0;
}
}

int main() {
    using halo2::native_parallel_for;
    // HALO2_REFERENCE_SERIAL_NATIVE runs every task inline; all semantic
    // checks below still apply.
    const bool workers=halo2::native_parallel_workers()>0;
    need(workers || std::getenv("HALO2_REFERENCE_SERIAL_NATIVE"),"host provides worker threads");

    // Ordered outputs equal inline execution, and work spreads across threads.
    std::vector<float> parallel(64),serial(64);
    std::vector<std::thread::id> owners(64);
    native_parallel_for(64,[&](std::size_t i){
        float x=float(i)+.5f;for(int k=0;k<20000;++k)x=x*1.0000001f+1e-7f;
        parallel[i]=x;owners[i]=std::this_thread::get_id();
    });
    for(std::size_t i=0;i<64;++i){float x=float(i)+.5f;for(int k=0;k<20000;++k)x=x*1.0000001f+1e-7f;serial[i]=x;}
    need(parallel==serial,"parallel results equal inline results");
    bool off_caller=false;for(const auto& id:owners)off_caller|=id!=std::this_thread::get_id();
    need(off_caller || !workers,"at least one task ran on a worker");

    // Workers inherit the caller's rounding control; inline values agree.
    const auto saved=_mm_getcsr();
    _mm_setcsr((saved&~0x6000u)|0x6000u); // round toward zero, flags kept
    std::vector<float> rz(32);
    native_parallel_for(rz.size(),[&](std::size_t i){rz[i]=divide(1.f,float(i+3));});
    for(std::size_t i=0;i<rz.size();++i)need(rz[i]==divide(1.f,float(i+3)),"worker uses caller rounding mode");
    _mm_setcsr(saved);

    // Sticky SSE flags raised only on workers reach the caller after the join.
    _mm_setcsr(saved&~0x3fu);
    native_parallel_for(16,[&](std::size_t i){
        if(i==11)(void)divide(1.f,0.f);       // ZE
        else (void)divide(1.f,3.f);           // PE
    });
    const auto flags=_mm_getcsr()&0x3fu;
    need((flags&0x04u)!=0,"divide-by-zero flag merged");
    need((flags&0x20u)!=0,"precision flag merged");
    need((flags&~0x24u)==0,"no unrelated flags appear");
    _mm_setcsr(saved);

    // x87 sticky flags merge as well.
    asm volatile("fnclex");
    native_parallel_for(8,[&](std::size_t i){if(i==5)(void)x87_divide(1.L,0.L);});
    need((x87_status()&0x04u)!=0,"x87 divide-by-zero flag merged");
    asm volatile("fnclex");

    // errno ends at the last change in task order, as inline execution would.
    errno=0;
    native_parallel_for(12,[&](std::size_t i){if(i==2)errno=EDOM;if(i==9)errno=ERANGE;});
    need(errno==ERANGE,"errno takes the last change in task order");
    errno=0;

    // The first failing task's exception is rethrown after every task runs.
    std::atomic<int> ran{0};
    try {
        native_parallel_for(20,[&](std::size_t i){
            ++ran;
            if(i==4)throw std::runtime_error("four");
            if(i==13)throw std::runtime_error("thirteen");
        });
        need(false,"exception propagated");
    } catch(const std::runtime_error& error) {
        need(std::string(error.what())=="four","first exception in task order is rethrown");
    }
    need(ran==20,"every task finished before rethrow");

    if(workers) {
        error_retirement();
        // vector rejects this size before allocating. A rejected submission
        // must leave no callback for the next set of display jobs.
        const auto too_many=std::vector<std::exception_ptr>{}.max_size()+1;
        std::atomic<unsigned> rejected{},completed{};
        const std::function<void(std::size_t)> invalid=[&](std::size_t){++rejected;};
        for(unsigned trial=0;trial<32;++trial) {
            try {
                if(trial&1)halo2::native_parallel_for_owner_first(too_many,invalid);
                else native_parallel_for(too_many,invalid);
                need(false,"oversized submission should fail before running");
            } catch(const std::length_error&) {}
            halo2::native_parallel_for_owner_first(4,[&](std::size_t){++completed;});
        }
        need(rejected==0 && completed==128,"only published generations run after a failed submission");
    }

    // Nested calls run inline on the calling task's thread.
    std::vector<int> nested(8,0);
    native_parallel_for(4,[&](std::size_t i){
        const auto self=std::this_thread::get_id();bool same=true;
        native_parallel_for(2,[&](std::size_t j){same&=std::this_thread::get_id()==self;nested[i*2+j]=int(i*2+j);});
        need(same,"nested tasks stay on their caller thread");
    });
    for(int i=0;i<8;++i)need(nested[i]==i,"nested outputs complete");

    // Reserving index zero keeps display-only callbacks on their owner.
    // No worker may inherit that callback in the race to claim a task.
    for(unsigned trial=0;trial<64;++trial) {
        const auto owner=std::this_thread::get_id();
        std::atomic<bool> remote{};
        std::atomic<unsigned> calls{};
        errno=0;
        try {
            halo2::native_parallel_for_owner_first(9,[&](std::size_t i) {
                ++calls;
                if(!i) {
                    if(owner!=std::this_thread::get_id())throw 99;
                    const auto stop=std::chrono::steady_clock::now()+std::chrono::seconds(2);
                    while(workers && !remote && std::chrono::steady_clock::now()<stop)
                        std::this_thread::yield();
                    halo2::native_parallel_for_owner_first(3,[&](std::size_t) {
                        if(owner!=std::this_thread::get_id())throw 100;
                    });
                    errno=EDOM;
                    if(trial&1)throw 0;
                } else if(owner!=std::this_thread::get_id())remote=true;
                if(i==8){errno=ERANGE;throw 8;}
            });
            need(false,"owner-first batch lost a failure");
        } catch(int index) {
            need(index==((trial&1)?0:8),"owner-first failure order");
        }
        need(calls==9 && remote==workers && errno==ERANGE,"owner-first join or errno");
    }

    // native_overlap_run: the job runs on the overlap thread while overlap
    // runs on the caller; results, FP sticky flags, errno and exceptions
    // behave as if job then overlap had run inline.
    {
        using halo2::native_overlap_run;
        const auto self=std::this_thread::get_id();
        std::thread::id job_thread,overlap_thread;std::atomic<int> order{};int job_order=0,overlap_order=0;
        native_overlap_run([&]{job_thread=std::this_thread::get_id();job_order=++order;},
                           [&]{overlap_thread=std::this_thread::get_id();overlap_order=++order;});
        need(overlap_thread==self,"overlap runs on the calling thread");
        need(job_thread!=self || !workers,"job runs on the overlap thread");
        need(job_order && overlap_order,"job and overlap both ran before the call returned");
        using halo2::native_overlap_finished_by;
        using namespace std::chrono_literals;
        using Clock=std::chrono::steady_clock;
        need(native_overlap_finished_by(Clock::now()),"no pending job outside overlap");
        std::atomic<bool> release{!workers};
        unsigned ticks=0;
        native_overlap_run([&] {
            release.wait(false);
        },[&] {
            // Keep this job outstanding across several owner deadlines. An
            // early wakeup or serial execution cannot create extra ticks.
            for(int i=0;i<3;++i) {
                const auto deadline=Clock::now()+1ms;
                if(native_overlap_finished_by(deadline))break;
                need(Clock::now()>=deadline,"deadline did not fire early");
                ++ticks;
            }
            release.store(true);release.notify_one();
            need(native_overlap_finished_by(Clock::now()+5s),"completion wakes timed wait");
            need(native_overlap_finished_by(Clock::now()),"completion remains observable until join");
        });
        need(ticks==(workers?3u:0u),"independent deadlines while a job is outstanding");
        if(workers)try {
            native_overlap_run([]{throw std::runtime_error("timed job");},[&] {
                need(native_overlap_finished_by(Clock::now()+5s),"failed job wakes timed wait");
            });
            need(false,"timed wait consumed the job exception");
        }catch(const std::runtime_error& e){need(std::string(e.what())=="timed job","deferred job exception reaches join");}
        // SSE sticky flags raised by the job are present on the caller afterwards.
        _mm_setcsr(_mm_getcsr()&~0x3fu);
        native_overlap_run([&]{volatile float z=divide(1.f,0.f);(void)z;},[]{});
        need(_mm_getcsr()&0x4u,"job's SSE divide-by-zero flag merged into the caller");
        _mm_setcsr(_mm_getcsr()&~0x3fu);
        asm volatile("fnclex");
        native_overlap_run([&]{volatile long double z=x87_divide(1.0L,0.0L);(void)z;},[]{});
        need(x87_status()&0x4u,"job's x87 divide-by-zero flag merged into the caller");
        asm volatile("fnclex");
        // errno: the job's change applies unless overlap changed errno itself (the later change).
        errno=0;native_overlap_run([]{errno=EIO;},[]{});need(errno==EIO,"job errno change applied");
        errno=0;native_overlap_run([]{errno=EIO;},[]{errno=ENOENT;});need(errno==ENOENT,"overlap's later errno change wins");
        errno=0;native_overlap_run([]{},[]{});need(errno==0,"untouched errno stays");
        // Exceptions: the job's first, else overlap's; the other side still completes.
        bool overlap_done=false;
        try{native_overlap_run([]{throw std::runtime_error("job");},[&]{overlap_done=true;});need(false,"job exception propagated");}
        catch(const std::runtime_error& e){need(std::string(e.what())=="job","job exception rethrown");}
        const auto* forced=std::getenv("HALO2_REFERENCE_SERIAL_NATIVE");
        // The serial reference invokes job() first. An exception stops
        // there, while an already launched concurrent overlap must join.
        need(overlap_done==!(forced && *forced),"overlap exception completion order");
        bool job_done=false;
        try{native_overlap_run([&]{job_done=true;},[]{throw std::runtime_error("overlap");});need(false,"overlap exception propagated");}
        catch(const std::runtime_error& e){need(std::string(e.what())=="overlap","overlap exception rethrown");}
        need(job_done,"job completed despite the overlap's exception");
        try{native_overlap_run([]{throw std::runtime_error("job");},[]{throw std::runtime_error("overlap");});need(false,"exception propagated");}
        catch(const std::runtime_error& e){need(std::string(e.what())=="job","job exception precedes overlap's");}
        // The job may use the pool; nested parallel_for inside the overlap stays inline-consistent.
        std::vector<int> out(16,0);
        native_overlap_run([&]{native_parallel_for(16,[&](std::size_t i){out[i]=int(i)*3;});},[]{});
        bool ok=true;for(int i=0;i<16;++i)ok&=out[i]==i*3;need(ok,"job used the worker pool");
        // Nesting is rejected on either side; the primitive stays usable afterwards.
        try{native_overlap_run([&]{native_overlap_run([]{},[]{});},[]{});need(!workers,"nested job call rejected");}
        catch(const std::logic_error&){need(true,"nested job call rejected");}
        try{native_overlap_run([]{},[&]{native_overlap_run([]{},[]{});});need(!workers,"nested overlap call rejected");}
        catch(const std::logic_error&){need(true,"nested overlap call rejected");}
        int after=0;native_overlap_run([&]{after=1;},[]{});need(after==1,"overlap thread reusable after a rejected nesting");
        // native_overlap_join: from overlap, the job has finished on return;
        // its flags are visible at once and its exception surfaces there.
        {
            using halo2::native_overlap_join;
            native_overlap_join();need(true,"join outside an overlap is a no-op");
            std::atomic<int> job_state{0};int seen=-1;
            native_overlap_run([&]{std::this_thread::sleep_for(std::chrono::milliseconds(20));job_state=1;},
                               [&]{native_overlap_join();seen=job_state.load();native_overlap_join();});
            need(seen==1,"join waits for the job");
            _mm_setcsr(_mm_getcsr()&~0x3fu);bool flagged=false;
            native_overlap_run([&]{volatile float z=divide(1.f,0.f);(void)z;},
                               [&]{native_overlap_join();flagged=_mm_getcsr()&0x4u;});
            need(flagged,"job's SSE flag merged at the join");
            _mm_setcsr(_mm_getcsr()&~0x3fu);
            bool after_join=false;
            try{native_overlap_run([]{throw std::runtime_error("job");},[&]{native_overlap_join();after_join=true;});
                need(false,"joined job exception propagated");}
            catch(const std::runtime_error& e){need(std::string(e.what())=="job","job exception rethrown once from the join");}
            need(!after_join,"join rethrew the job's exception inside overlap");
            int reused=0;native_overlap_run([&]{reused=1;},[]{native_overlap_join();});need(reused==1,"overlap thread reusable after a join");
            errno=0;native_overlap_run([]{errno=EIO;},[]{native_overlap_join();});need(errno==EIO,"job errno change still applied after a join");
        }
        // native_overlap_run2: two jobs on two distinct threads, overlap on the caller.
        {
            using halo2::native_overlap_run2;
            std::thread::id a,b,c;
            native_overlap_run2([&]{a=std::this_thread::get_id();},[&]{b=std::this_thread::get_id();},[&]{c=std::this_thread::get_id();});
            need(c==self,"overlap2 runs overlap on the caller");
            need(!workers || (a!=self && b!=self && a!=b),"overlap2 jobs run on two distinct threads");
            _mm_setcsr(_mm_getcsr()&~0x3fu);
            native_overlap_run2([]{},[&]{volatile float z=divide(1.f,0.f);(void)z;},[]{});
            need(_mm_getcsr()&0x4u,"second job's SSE flag merged into the caller");
            _mm_setcsr(_mm_getcsr()&~0x3fu);
            try{native_overlap_run2([]{},[]{throw std::runtime_error("second");},[]{throw std::runtime_error("overlap");});need(false,"overlap2 exception propagated");}
            catch(const std::runtime_error& e){need(std::string(e.what())=="second","second job's exception precedes overlap's");}
            try{native_overlap_run2([]{throw std::runtime_error("first");},[]{throw std::runtime_error("second");},[]{});need(false,"overlap2 exception propagated");}
            catch(const std::runtime_error& e){need(std::string(e.what())=="first","first job's exception precedes the others");}
            std::atomic<int> done{0};
            native_overlap_run2([&]{done|=1;},[&]{done|=2;},[&]{done|=4;});
            need(done==7,"overlap2 reusable after exceptions");
        }
    }

    if(failures)return 1;
    std::cout<<"native_parallel: all checks passed\n";
    return 0;
}
