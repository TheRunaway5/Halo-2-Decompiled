#include "gameplay/multiplayer/local_presentation_executor.hpp"
#include "gameplay/multiplayer/local_presentation_latency.hpp"
#include <sstream>
#include "gameplay/multiplayer/local_scene_preparation.hpp"
#include "gameplay/multiplayer/local_simulation_clock.hpp"
#include "gameplay/multiplayer/local_view_batch.hpp"
#include "halo2/detail/local_presentation_adapters.hpp"
#include "ui/hud/local_hud_images.hpp"
#include <array>
#include <atomic>
#include <bit>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
#include <string_view>

namespace {
using namespace halo2;
using namespace std::chrono_literals;
using Clock=std::chrono::steady_clock;
void require(bool valid,const char* message) {
    if(!valid)throw std::runtime_error(message);
}
void rejects(auto operation) {
    try{operation();}
    catch(const std::logic_error&){return;}
    throw std::runtime_error("Accepted a foreign, nested or late presentation operation");
}
void view_jobs() {
    const auto owner=std::this_thread::get_id();
    const bool parallel=native_parallel_workers()!=0;
    LocalViewJobs<unsigned> jobs;
    std::atomic<bool> second{};
    unsigned next{};
    for(unsigned i=0;i<8;++i)jobs.add(i/2,[&,i] {
        if(i==1)second=true;
        if(parallel && !i) {
            const auto deadline=Clock::now()+2s;
            while(!second && Clock::now()<deadline)std::this_thread::yield();
            require(second,"First task blocked its siblings");
        }
        return i;
    },[&](unsigned result) {
        require(owner==std::this_thread::get_id() && second && result==next++,
                "Published outside the batch or out of camera order");
    });
    const auto another=[&](unsigned i) {jobs.add(i,[]{return 1u;},[](auto){});};
    rejects([&]{another(2);});
    rejects([&]{another(4);});
    LocalViewJobTimes times;
    jobs.finish(&times);
    require(next==8 && times.jobs==8 && bool(times.remote)==parallel &&
            times.wait_ns<=times.batch_ns,"Invalid job measurement or lost output");
    rejects([&]{another(3);});
    rejects([&]{jobs.finish();});
    LocalViewJobs<unsigned> faults;
    for(unsigned i=0;i<4;++i)faults.add(i,[i] {
        if(i==1 || i==3)throw i;
        return i;
    },[&](auto){++next;});
    try {faults.finish();require(false,"Lost camera job exception");}
    catch(unsigned i){require(i==1 && next==8,"Wrong exception or partial publication");}
}
void mixed_camera_jobs() {
    // Match the nested camera lifetime in run_multiplayer_impl. Water,
    // particle inputs and pose histories must survive the last camera's
    // native queue reset, even if their workers finish in another order.
    const auto owner=std::this_thread::get_id();
    const LocalCommandContext original;
    require(std::fesetround(FE_DOWNWARD)==0,"Cannot set camera rounding mode");
    std::feclearexcept(FE_ALL_EXCEPT);
    LocalViewJobs<std::unique_ptr<unsigned>,std::vector<unsigned>,unsigned> jobs;
    unsigned acquired{},published{},submitted{},live_queue{};
    bool released{};
    prepare_local_views(4,true,[&](unsigned camera,const auto& packet) {
        const unsigned ordinal=3*camera;
        auto particles=std::make_unique<unsigned>(++live_queue);
        const auto pose=live_queue;
        std::vector<unsigned> world;
        const auto publish=[&](unsigned item) {
            require(std::this_thread::get_id()==owner && released && acquired==4,
                    "Mixed camera outputs escaped the display executor");
            require(published++==ordinal+item,"Mixed camera output reordered");
        };
        jobs.add(camera,[&] {
            require(released && std::fegetround()==FE_DOWNWARD,"Worker lost sample context");
            std::feraiseexcept(FE_DIVBYZERO);
            return std::vector<unsigned>{ordinal};
        },[&](std::vector<unsigned>&& value){publish(0);world=std::move(value);});
        jobs.add(camera,[&]{return std::move(particles);},[&](std::unique_ptr<unsigned>&& value) {
            publish(1);world.push_back(*value);
        });
        jobs.add(camera,[pose]{return pose;},[&](unsigned value){publish(2);world.push_back(value);});
        if(++acquired==4) {
            live_queue=0;
            released=true;
            jobs.finish();
        }
        packet([&] {
            require(published==12 && submitted++==camera && !particles && !live_queue,
                    "Mixed camera publication ended too early");
            require(world==std::vector<unsigned>{ordinal,camera+1,camera+1},
                    "A later camera replaced the pinned inputs");
        });
    });
    require(submitted==4 && std::fegetround()==FE_DOWNWARD && std::fetestexcept(FE_DIVBYZERO),
            "Camera jobs lost a packet or floating point state");
    original.restore();
    LocalViewJobs<unsigned,std::string> faults;
    faults.add(0,[]()->std::string{throw 1;},[&](auto){++published;});
    faults.add(0,[]()->unsigned{throw 2;},[&](auto){++published;});
    try {faults.finish();require(false,"Lost mixed camera failure");}
    catch(int error){require(error==1 && published==12,"Published a partial failed camera batch");}
}
void camera_context() {
    const LocalCommandContext original;
    const bool parallel=native_parallel_workers()!=0;
    for(bool fault:{false,true}) {
        LocalViewJobs<unsigned> jobs;
        std::array<bool,8> inherited{};
        unsigned published{};
        std::atomic<bool> last{};
        for(unsigned i=0;i<inherited.size();++i)jobs.add(i/2,[&,i]() -> unsigned {
            inherited[i]=errno==ERANGE && std::fegetround()==FE_DOWNWARD &&
                std::fetestexcept(FE_INVALID|FE_DIVBYZERO|FE_INEXACT)==FE_INEXACT;
            if(!i) {
                if(parallel) {
                    const auto until=Clock::now()+2s;
                    while(!last && Clock::now()<until)std::this_thread::yield();
                    require(last,"Camera batch stalled before the last producer");
                }
                std::fesetround(FE_UPWARD);
#if defined(__x86_64__) && !defined(_MSC_VER)
                const volatile long double zero=0;
                const volatile long double invalid=zero/zero;
                (void)invalid;
#else
                std::feraiseexcept(FE_INVALID);
#endif
                errno=EDOM;
                if(fault)throw 1;
            } else if(i+1==inherited.size()) {
                last=true;
                std::feclearexcept(FE_ALL_EXCEPT);
#if defined(__x86_64__) && !defined(_MSC_VER)
                _mm_setcsr(_mm_getcsr()|4u);
#else
                std::feraiseexcept(FE_DIVBYZERO);
#endif
                errno=0;
                if(fault)throw 2;
            }
            return i;
        },[&](unsigned i) {require(published++==i,"Changed camera publication order");});
        require(!std::fesetround(FE_DOWNWARD),"Cannot set batch rounding");
        std::feclearexcept(FE_ALL_EXCEPT);
        std::feraiseexcept(FE_INEXACT);
        errno=ERANGE;
        try {jobs.finish();require(!fault,"Lost arithmetic producer failure");}
        catch(int cause) {require(fault && cause==1,"Wrong arithmetic producer failure");}
        const auto merged=errno;
        require(std::ranges::all_of(inherited,[](bool v){return v;}),"Camera producer inherited another task's context");
        require(merged==0 && published==(fault?0u:8u),"Lost ordered errno or published a failed batch");
        constexpr auto flags=FE_INEXACT|FE_INVALID|FE_DIVBYZERO;
        require(std::fegetround()==FE_DOWNWARD && std::fetestexcept(flags)==flags,
                "Producer changed caller controls or erased a sibling's flags");
#if defined(__x86_64__) && !defined(_MSC_VER)
        std::uint16_t status;
        asm volatile("fnstsw %0":"=m"(status));
        require((status&5u)==1u && (_mm_getcsr()&5u)==4u,"Camera context crossed x87 and SSE flags");
#endif
    }
    original.restore();
}
void scene_and_camera_jobs() {
    const LocalCommandContext saved;
    const auto display=std::this_thread::get_id();
    const bool parallel=native_parallel_workers()!=0;
    for(unsigned trial=0;trial<128;++trial) {
        const auto mode=trial%8;
        const bool scene_fault=mode==4;
        const bool job_fault=mode==5 || mode==6;
        const bool changed=mode==2 || mode==3 || mode==7;
        std::atomic<bool> entered{},scene_done{};
        std::atomic<unsigned> calls{},ordered{},outputs{};
        LocalViewJobs<unsigned> jobs;
        const auto publish=[&](unsigned product) {
            require(display==std::this_thread::get_id() && scene_done && ordered==2,
                    "Published a camera result before scene and queue completion");
            require(outputs++==product,"Reordered camera results");
        };
        jobs.add(0,[&] {
            require(scene_done,"Mutable camera input opened before its scene");
            ++ordered;
            if(mode==6)throw 1;
            return 0u;
        },publish);
        jobs.add_replayable(0,[&] {
            const auto invocation=++calls;
            entered=true;
            if(mode==1 || scene_fault) {
                const auto deadline=Clock::now()+2s;
                while(!scene_done && Clock::now()<deadline)std::this_thread::yield();
                require(scene_done,"Camera producer outlived a failed scene");
            }
            const bool tentative=parallel && invocation==1;
            require(errno==(mode==2 && !tentative?EDOM:ERANGE),"Changed camera launch errno");
            require(std::fegetround()==(mode==7 && !tentative?FE_UPWARD:FE_DOWNWARD),
                    "Changed camera launch rounding");
            require(bool(std::fetestexcept(FE_OVERFLOW))==(mode==3 && !tentative),
                    "Camera producer used stale flags");
            if((changed && tentative) || scene_fault) {
                std::feraiseexcept(FE_DIVBYZERO);
                errno=EIO;
                throw 9;
            }
            std::feraiseexcept(FE_INVALID);
            errno=0;
            if(job_fault)throw 2;
            return 1u;
        },publish);
        jobs.add(1,[&] {
            require(scene_done,"Consumed a camera cache too early");
            ++ordered;
            errno=ENOENT;
            return 2u;
        },publish);
        LocalViewJobTimes times;
        std::fesetround(FE_DOWNWARD);
        std::feclearexcept(FE_ALL_EXCEPT);
        errno=ERANGE;
        try {
            jobs.finish_with_scene([&] {
                require(display==std::this_thread::get_id(),"Scene left display executor");
                const auto deadline=Clock::now()+2s;
                while(parallel && !entered && Clock::now()<deadline)std::this_thread::yield();
                require(bool(entered)==parallel,"Scene and camera did not run independently");
                scene_done=true;
                if(mode==2)errno=EDOM;
                if(mode==3)std::feraiseexcept(FE_OVERFLOW);
                if(mode==7)std::fesetround(FE_UPWARD);
                if(scene_fault){errno=EACCES;throw 3;}
            },&times,(trial&8u)!=0);
            require(!scene_fault && !job_fault && outputs==3,"Partial camera publication or lost fault");
        } catch(int error) {
            require(error==(scene_fault?3:mode==6?1:2) && outputs==0,"Changed camera fault precedence");
        }
        const auto result=errno;
        require(calls==(scene_fault && !parallel?0u:changed && parallel?2u:1u),"Bad camera retry count");
        require(ordered==(scene_fault?0u:2u),"Changed ordered camera work");
        require(result==(scene_fault?EACCES:ENOENT),"Discarded producer changed errno");
        require(!std::fetestexcept(FE_DIVBYZERO) && bool(std::fetestexcept(FE_INVALID))==!scene_fault,
                "Failed speculative work leaked arithmetic flags");
        require(std::fegetround()==(mode==7?FE_UPWARD:FE_DOWNWARD),"Lost display rounding");
        if(parallel && !scene_fault)require(times.scene_batches==1 && times.scene_jobs==1 &&
            times.scene_retries==unsigned(changed) && times.scene_overlap_ns<=times.compute_ns &&
            times.wait_ns<=times.batch_ns,"Invalid scene camera timing");
    }
    saved.restore();
}
void single_scene_dependency() {
    const LocalCommandContext saved;
    const bool parallel=native_parallel_workers()!=0;
    const auto display=std::this_thread::get_id();
    for(unsigned trial=0;trial<64;++trial) {
        const auto mode=trial%8;
        const bool owner=trial&8u,ordered_first=trial&16u,measure=trial&32u;
        const bool changed=mode>=1 && mode<=3;
        const bool failed_scene=mode==4,failed_camera=mode==5 || mode==7,failed_plan=mode>=6;
        std::weak_ptr<unsigned> lifetime;
        {
            LocalViewJobs<unsigned,std::shared_ptr<unsigned>> jobs;
            LocalViewJobTimes times;
            std::atomic<unsigned> attempts{};
            std::vector<unsigned> history;
            unsigned published{};
            const auto check=[&](unsigned ordinal) {
                require(display==std::this_thread::get_id() && history==std::vector<unsigned>{1,2},
                        "Published before the mutable history was complete");
                require(ordinal==published++,"Changed publication order for a single dependent job");
            };
            const auto add_plan=[&] {
                jobs.add(0,[&] {
                    require(!owner || display==std::this_thread::get_id(),"Single plan left its owner");
                    require(history==std::vector<unsigned>{1} && errno==(mode==1?EDOM:ERANGE) &&
                        std::fegetround()==(mode==2?FE_UPWARD:FE_DOWNWARD) &&
                        bool(std::fetestexcept(FE_OVERFLOW))==(mode==3),"Plan lost its scene context");
                    history.push_back(2);
                    // Native reentry must stay inline on both submission paths.
                    const auto lane=std::this_thread::get_id();
                    unsigned inner{};
                    native_parallel_for(3,[&](std::size_t index) {
                        require(lane==std::this_thread::get_id() && index==inner++,"Nested plan escaped");
                    });
                    std::fesetround(FE_TOWARDZERO);
                    std::feraiseexcept(FE_INVALID);
                    errno=EACCES;
                    if(failed_plan)throw 2;
                    return inner;
                },[&](unsigned value){require(value==3,"Lost nested plan");check(!ordered_first);});
            };
            if(ordered_first)add_plan();
            jobs.add_replayable(0,[&] {
                const bool initial=++attempts==1;
                auto result=std::make_shared<unsigned>(attempts.load());
                lifetime=result;
                if(initial && parallel && (changed || failed_scene)) {
                    std::feraiseexcept(FE_DIVBYZERO);
                    errno=EIO;
                    return result;
                }
                std::feraiseexcept(FE_UNDERFLOW);
                errno=ENOENT;
                if(failed_camera)throw 1;
                return result;
            },[&](std::shared_ptr<unsigned> value) {
                require(*value==attempts && value==lifetime.lock(),"Published a discarded attempt");
                check(ordered_first);
            });
            if(!ordered_first)add_plan();
            std::fesetround(FE_DOWNWARD);
            std::feclearexcept(FE_ALL_EXCEPT);
            errno=ERANGE;
            try {
                jobs.finish_with_scene([&] {
                    rejects([&]{jobs.finish();});
                    rejects([&]{jobs.add(0,[]{return 0u;},[](unsigned){});});
                    const auto deadline=Clock::now()+2s;
                    while(parallel && !attempts && Clock::now()<deadline)std::this_thread::yield();
                    require(bool(attempts)==parallel,"Lost independent camera work");
                    history.push_back(1);
                    if(mode==2)std::fesetround(FE_UPWARD);
                    if(mode==3)std::feraiseexcept(FE_OVERFLOW);
                    errno=failed_scene?EIO:mode==1?EDOM:ERANGE;
                    if(failed_scene)throw 3;
                },measure?&times:nullptr,owner);
                require(mode<4 && published==2,"Missing failure or incomplete plan");
            } catch(int error) {
                const int expected=failed_scene?3:failed_plan && (ordered_first || !failed_camera)?2:1;
                require(error==expected && published==0,"Changed failure order or partial publication");
            }
            const auto error=errno;
            require(error==(failed_scene?EIO:ordered_first?ENOENT:EACCES) &&
                !std::fetestexcept(FE_DIVBYZERO) && std::fegetround()==(mode==2?FE_UPWARD:FE_DOWNWARD) &&
                bool(std::fetestexcept(FE_INVALID))==!failed_scene &&
                bool(std::fetestexcept(FE_UNDERFLOW))==!failed_scene,"Changed merged environment");
            require(history.size()==(failed_scene?1u:2u) &&
                attempts==(failed_scene&&!parallel?0u:parallel&&changed?2u:1u),"Repeated mutable work");
            if(measure && mode<4)require(times.jobs==2 && times.wait_ns<=times.batch_ns &&
                times.scene_batches==unsigned(parallel) && times.scene_jobs==unsigned(parallel) &&
                times.scene_retries==unsigned(parallel && changed) &&
                (!owner || times.remote==unsigned(parallel)),"Changed dependent job accounting");
            rejects([&]{jobs.finish();});
        }
        require(lifetime.expired(),"A joined or failed batch retained an attempt");
    }
    saved.restore();
}
void scene_samples() {
    const LocalCommandContext saved;
    LocalPresentationExecutor lane(true);
    const bool parallel=lane.parallel();
    rejects([&]{lane.accept_sample();});
    for(unsigned trial=0;trial<96;++trial) {
        const unsigned mode=trial%8;
        LocalPreparationIntervals timing;
        std::atomic<bool> opened{},working{};
        bool advanced=false,produced=false;
        const auto wait_for=[](const std::atomic<bool>& value) {
            const auto until=Clock::now()+2s;
            while(!value && Clock::now()<until)std::this_thread::yield();
            require(value,"Immutable sample did not overlap adoption");
        };
        auto scene=std::make_shared<const std::vector<unsigned>>(64,trial);
        std::vector<unsigned> output;
        require(!std::fesetround(FE_DOWNWARD),"Cannot set scene sample rounding");
        std::feclearexcept(FE_ALL_EXCEPT);
        std::feraiseexcept(FE_INEXACT);
        errno=ERANGE;
        const auto prepare=[&,scene] {
            lane.require_command();
            require(std::fegetround()==FE_DOWNWARD && errno==ERANGE &&
                    std::fetestexcept(FE_ALL_EXCEPT)==FE_INEXACT,"Bad immutable sample arithmetic context");
            if(parallel) {
                working=true;
                wait_for(opened);
                rejects([&]{lane.accept_sample();});
            }
            output=*scene;
            produced=true;
            if(mode==5)std::fesetround(FE_TONEAREST);
            std::feraiseexcept(FE_DIVBYZERO);
            errno=EDOM;
            if(mode==1 || mode==2 || mode==3)throw 7;
            return mode!=4;
        };
        try {
            lane.run([&] {
                lane.require_display();
                timing.begin=Clock::now();
                opened=true;
                if(parallel) {
                    wait_for(working);
                    rejects([&]{lane.command([]{});});
                    rejects([&]{lane.release();});
                }
                // Adoption and scene identity take precedence over a
                // simultaneous failure in the private producer.
                if(mode==1)throw 8;
                if(mode==6)std::fesetround(FE_UPWARD);
                std::feraiseexcept(FE_INVALID);
                errno=mode==7?EACCES:ERANGE;
                const bool accepted=lane.accept_sample(mode!=3);
                require(accepted==(parallel && mode==0),"Accepted an incompatible scene sample");
                if(parallel)rejects([&]{lane.accept_sample();});
                if(accepted) {
                    require(output==*scene && errno==EDOM && std::fetestexcept(FE_DIVBYZERO),
                        "Incomplete sample or missing producer arithmetic effects");
                } else {
                    require(!std::fetestexcept(FE_DIVBYZERO) && errno==(mode==7?EACCES:ERANGE),
                        "An abandoned sample leaked flags or errno");
                    if(mode==2)throw 7;
                    output.assign(32,trial);
                }
                require(std::fegetround()==(mode==6?FE_UPWARD:FE_DOWNWARD) &&
                    std::fetestexcept(FE_INVALID|FE_INEXACT)==(FE_INVALID|FE_INEXACT),
                    "Adoption lost caller controls or initial flags");
                lane.command([&]{require(output.size()==(accepted?64:32),"Feedback preceded sample completion");});
                timing.released=Clock::now();
                lane.release();
                timing.submit=timing.finished=Clock::now();
            },[&]{advanced=true;},prepare,&timing);
            require(mode!=1 && mode!=2,"Dropped scene sample or adoption failure");
        } catch(int error) {
            require((error==8 && mode==1) || (error==7 && mode==2),"Changed scene sample error order");
        }
        lane.require_joined();
        require(produced==parallel && advanced==(mode!=1 && mode!=2),
            "Failed to join immutable sample or advanced after an adoption fault");
        // The ordered command callback deliberately adopts the display
        // context, also when adoption changed the rounding in mode 6.
        require(std::fegetround()==(mode==6?FE_UPWARD:FE_DOWNWARD),"Sampler changed command control");
        if(mode==1 || mode==2)
            require(bool(std::fetestexcept(FE_DIVBYZERO))==(parallel && mode==2),
                "Producer exception flags escaped a failed adoption or were lost at commit");
        if(advanced) {
            LocalPreparationIntervals::Totals totals;
            timing.record(totals);
            require(totals.sample.jobs==parallel && totals.sample.retries==(parallel && mode!=0) &&
                totals.sample.overlap_ns<=totals.sample.compute_ns &&
                (!parallel || totals.sample.overlap_ns),"Incorrect scene overlap accounting");
        }
    }
    // Repeated samples use the accepted publication on the display.
    lane.run([&] {require(!lane.accept_sample(),"Reused a completed scene sample");},[]{});
    saved.restore();
}
void scene_packets() {
    LocalPresentationExecutor lane(true);
    using Order=LocalPresentationExecutor::FinishOrder;
    const auto original=LocalCommandContext{};
    for(auto order:{Order::concurrent,Order::command_first,Order::display_first}) {
        lane.test_finish_order(order);
        for(unsigned views=1;views<=4;++views)for(bool defer:{false,true}) {
            // The handed-off scene remains valid even if gameplay replaces
            // its publication before any of the delayed adapters run.
            auto next=std::make_shared<const unsigned>(views);
            const auto scene=next;
            LocalScenePreparation::Totals early,late;
            unsigned claimed{},calls{},packets{};
            bool released{};
            lane.run([&] {
                LocalScenePreparation jobs(defer && lane.parallel(),&early,&late);
                const bool delayed=jobs.deferred();
#if defined(__x86_64__) && !defined(_MSC_VER)
                require(delayed==(defer && lane.parallel()),"Wrong scene overlap mode");
#endif
                const unsigned stages=views%2?5:6;
                for(unsigned stage=0;stage<stages;++stage)jobs.add([&,stage] {
                    lane.require_display();
                    require(released==delayed && stage==calls++ && *scene==views,
                        "Scene adapter used the wrong order or generation");
                });
                if(delayed) {
                    lane.command([&] {rejects([&]{jobs.finish();});});
                    if(stages==6)rejects([&]{jobs.add([]{});});
                }
                prepare_local_views(views,true,[&](unsigned view,const auto& packet) {
                    require(claimed++==view && calls==(delayed?0u:stages),"Scene escaped camera admission");
                    if(view+1==views) {
                        released=true;
                        lane.release();
                        jobs.finish();
                        rejects([&]{jobs.finish();});
                        rejects([&]{jobs.add([]{});});
                    }
                    packet([&] {
                        require(calls==stages && packets++==view,"Split view saw a stale scene");
                    });
                });
                const auto& totals=delayed?late:early;
                require(totals.calls==stages && totals.frames==1 && early.frames+late.frames==1,
                    "Scene work was counted on the wrong side of release");
            },[&]{next=std::make_shared<const unsigned>(views+1);});
            require(packets==views && *next==views+1,"Scene retirement lost a camera or command");
        }
    }
#if defined(__x86_64__) && !defined(_MSC_VER)
    for(bool fault:{false,true}) {
        std::fesetround(FE_DOWNWARD);
        std::feclearexcept(FE_ALL_EXCEPT);
        std::feraiseexcept(FE_INEXACT);
        errno=EDOM;
        LocalScenePreparation jobs(true);
        unsigned count{};
        jobs.add([&] {
            require(std::fegetround()==FE_DOWNWARD && std::fetestexcept(FE_INEXACT) && errno==EDOM,
                "Scene work lost its launch arithmetic");
            ++count;
            _mm_setcsr(_mm_getcsr()|4u);
            errno=EACCES;
            if(fault)throw 8;
        });
        jobs.add([&]{require(count==1 && errno==EACCES,"Reordered scene adapters");++count;});
        std::fesetround(FE_UPWARD);
        std::feclearexcept(FE_ALL_EXCEPT);
        std::feraiseexcept(FE_INVALID);
        errno=fault?ERANGE:EDOM;
        try {jobs.finish();require(!fault,"Lost display adapter failure");}
        catch(int e) {require(fault && e==8,"Wrong display adapter failure");}
        require(count==(fault?1u:2u) && errno==(fault?ERANGE:EACCES) &&
                std::fegetround()==FE_UPWARD &&
                std::fetestexcept(FE_INEXACT|FE_INVALID|FE_DIVBYZERO)==(FE_INVALID|FE_DIVBYZERO),
                "Delayed adapter clobbered display controls, flags or errno");
        rejects([&]{jobs.finish();});
    }
    std::feclearexcept(FE_ALL_EXCEPT);
    _mm_setcsr(_mm_getcsr()&~0x200u);
    LocalScenePreparation synchronous(true);
    require(!synchronous.deferred(),"Scene adapter deferred an unmasked FP trap");
#endif
    original.restore();
}
void force_orders() {
    LocalPresentationExecutor lane(true);
    if(!lane.parallel())return;
    using Order=LocalPresentationExecutor::FinishOrder;
    for(auto order:{Order::command_first,Order::display_first}) {
        lane.test_finish_order(order);
        for(unsigned trial=0;trial<32;++trial) {
            std::atomic<bool> command{},display{};
            const bool fault=trial==1;
            try {
                lane.run([&] {
                    lane.release();
                    require(command==(order==Order::command_first),"Unexpected gameplay retirement");
                    display=true;
                },[&] {
                    rejects([&]{lane.test_finish_order(Order::concurrent);});
                    require(display==(order==Order::display_first),"Unexpected display retirement");
                    command=true;
                    if(fault)throw 5;
                });
                require(!fault,"Lost command failure");
            }catch(int e) {require(fault && e==5,"Unexpected failure");}
            require(command && display,"Lost command or display");
        }
    }
}
void hud_image_inputs() {
    using detail::local_hud_images::reuse;
    Material source;
    source.forward_pass=source.hud_pass=true;
    source.forward_pass_index=0;
    auto& pass=source.passes.emplace_back();
    pass.fragments.push_back({});
    pass.pixel_externs.push_back({});
    source.animation.tables=std::make_shared<const ShaderFunctionTables>();
    source.animation.overlays.push_back({1,2,0.f,{std::byte{5}}});
    source.animation.implementations.push_back({});
    source.animation.passes.push_back({});
    source.animation.parameters.push_back({});
    source.animation.references.push_back({});
    source.animation.mappings.push_back({});
    auto destination=source;
    destination.diffuse.width=27;
    destination.texture_frames[1]=9;
    source.forward_program.words[17]=0x13579bdfu;
    source.forward_program.fragment_offsets[3]=11;
    source.program_constants[1][4][2]=std::bit_cast<float>(0x7fc54321u);
    source.forward_transforms[2][1]=-0.f;
    source.forward_diffuse[1]=3.f;
    source.forward_specular[3]=4.f;
    const auto reject=[&](auto change) {
        auto altered=destination;
        change(altered);
        require(!reuse(0,source,altered) && !altered.forward_program.words[17] &&
                !reuse(0,altered,source) && source.forward_program.words[17]==0x13579bdfu,
                "HUD image accepted different shader inputs or changed a rejected output");
    };
    reject([](Material& m){m.hud_pass=false;});
    reject([](Material& m){m.forward_pass=false;});
    reject([](Material& m){m.forward_pass_index=1;});
    reject([](Material& m){m.ui_emblem_pass=true;});
    reject([](Material& m){m.object_render_colors.emplace();});
    reject([](Material& m){m.source_shader_datum^=1;});
    reject([](Material& m){m.shader_switches[7]=1;});
    reject([](Material& m){m.passes.clear();});
    reject([](Material& m){m.passes[0].implementation=1;});
    reject([](Material& m){m.passes[0].template_pass=1;});
    reject([](Material& m){m.passes[0].program.words[59]=1;});
    reject([](Material& m){m.passes[0].program.fragment_offsets[7]=1;});
    reject([](Material& m){m.passes[0].constants[1][15][3]=-0.f;});
    reject([](Material& m){m.passes[0].fragments[0].permutations.packed=1;});
    reject([](Material& m){m.passes[0].pixel_externs[0].source=21;});
    reject([](Material& m){m.animation.tables.reset();});
    reject([](Material& m){m.animation.tables=std::make_shared<const ShaderFunctionTables>();});
    reject([](Material& m){m.animation.overlays.clear();});
    reject([](Material& m){m.animation.overlays[0].period=-0.f;});
    reject([](Material& m){m.animation.overlays[0].input=4;});
    reject([](Material& m){m.animation.overlays[0].range=7;});
    reject([](Material& m){m.animation.overlays[0].curve[0]=std::byte{1};});
    reject([](Material& m){m.animation.implementations[0].pixel_constants.packed=42;});
    reject([](Material& m){m.animation.passes[0].packed=1;});
    reject([](Material& m){m.animation.parameters.clear();});
    reject([](Material& m){m.animation.references[0].transform=2;});
    reject([](Material& m){m.animation.mappings[0].component=3;});
    require(!reuse(0,source,source) && !reuse(5,source,destination) && !reuse(7,source,destination) &&
            !destination.forward_program.words[17],"HUD image reused a shield, territory or same slot");
    const auto flags=std::fetestexcept(FE_ALL_EXCEPT);
    require(reuse(0,source,destination) && destination.forward_program.words[17]==0x13579bdfu &&
            destination.forward_program.fragment_offsets[3]==11 &&
            std::bit_cast<std::uint32_t>(destination.program_constants[1][4][2])==0x7fc54321u &&
            std::bit_cast<std::uint32_t>(destination.forward_transforms[2][1])==0x80000000u &&
            destination.forward_diffuse[1]==3.f && destination.forward_specular[3]==4.f &&
            destination.diffuse.width==27 && destination.texture_frames[1]==9 &&
            flags==std::fetestexcept(FE_ALL_EXCEPT),"HUD image changed bits, texture ownership or FP flags");
}
void frame_latency() {
    LocalPreparationIntervals p;
    p.begin=Clock::time_point{}+1s;
    p.released=p.begin+10ns;
    p.submit=p.begin+30ns;
    p.finished=p.begin+60ns;
    p.display_end=p.begin+70ns;
    p.joined=p.begin+95ns;
    p.command_begin=p.begin+12ns;
    p.audio_end=p.begin+15ns;
    p.feedback_end=p.begin+21ns;
    p.command_ready=p.begin+25ns;
    p.command_end=p.begin+90ns;
    p.display_stepped=true;
    p.steps={{p.begin-4ns,p.begin-2ns},{p.command_ready,p.begin+65ns},{p.begin+66ns,p.begin+85ns}};
    p.sample={1,9,4,3,0};
    p.jobs={4,2,10,6,12,1,3,1,7};
    LocalPresentationLatency latency;
    latency.record(99,7,8,p);
    std::ostringstream report;
    latency.write(report);
    require(report.str()==std::string(LocalPresentationLatency::columns)+
        "\n99\t7\t8\t0\t10\t30\t60\t70\t95\t12\t15\t21\t25\t90"
        "\t1\t2\t2\t59\t15\t5\t30\t1\t9\t3\t4\t0\t4\t2\t10\t6\t12\t1\t3\t1\t7\n",
        "Lost step, display-tail or task timings in the joined report");
    rejects([&]{latency.record(100,8,10,p);});
    const auto invalid=[&](auto change) {
        auto bad=p;
        change(bad);
        rejects([&]{LocalPresentationLatency{}.record(12,7,8,bad);});
    };
    invalid([](auto& row){row.display_end=row.finished-1ns;});
    invalid([](auto& row){row.audio_end=row.command_begin-1ns;});
    invalid([](auto& row){row.feedback_end=row.command_ready+1ns;});
    invalid([](auto& row){row.joined=row.command_end-1ns;});
    invalid([](auto& row){row.steps.front().second=row.begin+1ns;});
    invalid([](auto& row){row.steps.back().first=row.submit;});
    invalid([](auto& row){row.display_stepped=false;});
    // Capture real owner boundaries too, on both dedicated and inline lanes.
    for(bool threaded:{false,true}) {
        LocalPresentationExecutor lane(threaded);
        LocalPresentationLatency live;
        for(unsigned i=0;i<8;++i) {
            LocalPreparationIntervals row;
            lane.run([&] {
                row.begin=Clock::now();
                row.released=Clock::now();
                lane.release();
                row.submit=Clock::now();
                row.finished=Clock::now();
            },[&] {
                row.command_begin=row.audio_end=Clock::now();
                row.feedback_end=row.command_ready=Clock::now();
                row.command_end=Clock::now();
            },{},&row);
            row.joined=Clock::now();
            live.record(i,1,1,row);
        }
        std::ostringstream text;
        live.write(text);
        const auto rows=text.str();
        require(std::count(rows.begin(),rows.end(),'\n')==9,"Missing real local frame timing rows");
    }
}
void handoff_cadence() {
    // The first display already owns a step. Later steps are timed in
    // their predecessor's handoff. The last display ends the capture.
    for(unsigned cadence:{1u,2u}) {
        ReferenceRenderSamples schedule(cadence);
        LocalPreparationIntervals::Totals totals;
        bool displayed=schedule.advance();
        const unsigned frames=378*cadence+1;
        for(unsigned frame=0;frame<frames;++frame) {
            LocalPreparationIntervals sample;
            sample.display_stepped=displayed;
            sample.begin=Clock::time_point{}+1s;
            sample.released=sample.begin+(displayed?200ns:100ns);
            sample.command_begin=sample.released+1ns;
            sample.command_ready=sample.released+3ns;
            sample.submit=sample.released+30ns;
            sample.finished=sample.submit+10ns;
            sample.command_end=sample.finished+5ns;
            if(!frame)sample.steps.emplace_back(sample.begin-10ns,sample.begin);
            displayed=frame+1<frames && schedule.advance();
            if(displayed)sample.steps.emplace_back(sample.command_ready,sample.submit);
            sample.record(totals);
        }
        require(totals.frames==frames && totals.steps==379 && totals.post_ready_steps==378 &&
                totals.stepped.frames==379 && totals.repeated.frames==frames-379 &&
                totals.command_stepped.frames==378 && totals.command_idle.frames==frames-378,
                "Fixed tape assigned display and command to the same iteration");
        require(totals.stepped.release_ns==379*200 && totals.repeated.release_ns==(frames-379)*100 &&
                totals.command_stepped.release_ns==378*(cadence==1?200:100) &&
                totals.command_idle.release_ns==(frames-378)*200 &&
                totals.command_stepped.ready_ns+totals.command_idle.ready_ns==totals.ready_ns &&
                totals.stepped.prepare_ns+totals.repeated.prepare_ns==totals.prepare_ns,
                "Handoff timings mixed displayed and following commands");
    }
}
void cameras() {
    {
        LocalPreparationIntervals samples;
        samples.begin=Clock::time_point{}+1s;
        samples.packet();
        samples.released=samples.begin+100ns;
        samples.packet();samples.packet();
        samples.submit=samples.released+30ns;
        samples.finished=samples.submit+10ns;
        samples.command_begin=samples.released+1ns;
        samples.command_ready=samples.released+3ns;
        samples.command_end=samples.finished+3ns;
        samples.display_stepped=false;
        samples.steps.emplace_back(samples.begin-10ns,samples.begin);
        samples.steps.emplace_back(samples.released+5ns,samples.submit+1ns);
        samples.steps.emplace_back(samples.submit+2ns,samples.finished+3ns);
        LocalPreparationIntervals::Totals totals;
        samples.record(totals);
        require(totals.packets==3 && totals.independent_packets==2 &&
                totals.frames==1 && totals.steps==3 && totals.overlapping_steps==1 && totals.during_draw==2 &&
                totals.overlap_ns==25 && totals.draw_overlap_ns==9 && totals.step_ns==47 &&
                totals.prepare_ns==130 && totals.independent_ns==30,"Incorrect CPU and draw overlap accounting");
        require(totals.repeated.frames==1 && !totals.stepped.frames && totals.post_ready_steps==2 &&
                totals.command_stepped.frames==1 && !totals.command_idle.frames,
                "Catch-up command changed its predecessor's display");
        samples.steps.clear();
        samples.display_stepped=true;
        samples.command_end=samples.submit;
        samples.record(totals);
        require(totals.stepped.frames==1 && totals.stepped.release_ns==100 && totals.stepped.ready_ns==103 &&
                totals.repeated.frames==1 && totals.repeated.prepare_ns==130 && totals.repeated.ready_ns==103 &&
                totals.command_first==1 && totals.display_first==1 && totals.ready_ns==206 &&
                totals.command_idle.frames==1 && totals.command_idle.ready_ns==103,
                "Repeated displays changed the measured gameplay handoff");
        samples.finished=samples.released;
        rejects([&]{samples.record(totals);});
    }
    for(unsigned count=1;count<=4;++count)for(bool defer:{false,true}) {
        unsigned acquired{},submitted{},live{};
        prepare_local_views(count,defer,[&](unsigned i,const auto& publish) {
            require(i==acquired++,"Native cameras out of order");
            struct Pin {
                unsigned& live;
                explicit Pin(unsigned& count):live(count){++live;}
                ~Pin(){--live;}
            } scope(live);
            const auto input=10+i;
            publish([&] {
                require(acquired==(defer?count:i+1) && live==(defer?count:1),
                        "Camera draw started outside its presentation scopes");
                require(submitted++==i && input==10+i,"Reordered camera output");
            });
        });
        require(submitted==count && live==0,"Lost packet or retained camera scope");
    }
    rejects([]{prepare_local_views(5,true,[](auto,const auto& post){post([]{});});});
    rejects([]{prepare_local_views(2,true,[](auto,const auto&){});});
    rejects([]{prepare_local_views(1,true,[](auto,const auto& post){post([]{});post([]{});});});
    unsigned submitted{};
    try {
        prepare_local_views(4,true,[&](unsigned i,const auto& post) {
            if(i==3)throw std::runtime_error("abort before release");
            post([&]{++submitted;});
        });
        require(false,"Lost admission error");
    }catch(const std::runtime_error& e) {
        require(std::string_view(e.what())=="abort before release" && !submitted,
                "Submitted a partial batch after admission error");
    }
}
void exercise(bool threaded) {
    LocalPresentationExecutor lane(threaded);
    const auto command=std::this_thread::get_id(),display=lane.display();
    const bool serial_pool=std::getenv("HALO2_REFERENCE_SERIAL_POOL")!=nullptr;
    if(serial_pool)require(!native_parallel_workers(),"Pool control still has workers");
    const bool parallel=threaded && !std::getenv("HALO2_REFERENCE_SERIAL_NATIVE") &&
        (serial_pool?std::thread::hardware_concurrency()>1:native_parallel_workers()!=0);
    require(lane.parallel()==parallel && (command!=display)==parallel,"Wrong display worker");
    lane.invoke([&] {
        require(display==std::this_thread::get_id(),"Wrong startup executor");
        rejects([&]{lane.command([]{});});
        rejects([&]{lane.release();});
        if(parallel)rejects([&]{lane.invoke([]{});});
    });
    if(parallel)rejects([&]{lane.require_display();});
    detail::LocalPresentationAdapters adapters;
    detail::LocalPresentationAdapters::Owner enrolled,independent;
    rejects([&]{adapters.bind(command);});
    rejects([&]{adapters.attach(enrolled);});
    if(parallel) {
        adapters.bind(display);
        rejects([&]{adapters.attach(enrolled,true);});
        adapters.attach(enrolled);
        rejects([&]{adapters.attach(enrolled);});
        rejects([&]{adapters.bind(display);});
    }
    for(unsigned i=0;i<64;++i) {
        auto loan=adapters.lend();
        if(parallel) {
            rejects([&]{auto nested=adapters.lend();});
            rejects([&]{adapters.attach(independent);});
        }
        std::atomic<bool> advanced{},released{};
        int order=0;
        errno=0;
        lane.run([&] {
            lane.require_display();
            require(enrolled==display && independent==command,"Adapter handoff leaked outside the frame");
            if(parallel)rejects([&]{loan.reclaim();});
            if(parallel)rejects([&]{lane.require_command();});
            // Both of the original posing lanes must remain available.
            int a{},b{};
            native_overlap_run2([&]{a=3;},[&]{b=4;},[]{});
            require(a+b==7,"Missing nested pose job");
            for(int view=0;view<4;++view) {
                errno=EACCES;
                lane.command([&]{
                    lane.require_command();
                    require(errno==EACCES && order==2*view,"Wrong command input");
                    rejects([&]{lane.invoke([]{});});
                    ++order;
                    errno=ERANGE;
                });
                require(errno==ERANGE && order==2*view+1,"Missing command result");
                ++order;
            }
            released=true;
            lane.release();
            rejects([&]{lane.release();});
            rejects([&]{lane.command([]{});});
            if(parallel) {
                const auto deadline=Clock::now()+2s;
                while(!advanced && Clock::now()<deadline)std::this_thread::yield();
                require(advanced,"Simulation waited for display completion");
            }
        },[&]{
            lane.require_command();
            loan.reclaim();
            require(enrolled==command,"Command received no adapter handback");
            require(order==8 && released,"Command advanced without feedback");
            rejects([&]{lane.require_joined();});
            if(parallel)require(!native_overlap_finished_by(Clock::now()),"Unfinished display looked complete");
            advanced=true;
            native_overlap_join();
        });
        lane.require_joined();
        require(advanced,"Dropped simulation turn");
    }
    // A delayed packet retains geometry through two successor commands.
    // HUD and its sensors transfer back immediately, with no second barrier.
    detail::LocalPresentationAdapters widgets;
    detail::LocalPresentationAdapters::Owner hud;
    if(parallel){widgets.bind(display);widgets.attach(hud);}
    for(unsigned i=0;i<32;++i) {
        std::atomic<unsigned> steps{};
        auto geometry=adapters.lend();
        auto inputs=widgets.lend();
        require(!hud.on_display(),"Command owner used an active display grant");
        int sensor{};
        lane.run([&] {
            require(hud==display && hud.on_display()==parallel && !independent.on_display(),
                    "HUD unavailable at admission or escaped to a foreign owner");
            sensor=1;
            lane.release();
            if(parallel) {
                const auto deadline=Clock::now()+2s;
                while(steps<2 && Clock::now()<deadline)std::this_thread::yield();
                require(steps==2,"Drawing held up command capture");
                require(!hud.on_display(),"HUD display admission survived owner reclamation");
            }
            require(enrolled==display,"New commands reclaimed geometry");
        },[&] {
            inputs.reclaim();
            for(unsigned tick=1;tick<=2;++tick) {
                require(hud==command && sensor==int(tick),"Missing sensor handoff");
                require(enrolled==display,"Geometry no longer pinned");
                ++sensor;
                ++steps;
            }
        });
        require(steps==2 && sensor==3,"Incomplete gameplay after display release");
    }
    const auto fault=[] {throw std::runtime_error("intentional");};
    // Cycle through failures on both owners. The worker relinquishes its
    // exception before notifying the command thread that reads what().
    for(unsigned trial=0;trial<128;++trial) {
        const unsigned i=trial%4;
        bool advanced=false;
        try {
            auto loan=adapters.lend();
            lane.run([&] {
                if(i==0)fault();
                if(i==1)lane.command(fault);
                lane.release();
                if(i==2)fault();
            },[&] {advanced=true;if(i==3)fault();});
            throw std::runtime_error("Lost worker failure");
        } catch(const std::runtime_error& e) {
            require(std::string_view(e.what())=="intentional","Changed error");
        }
        require(enrolled==command,"Fault leaked the display adapter loan");
        require(advanced==(i==3 || (parallel && i==2)),"Released an unsealed frame");
    }
    lane.run([&]{lane.command([]{});},[]{throw std::runtime_error("Started absent tick");});
    lane.invoke([&]{require(std::this_thread::get_id()==display,"Teardown on the wrong owner");});
}
}
int main() {
    try {
        view_jobs();mixed_camera_jobs();camera_context();scene_and_camera_jobs();
        single_scene_dependency();scene_samples();
        scene_packets();force_orders();hud_image_inputs();handoff_cadence();frame_latency();
        cameras();exercise(false);exercise(true);
        std::cout<<"Local presentation executor tests passed, workers="<<halo2::native_parallel_workers()<<'\n';
        return EXIT_SUCCESS;
    }catch(const std::exception& error) {
        std::cerr<<error.what()<<'\n';
        return EXIT_FAILURE;
    }
}
