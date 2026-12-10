#include "halo2/native_campaign_prepared_cache_queue_tu15.hpp"
#include "halo2/native_threads.hpp"
#include "campaign/native_campaign_cache_queue_drain_tu15.hpp"
#include "campaign/native_campaign_cache_queue_retirement_tu15.hpp"
#include "campaign/native_campaign_cache_queue_startup_tu15.hpp"
#include "campaign/native_campaign_cache_read_progress_tu15.hpp"
#include "campaign/native_campaign_cache_request_queue_tu15.hpp"
#include "campaign/native_campaign_prepared_cache_worker_io_tu15.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "platform/native_startup_resources.hpp"
#include "platform/native_tu15_async_order.hpp"
#include <algorithm>
#include <array>
#include <condition_variable>
#include <future>
#include <mutex>
#include <vector>

namespace halo2 {
namespace {
using Word=std::uint32_t;
using physics_world_runtime_detail::WorldState;
constexpr Word worker_handle=0x4ecc24u, free_lock=0x4ecc28u, pending_lock=0x4ecc2cu, wake_handle=0x4ecc30u,
    free_head=0x4ef1b8u, pending_head=0x4ef1bcu, submitted_count=0x4ef1c0u, current_job=0x51db10u;
constexpr Word arena_buffer=0x50eba0u, worker_storage_bytes=0x10000u;

void require(bool condition,const char *message) {
    if(!condition)throw FormatError(message);
}

struct SavedQueueRange {
    std::span<std::byte> destination;
    std::vector<std::byte> bytes;
    SavedQueueRange(SourceRuntimeMemory &bank,Word address,Word size)
        :destination(bank.mutable_view(address,size)),bytes(destination.begin(),destination.end()) {}
    void restore() const noexcept { std::ranges::copy(bytes,destination.begin()); }
};
}

struct NativeCampaignPreparedCacheQueueTu15::Impl {
    SourceRuntimeMemory &bank;
    std::vector<NativeCampaignPreparedCacheWorkerIoTu15> files;
    SourcePhysicsFactoryFloatingPoint fp;
    const SourcePhysicsWorldRuntimeServices quiet_services;
    const SourcePhysicsContactRecordObserver no_observer;
    NativeSynchronization synchronization{{0xf6a00001u,0xf6a00100ull,true,true}};
    const NativeSynchronizationServices sync=synchronization.services();
    NativeThreads threads{{0xf6a00101u,0xf6a00200ull}};
    const NativeThreadServices workers=threads.services();
    native_startup_resources::Worker native_worker;

    // World owns the bank between waits. The worker releases this gate at
    // its real semaphore wait, then reacquires it for the entire source pass.
    std::mutex gate;
    std::unique_lock<std::mutex> caller{gate};
    std::condition_variable advance;
    std::exception_ptr failure;
    Word stack{}, worker{}, semaphore{}, before_submissions{};
    unsigned passes{}, retired{}, submissions{};
    bool stopped_at_idle{}, joined{};
    std::array<SavedQueueRange,4> preserved;

    Impl(SourceRuntimeMemory &bank,std::span<const NativeCampaignPreparedCacheFileTu15> bindings,Word active_slot,
        SourcePhysicsFactoryFloatingPoint model_fp)
        :bank(bank),fp(model_fp),
         preserved{SavedQueueRange(bank,worker_handle,16u),
                   SavedQueueRange(bank,0x4ecc38u,free_head+8u-0x4ecc38u),
                   SavedQueueRange(bank,arena_buffer,12u),SavedQueueRange(bank,current_job,4u)} {
        require(word(worker_handle) && word(wake_handle) && word(free_head) && !word(pending_head),
            "Prepared cache worker requires the retired startup queue");
        require(!bindings.empty() && bindings.size()<=4u,"Prepared cache worker requires its admitted files");
        std::array<bool,6> registered{};
        files.reserve(bindings.size());
        for(const auto &binding:bindings) {
            require(binding.file && binding.slot<registered.size() && !registered[binding.slot] &&
                std::ranges::find(files,binding.handle,&NativeCampaignPreparedCacheWorkerIoTu15::handle)==files.end(),
                "Prepared cache worker has a duplicate or missing file binding");
            files.emplace_back(bank,*binding.file,binding.handle,binding.slot,active_slot);
            registered[binding.slot]=true;
        }
        before_submissions=word(submitted_count);
    }

    ~Impl() noexcept {
        // The gate and bank must remain valid until the host worker has left
        // its idle wait. A teardown error cannot permit dangling bank access.
        try { stop(); } catch (...) { std::terminate(); }
        for(const auto &range:preserved)range.restore();
        if(stack)bank.release(stack);
    }

