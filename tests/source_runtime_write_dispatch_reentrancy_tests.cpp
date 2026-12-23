// Exercise the shared-lock dispatch branch deterministically, without a
// scheduling race with a real publisher. This TU owns the actual registry.
#include "../src/runtime/source_runtime_memory.cpp"
#include <chrono>
#include <future>
#include <iostream>
#include <optional>

namespace {
using namespace halo2;
using Serial=SourceRuntimeWriteSerial;
constexpr std::array word{std::byte{1},std::byte{2},std::byte{3},std::byte{4}};

void executor_lifetime() {
    SourceRuntimeMemory bank;
    bank.mount(0x1000,std::vector<std::byte>(4096),SourceRuntimeMemory::Access::ReadWrite,"retained serial");
    auto &registry=native_write_guards();
    const auto &main=dispatch_slot(registry);
    const auto before=registry.slots.size();
    auto original=std::async(std::launch::async,[&]{
        auto serial=std::make_unique<Serial>(bank,Serial::Visibility::CallBoundary);
        bank.write(0x1000,word);
        if(bank.try_callback_free_write(0x1004,word)!=registry.asymmetric_barrier)
            throw std::runtime_error("Second executor did not preserve hardware dispatch mode");
        return serial;
    }).get();
    const auto *count=registry.serials.at(&bank).count.get();
    std::weak_ptr<const Serial::Counters::Executor> original_executor=count->executor;
    std::optional<Serial> retained(std::in_place,bank,Serial::Visibility::CallBoundary);
    original.reset();
    if(registry.slots.size()!=before || main.owns(*count) ||
       original_executor.expired()==registry.asymmetric_barrier)
        throw std::runtime_error("Retiring the originating executor detached or reassigned its serial");
    const auto initial=count->owner.load();
    // Repeated thread creation can reuse TLS addresses and ids. The first
    // counter remains live until the last subscriber retires on this thread.
    for(unsigned i=0;i<4;++i)std::async(std::launch::async,[&]{
        if(dispatch_slot(registry).owns(*count))
            throw std::runtime_error("Replacement executor inherited the old single-writer counter");
        bank.write(0x1000,word);
        if(!bank.try_callback_free_write(0x1004,word))bank.write(0x1004,word);
        using Journal=detail::SourceRuntimeExcludedWrites;
        Journal::restore(bank,std::array{Journal::Store{0x1008,0,4}},word);
        {
            const std::array ranges{SourceRuntimeNativeWriteRange{0x100c,4}};
            SourceRuntimeNativeWriteWindow window(bank,ranges,*retained);
            if(!window || !window.store(0x100c,word))throw std::runtime_error("Foreign window admission changed");
        }
        if(!source_runtime_try_write_words(bank,0x1010,std::array{1u,2u},*retained)) {
            bank.write(0x1010,word);
            bank.write(0x1014,word);
        }
    }).get();
    if(retained->load()!=24 || count->owner.load()!=initial || registry.slots.size()!=before)
        throw std::runtime_error("Foreign executor lost stores, became the owner or leaked a dispatch slot");
    bank.write(0x1018,word); // Warm the old epoch on the original main slot.
    retained.reset();
    if(!original_executor.expired())throw std::runtime_error("Dead subscription retained its executor token");
    Serial replacement(bank);
    if(bank.try_callback_free_write(0x1018,word) || replacement.load())
        throw std::runtime_error("Warm dispatch survived serial replacement on the same bank");
    bank.write(0x1018,word);
    if(replacement.load()!=1 || main.owns(*registry.serials.at(&bank).count)!=registry.asymmetric_barrier)
        throw std::runtime_error("New subscription inherited a dead executor or count");
}

void queued_during_retirement() {
    using namespace std::chrono_literals;
    SourceRuntimeMemory bank;
    bank.mount(0x1000,std::vector<std::byte>(4096),SourceRuntimeMemory::Access::ReadWrite,"guarded queue");
    auto &registry=native_write_guards();
    Serial serial(bank);
    std::promise<void> ready,enter,leave,start,attempt;
    auto held=leave.get_future(),go=start.get_future();
    std::atomic<unsigned> calls{};
    source_runtime_register_write_observer(bank,&calls,[&](auto p,auto){
        ++calls;
        if(p==0x1000){enter.set_value();held.wait();}
    });
    auto queued=std::async(std::launch::async,[&]{
        bank.write(0x1004,word); // Warm the old policy before retirement.
        ready.set_value();go.wait();attempt.set_value();
        bank.write(0x1008,word);
    });
    ready.get_future().wait();
    auto active=std::async(std::launch::async,[&]{bank.write(0x1000,word);});
    enter.get_future().wait();
    auto retire=std::async(std::launch::async,[&]{source_runtime_unregister_write_observer(bank,&calls);});
    const auto end=std::chrono::steady_clock::now()+2s;
    while(!registry.writer.load() && std::chrono::steady_clock::now()<end)std::this_thread::yield();
    const bool draining=registry.writer.load();
    start.set_value();attempt.get_future().wait();
    const bool blocked=queued.wait_for(10ms)==std::future_status::timeout;
    leave.set_value();active.get();retire.get();queued.get();
    if(!draining || !blocked || calls!=2 || serial.load()!=3 ||
       !std::ranges::equal(bank.view(0x1008,4),word))
        throw std::runtime_error("Queued store escaped quiescence or called a retired observer");
}
}

int main()try {
    using namespace halo2;
    SourceRuntimeMemory bank;
    bank.mount(0x10000,std::vector<std::byte>(4096),SourceRuntimeMemory::Access::ReadWrite,"recursive admission");
    const std::array<SourceRuntimeNativeWriteRange,1> ranges{{{0x10100,4}}};
    const std::array<std::byte,4> word{};
    int owner;unsigned calls{};
    const std::array<const void*,1> allowed{{&owner}};
    auto callback=[&](auto,auto) {
        ++calls;
        SourceRuntimeNativeWriteLease lease(bank,ranges,allowed);
        if(lease||lease.refusal()!=SourceRuntimeNativeWriteRefusal::Recursion)
            throw std::runtime_error("Shared-lock callback admitted or misattributed a native lease");
        if(!dispatch_slot(native_write_guards()).depth)
            throw std::runtime_error("Shared-lock callback lost dispatch depth");
    };
    // The writer flag selects the exact slow branch that a quiescing foreign
    // publisher selects. No policy is changed while the callback is running.
    auto dispatch=[&] {
        auto &registry=native_write_guards();
        registry.writer.store(true,std::memory_order_seq_cst);
        try{bank.write(0x10100,word);}
        catch(...){registry.writer.store(false,std::memory_order_seq_cst);throw;}
        registry.writer.store(false,std::memory_order_seq_cst);
        const auto &slot=dispatch_slot(registry);
        if(slot.depth||slot.active.load())throw std::runtime_error("Slow dispatch leaked its slot");
    };
    source_runtime_register_write_guard(bank,&owner,callback);dispatch();
    source_runtime_unregister_write_guard(bank,&owner);
    source_runtime_register_write_observer(bank,&owner,callback);dispatch();
    source_runtime_unregister_write_observer(bank,&owner);
    if(calls!=2)throw std::runtime_error("Shared-lock guard/observer branches were not both exercised");
    {
        SourceRuntimeNativeWriteLease after(bank,ranges);
        if(!after)throw std::runtime_error("Slow dispatch prevented later ordinary admission");
    }
    executor_lifetime();
    queued_during_retirement();
    std::cout<<"PASS shared-lock recursive refusal, executor lifetime, serial replacement and queued retirement\n";
}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}
