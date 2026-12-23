#include "halo2/source_runtime_host_physical_memory.hpp"
#include "halo2/detail/source_runtime_physical_guard.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include <array>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <pthread.h>
#include <stdexcept>

namespace {
thread_local bool count_mutexes{};
thread_local std::size_t mutexes{};
void check(bool value,const char *message){if(!value)throw std::runtime_error(message);}
template<class F>void rejected(F f){bool failed=false;try{f();}catch(const std::runtime_error&){failed=true;}
    check(failed,"Protected source write was accepted");}
}
extern "C" int __real_pthread_mutex_lock(pthread_mutex_t *);
extern "C" int __wrap_pthread_mutex_lock(pthread_mutex_t *mutex) {
    if(count_mutexes)++mutexes;
    return __real_pthread_mutex_lock(mutex);
}
int main(int argc,char **)try {
    if(argc>1)::setenv("HALO2_REFERENCE_ALL_PHYSICAL_WRITE_GUARDS","1",1);
    using namespace halo2;
    SourceRuntimeMemory memory;SourceRuntimeHostPhysicalMemory physical(memory);
    const std::array<std::byte,4096> zero{};
    memory.mount(0x1000,zero,SourceRuntimeMemory::Access::ReadWrite,"translated ordinary stores");
    memory.mount(0x7ffff000u,zero,SourceRuntimeMemory::Access::ReadWrite,"last ordinary page");
    memory.mount(0x3000,zero,SourceRuntimeMemory::Access::ReadOnly,"ordinary read-only resource");
    const auto base=physical.allocate({0x3000,0,0x2fff,4096,4});
    check(base==0x80000000u,"Physical adapter lost its upper-half token namespace");
    const std::array value{std::byte{0xa7}};
    std::size_t observed{};int owner;
    source_runtime_register_write_observer(memory,&owner,[&](auto,auto){++observed;});
    // Claim the executor's registry slot before counting physical-policy
    // mutexes. This validates the first span without writing or notifying.
    memory.validate_mutable_view(0x1000u,value.size());
    check(!observed,"Address validation notified the store observer");
    const auto begin=std::chrono::steady_clock::now();
    count_mutexes=true;
    constexpr unsigned stores=2000000;
    for(unsigned i=0;i<stores;++i)memory.write(0x1000u+(i&255u),value);
    count_mutexes=false;
    const auto elapsed=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count();
    check(observed==stores,"Ordinary store auditing was skipped");
    memory.write(0x7fffffffu,value); // End exactly at the physical boundary.
    physical.protect(base,4096,2);
    const auto old=memory.view(0x7fffffffu,1)[0];const auto before=observed;
    const std::array crossing{std::byte{0x12},std::byte{0x34}};
    rejected([&]{memory.write(0x7fffffffu,crossing);});
    check(memory.view(0x7fffffffu,1)[0]==old,"Rejected cross-boundary write changed its ordinary prefix");
    rejected([&]{memory.write(base,value);});
    rejected([&]{memory.write(memory.native_address(base,1),value);});
    rejected([&]{(void)memory.mutable_view(base,1);});
    rejected([&]{memory.validate_mutable_view(base,1);});
    rejected([&]{memory.write(0x3000,value);});
    check(observed==before,"Rejected protected write reached observers");
    memory.write(base+4096,value);
    check(memory.view(base+4096,1)[0]==value[0],"Writable physical page changed");
    physical.protect(base,4096,4);memory.write(base,value);
    source_runtime_unregister_write_observer(memory,&owner);
    // Prime the ordinary dispatch and change the page mirror without
    // replacing the guard. A cached success is never a future permission.
    SourceRuntimeWriteSerial serial(memory);
    for(unsigned n=0;n<24;++n) {
        const auto address=base+(n%3u)*4096u;
        const std::array input{std::byte(n+1),std::byte{0x27},std::byte{0xb3},std::byte{0xe0}};
        const auto previous=serial.load();
        if(!memory.try_callback_free_write(address,input))memory.write(address,input);
        check(serial.load()==previous+1,"Physical store lost or doubled its write count");
        physical.protect(address,4096,2);
        check(!memory.try_callback_free_write(address,value),"Warm physical write missed a protected page");
        rejected([&]{memory.write(address,value);});
        if(address!=base) {
            const auto prior=memory.view(address-1,1)[0];
            rejected([&]{memory.write(address-1,crossing);});
            check(memory.view(address-1,1)[0]==prior,"Cross-page rejection changed a writable prefix");
        }
        check(serial.load()==previous+1 && memory.view(address,1)[0]==input[0],
            "Rejected physical store changed the serial or memory");
        physical.protect(address,4096,4);
    }
    // Arbitrary guards, even with the same inert range as the real
    // physical policy, always execute in their original dispatch order.
    std::size_t guarded{};
    source_runtime_register_write_guard(memory,&owner,[&](auto,auto){++guarded;},0x80000000ull);
    for(unsigned i=0;i<4;++i) {
        check(!memory.try_callback_free_write(base,value),"Physical dispatch ignored another guard");
        memory.write(base,value);
    }
    source_runtime_unregister_write_guard(memory,&owner);
    check(guarded==4,"Ordinary guard count changed on a physical store");
    // Simulate the independent CPU bitmap owner sharing the upper half.
    auto bitmap=std::make_shared<detail::PhysicalProtection>();
    source_runtime_register_write_guard(memory,&owner,detail::PhysicalWriteGuard{bitmap,false},0x80000000ull);
    memory.write(base,value);
    bitmap->mark(base,true);
    check(!memory.try_callback_free_write(base,value),"Second physical owner was skipped");
    rejected([&]{memory.write(base,value);});
    bitmap->mark(base,false);
    physical.protect(base,4096,2);
    rejected([&]{memory.write(base,value);});
    physical.protect(base,4096,4);
    memory.write(base,value);
    source_runtime_unregister_write_guard(memory,&owner);
    std::cout<<"stores="<<stores<<" elapsed_ms="<<elapsed<<" ordinary_physical_mutex_locks="<<mutexes<<'\n';
    if(argc>1)check(mutexes==stores,"All-ranges control did not observe one physical mutex per store");
    else check(!mutexes,"Ordinary translated writes still acquire the physical-page protection mutex");
    std::cout<<"PASS physical guards, native aliases, boundary rejection, unchanged ordinary permissions and observers\n";
    return 0;
}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}