    Word word(Word address) const { return physics_step_detail::r(bank,address,4); }
    void stop() {
        if(!worker || joined)return;
        if(auto error=workers.request_stop(worker))throw std::system_error(error);
        caller.unlock();
        const auto error=workers.join(worker);
        caller.lock();
        if(error)throw std::system_error(error);
        joined=true;
    }

    void close_handles() {
        physics_step_detail::FpScope control(fp);
        SourcePhysicsWorldRuntimeAbi abi{};
        abi.eflags=2;
        abi.gp[4]=stack+0xd000u;
        WorldState state{bank,no_observer,quiet_services,SourcePhysicsContactImage::TitleUpdate15};
        state.load(abi);
        auto dispatch=[this](auto &child,Word target,Word site) {
            const auto sp=child.gp[4];
            const auto handle=word(sp+4u);
            require(target==0x2dbe2au && word(sp)==site+5u,
                "Prepared cache handle close lost its source return frame");
            std::error_code result;
            switch(site) {
            case 0x120d6u:
                require(handle==worker,"Prepared cache worker close handle differs");
                result=threads.close_joined(handle);
                break;
            case 0x120e2u:
                require(handle==semaphore,"Prepared cache semaphore close handle differs");
                result=synchronization.close_semaphore(handle);
                break;
            case 0x120eeu:
            case 0x120f9u:
                require(handle==word(site==0x120eeu?pending_lock:free_lock),
                    "Prepared cache mutex close handle differs");
                result=synchronization.close_idle_mutex(handle);
                break;
            default: throw FormatError("Unowned prepared cache queue close");
            }
            if(result)throw std::system_error(result);
            child.gp[0]=1u;
            child.gp[4]+=8u;
        };
        native_campaign_cache_queue_retirement_tu15::CacheQueueRetirement(state,dispatch).close_queue_handles();
        require(state.gp[4]==abi.gp[4] && !threads.worker_count() && !synchronization.object_count(),
            "Prepared cache queue close retained worker resources");
    }

    void start(SourcePhysicsWorldRuntimeAbi &abi) {
        physics_step_detail::FpScope control(fp);
        WorldState state{bank,no_observer,quiet_services,SourcePhysicsContactImage::TitleUpdate15};
        state.load(abi);
        const auto entry_stack=abi.gp[4];
        auto dispatch=[this](auto &child,Word target,Word site){ start_service(child,target,site); };
        native_campaign_cache_queue_startup_tu15::start_queue(state,dispatch);
        abi=state.save();
        require(abi.gp[4]==entry_stack+4u && word(worker_handle)==worker &&
            word(wake_handle)==semaphore && !word(pending_head) && word(submitted_count)==before_submissions,
            "Prepared cache queue startup did not publish its worker resources");
    }

    void start_service(WorldState &state,Word target,Word site) {
        const auto sp=state.gp[4];
        const auto arg=[&](unsigned index){return word(sp+4u+index*4u);};
        const auto finish=[&](Word bytes,Word value){state.gp[0]=value;state.gp[4]+=bytes+4u;};
        require(word(sp)==site+5u,"Prepared cache queue startup return frame differs");
        if(target==0x2e02eau && (site==0x12349eu || site==0x1234aeu)) {
            require(!arg(0) && !arg(1) && !arg(2),"Prepared cache mutex frame differs");
            const auto result=sync.create_mutex(false);
            if(result.error)throw std::system_error(result.error);
            return finish(12,result.handle);
        }
        if(target==0x2e0269u && site==0x1234c3u) {
            require(!arg(0) && !arg(1) && arg(2)==150u && !arg(3),"Prepared cache semaphore frame differs");
            const auto result=sync.create_semaphore(0,150);
            if(result.error)throw std::system_error(result.error);
            semaphore=result.handle;
            return finish(16,result.handle);
        }
        if(target==0x2dc0b6u && site==0x1234fdu) {
            require(!worker && !arg(0) && arg(1)==0x4000u && arg(2)==0x1235f0u &&
                !arg(3) && !arg(4) && !arg(5),"Prepared cache worker creation frame differs");
            start_worker();
            return finish(24,worker);
        }
        require(target==0x2dbea6u && site==0x12350au && arg(0)==worker && arg(1)==1u,
            "Prepared cache worker priority frame differs");
        finish(8,native_startup_resources::raise_worker_priority(native_worker));
    }

    void start_worker() {
        const auto address=bank.find_unowned_range(0x60100000u,0x61000000u,worker_storage_bytes,4096);
        require(address.has_value(),"Prepared cache worker stack is unavailable");
        const auto index=word(0x48c920u);
        require(index<256u,"Prepared cache worker TLS index exceeds its table");
        bank.mount(*address,std::vector<std::byte>(worker_storage_bytes),SourceRuntimeMemory::Access::ReadWrite,
            "native TU1.5 prepared cache worker stack and error storage");
        stack=*address;
        physics_step_detail::w(bank,no_observer,0,stack+4u,4,stack+0x100u);
        physics_step_detail::w(bank,no_observer,0,stack+0x100u+index*4u,4,stack+0x500u);
        std::promise<native_startup_resources::Worker> identity;
        auto ready=identity.get_future();
        auto result=workers.create([this,&identity](std::stop_token stop_token) {
            try { identity.set_value(native_startup_resources::current_worker()); }
            catch(...) { identity.set_exception(std::current_exception());throw; }
            run_worker(stop_token);
        });
        if(result.error)throw std::system_error(result.error);
        worker=result.handle;
        native_worker=ready.get();
    }

    void run_worker(std::stop_token stop_token) {
        std::unique_lock lock(gate);
        try {
            physics_step_detail::FpScope control(fp);
            SourcePhysicsWorldRuntimeAbi abi{};
            abi.gp[4]=stack+0xf000u;
            abi.eflags=2;
            abi.fs_base=stack;
            abi.floating_point=fp;
            WorldState state{bank,no_observer,quiet_services,SourcePhysicsContactImage::TitleUpdate15};
            state.load(abi);
            auto dispatch=[&](auto &child,Word target,Word site) {
                queue_service(child,target,site,&lock,stop_token);
            };
            native_campaign_cache_read_progress_tu15::ReadWorkerPass body(state,dispatch);
            for(bool first=true;;first=false) {
                const auto result=body.run(first);
                ++passes;
                retired+=result==0x12367cu;
                advance.notify_one();
                // The next pass releases the gate at the original semaphore
                // wait. A submitted pass always retires or signals its retry.
            }
        } catch(const NativeWorkerStopped &) {
            stopped_at_idle=true;
            throw;
        } catch(...) {
            failure=std::current_exception();
            advance.notify_one();
            throw;
        }
    }

    void queue_service(WorldState &state,Word target,Word site,std::unique_lock<std::mutex> *worker_gate=nullptr,
        std::stop_token stop_token={}) {
        if(target==0x1232c0u && site==0x123392u) {
            // This source scope accepts one blocking request at a time. The
            // authenticated order helper also owns queue insertion itself.
            if(!native_async_order_detail::insert(state,target,[](auto &child) {
                require(native_async_order_detail::compare(child,0x1ab330u),"Prepared cache ordering comparison declined");
            }))throw FormatError("Prepared cache queue insertion declined");
            return;
        }
        if(target==0x2dc378u || target==0x2dc131u) {
            auto abi=state.save();
            require(worker_gate && abi.gp[4]<=UINT32_MAX-4u,"Prepared cache file service has no worker frame");
            const auto file=std::ranges::find(files,word(abi.gp[4]+4u),&NativeCampaignPreparedCacheWorkerIoTu15::handle);
            require(file!=files.end(),"Prepared cache worker file is absent from the selected registry record");
            require(file->try_run(bank,{site,target,false},abi,state.observe),
                "Prepared cache file service has no worker frame");
            state.load(abi);
            return;
        }
        const auto sp=state.gp[4];
        const auto arg=[&](unsigned index){return word(sp+4u+index*4u);};
        const auto finish=[&](Word bytes,Word value){state.gp[0]=value;state.gp[4]+=bytes+4u;};
        require(word(sp)==site+5u,"Prepared cache synchronization return frame differs");
        if(target==0x2dbf74u && site==0x1a3ce0u && !worker_gate) {
            yield_to_worker();
            return finish(0,1);
        }
        const auto handle=arg(0);
        if(target==0x2e0478u) {
            require(arg(1)==0xffffffffu,"Prepared cache queue wait must be indefinite");
            if(site==0x12360au) {
                require(worker_gate && handle==semaphore,"Prepared cache idle wait has no worker semaphore");
                worker_gate->unlock();
                try { acquire_native_synchronization(sync,handle,0xffffffffu,stop_token,5); }
                catch(...) { worker_gate->lock();throw; }
                worker_gate->lock();
            } else {
                require(handle==word(free_lock) || handle==word(pending_lock),"Prepared cache mutex is unavailable");
                acquire_native_synchronization(sync,handle,arg(1),{},5);
            }
            return finish(8,0);
        }
        if(target==0x2e0342u) {
            require(handle==word(free_lock) || handle==word(pending_lock),"Prepared cache mutex release differs");
            if(auto error=sync.release_mutex(handle))throw std::system_error(error);
            return finish(4,1);
        }
        require(target==0x2e02c4u && handle==semaphore && arg(1)==1u && arg(2),
            "Prepared cache signal frame differs");
        const auto result=sync.release_semaphore(handle,1);
        if(result.error)throw std::system_error(result.error);
        require(result.previous_count.has_value(),"Prepared cache signal has no previous count");
        physics_step_detail::w(bank,no_observer,0,arg(2),4,Word(*result.previous_count));
        finish(12,1);
    }

    void yield_to_worker() {
        require(!joined && word(pending_head) && submissions==retired+1u,
            "Prepared cache caller has no pending worker request");
        const auto before=passes;
        advance.wait(caller,[&]{return passes!=before || failure;});
        if(failure)std::rethrow_exception(failure);
    }
};

NativeCampaignPreparedCacheQueueTu15::NativeCampaignPreparedCacheQueueTu15(SourceRuntimeMemory &bank,
    SourceRuntimePreparedCacheTagFile &file,Word handle,Word slot,SourcePhysicsWorldRuntimeAbi &startup,
    SourcePhysicsFactoryFloatingPoint fp,Word active_slot)
    :NativeCampaignPreparedCacheQueueTu15(bank,std::array{NativeCampaignPreparedCacheFileTu15{&file,handle,slot}},
        active_slot==UINT32_MAX?slot:active_slot,startup,fp) {}

NativeCampaignPreparedCacheQueueTu15::NativeCampaignPreparedCacheQueueTu15(SourceRuntimeMemory &bank,
    std::span<const NativeCampaignPreparedCacheFileTu15> files,Word active_slot,SourcePhysicsWorldRuntimeAbi &startup,
    SourcePhysicsFactoryFloatingPoint fp)
    :impl_(std::make_unique<Impl>(bank,files,active_slot,fp)) {
    impl_->start(startup);
}

NativeCampaignPreparedCacheQueueTu15::~NativeCampaignPreparedCacheQueueTu15()=default;

void NativeCampaignPreparedCacheQueueTu15::submit(SourcePhysicsWorldRuntimeAbi &abi) {
    auto &q=*impl_;
    require(!q.joined && q.submissions==q.retired && !q.word(pending_head) && q.word(free_head),
        "Prepared cache blocking caller overlapped its last request");
    physics_step_detail::FpScope control(q.fp);
    // The platform wrapper owns these stores. World observers remain on the
    // calling thread; the worker uses its own source service context.
    WorldState state{q.bank,q.no_observer,q.quiet_services,SourcePhysicsContactImage::TitleUpdate15};
    state.load(abi);
    auto dispatch=[&](auto &child,Word target,Word site){q.queue_service(child,target,site);};
    native_campaign_cache_request_queue_tu15::ReadRequestQueue(state,dispatch).submit();
    abi=state.save();
    ++q.submissions;
}

void NativeCampaignPreparedCacheQueueTu15::wait_for_pass(SourcePhysicsWorldRuntimeAbi &abi) {
    auto &q=*impl_;
    require(q.word(abi.gp[4])==0x1258a5u,"Prepared cache blocking caller lost its wait return frame");
    q.yield_to_worker();
    abi.gp[4]+=4u;
}

void NativeCampaignPreparedCacheQueueTu15::drain(SourcePhysicsWorldRuntimeAbi &abi) {
    auto &q=*impl_;
    require(!q.joined,"Prepared cache cannot drain a stopped worker");
    physics_step_detail::FpScope control(q.fp);
    WorldState state{q.bank,q.no_observer,q.quiet_services,SourcePhysicsContactImage::TitleUpdate15};
    state.load(abi);
    auto dispatch=[&](auto &child,Word target,Word site){q.queue_service(child,target,site);};
    native_campaign_cache_queue_drain_tu15::CacheQueueDrain(state,dispatch).drain();
    abi=state.save();
}

void NativeCampaignPreparedCacheQueueTu15::finish(unsigned expected_requests) {
    auto &q=*impl_;
    require(q.submissions==expected_requests && q.retired==expected_requests &&
        q.word(submitted_count)==q.before_submissions+expected_requests && !q.word(pending_head),
        "Prepared cache worker did not retire the expected source requests");
    q.stop();
    require(q.stopped_at_idle && q.workers.outcome(q.worker).state==NativeThreadState::Stopped,
        "Prepared cache worker did not join at its source idle wait");
    q.close_handles();
}

} // namespace halo2
