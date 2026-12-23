#include "halo2/source_runtime_memory.hpp"
#include "physics/runtime/completed_body_pose_fields.hpp"
#include "halo2/detail/source_runtime_word_watch.hpp"
#include "halo2/detail/source_runtime_render_fields.hpp"
#include "halo2/detail/source_runtime_excluded_writes.hpp"
#include <algorithm>
#include <array>
#include <cstdlib>
#include <iostream>
#include <stdexcept>

#if defined(HALO2_TEST_RENDER_FIELD_MAPPINGS)
#include <cerrno>
#include <sys/mman.h>
namespace field_mapping_test {
enum class Failure { none, allocation, advice };
struct Counts {
    Failure failure{};
    unsigned maps{},advice{},unmaps{};
    bool active{};
    struct Region { void* p{}; std::size_t bytes{}; };
    std::array<Region,2> regions{};
};
thread_local Counts calls;
extern "C" void* __real_mmap(void*,std::size_t,int,int,int,off_t);
extern "C" int __real_madvise(void*,std::size_t,int);
extern "C" int __real_munmap(void*,std::size_t);
extern "C" void* __wrap_mmap(void* p,std::size_t n,int prot,int flags,int fd,off_t at) {
    if(calls.active) {
        if(p || prot!=(PROT_READ|PROT_WRITE) || flags!=(MAP_PRIVATE|MAP_ANONYMOUS) || fd!=-1 || at)std::abort();
        ++calls.maps;
        if(calls.failure==Failure::allocation){errno=ENOMEM;return MAP_FAILED;}
    }
    const auto out=__real_mmap(p,n,prot,flags,fd,at);
    if(calls.active)calls.regions.at(calls.maps-1)={out,n};
    return out;
}
extern "C" int __wrap_madvise(void* p,std::size_t n,int advice) {
#if defined(MADV_NOHUGEPAGE)
    if(calls.active) {
        const auto& region=calls.regions.at(calls.maps-1);
        if(!p || p==MAP_FAILED || advice!=MADV_NOHUGEPAGE || region.p!=p || region.bytes!=n)std::abort();
        ++calls.advice;
        if(calls.failure==Failure::advice){errno=EINVAL;return -1;}
        // Successful advice does not alter byte semantics. Keep this branch
        // independent of the test machine's transparent huge-page policy.
        return 0;
    }
#endif
    return __real_madvise(p,n,advice);
}
extern "C" int __wrap_munmap(void* p,std::size_t n) {
    if(calls.active) {
        auto& region=calls.regions.at(calls.unmaps);
        if(region.p!=p || region.bytes!=n)std::abort();
    }
    const int result=__real_munmap(p,n);
    if(calls.active) {
        if(result!=0)std::abort();
        ++calls.unmaps;
    }
    return result;
}
} // namespace field_mapping_test
#endif

namespace {
using namespace halo2;
using Fields=detail::SourceRuntimeRenderFields;
using Memory=SourceRuntimeMemory;
using Access=Memory::Access;
void require(bool ok,const char *what) {if(!ok)throw std::runtime_error(what);}
template<class F> void rejects(F fn) {
    try {fn();}catch(const std::exception&){return;}
    throw std::runtime_error("Render field guard did not reject");
}
constexpr std::byte a{0x17},b{0x5a},c{0xa5};
#if defined(HALO2_TEST_RENDER_FIELD_MAPPINGS) && defined(MADV_NOHUGEPAGE)
void physical_render_storage() {
    using namespace field_mapping_test;
    constexpr auto owner="actual host physical allocation pages";
    constexpr auto base=0x80061000u,threshold=2u*1024u*1024u;
    const bool dense=std::getenv("HALO2_REFERENCE_DENSE_RENDER_FIELDS")!=nullptr;
    Memory m;
    Fields(m).finish(); // Evict a previous fixture's unused capacity.
    const auto mount=[&](unsigned start,unsigned n,const char* name,std::byte value) {
        m.mount(start,std::vector<std::byte>(n,value),Access::ReadWrite,name);
    };
    const auto ordinary=[&](unsigned start,unsigned n,const char* name) {
        mount(start,n,name,a);
        calls.active=true;
        Fields frame(m);frame.claim(start,1);
        frame.finish();Fields(m).finish();
        calls.active=false;
        require(!calls.maps,"Unrelated render storage received physical page policy");
        m.release(start);
    };
    ordinary(base,threshold-4096u,owner);
    ordinary(base,threshold+1u,owner);
    ordinary(base+1u,threshold,owner);
    ordinary(0x61000u,threshold,owner);
    ordinary(base,threshold,"other allocation");
    for(const auto failure:{Failure::none,Failure::allocation,Failure::advice}) {
        calls={failure};
        const auto check_counts=[&](unsigned allocated,unsigned retained) {
            const auto maps=dense?0u:allocated;
            const auto advised=failure==Failure::allocation?0u:maps;
            const auto live=dense || failure!=Failure::none?0u:retained;
            require(calls.maps==maps && calls.advice==advised && calls.unmaps==advised-live,
                    "Wrong render storage fallback, lifetime or reallocation");
        };
        for(unsigned i=0;i<3;++i) {
            const unsigned n=threshold+(i==2?4096u:0u);
            const auto value=i==1?c:a;
            mount(base,n,owner,value);
            const auto address=base+4095u;
            const auto input=m.view(address-1,6);
            const auto original=m.native_address(address,4);
            calls.active=true;
            Fields frame(m);
            errno=EDOM;
            frame.claim(address,4);
            require(errno==EDOM,"Render allocation leaked a failed system call");
            const auto temporary=m.native_address(address,4);
            require(original!=temporary && m.source_address(temporary,4)==address &&
                    m.view(address,4)[0]==value,"Stale physical render bytes or alias");
            m.write(address-1,std::array{b,b,b,b,b,b});
            require(input.front()==value && input.back()==value && m.view(temporary,4)[3]==b,
                    "Private write escaped its presentation frame");
            const auto stats=frame.finish();
            require(stats.private_bytes==4 && stats.output_bytes==2 && input.front()==b &&
                    input[1]==value && input[4]==value && input.back()==b &&
                    m.native_address(address,4)==original,"Retirement published the wrong bytes");
            rejects([&]{(void)m.source_address(temporary,4);});
            calls.active=false;
            check_counts(i==2?2:1,1);
            m.release(base);
        }
        calls.active=true;
        Fields(m).finish();
        calls.active=false;
        check_counts(2,0);
    }
}
#else
void physical_render_storage() {}
#endif

void completed_body_pose_fields() {
    using Pose=detail::CompletedBodyPoseFields;
    constexpr auto stack=0x60000100u,world=0x82d02ff8u,region=0x82d02000u,cache=0x4f3ce4u;
    Memory m;
    const auto physical=std::make_shared<std::vector<std::byte>>(0x3000u,a);
    unsigned checks{};
    auto lease=std::make_shared<SourceRuntimeMemoryBacking>(physical,*physical,
        [&](auto at,auto){++checks;if(at==world+64u)throw std::runtime_error("protected");});
    m.mount(region,lease,Access::ReadWrite,"completed body physical");
    m.mount(stack-0x100u,std::vector<std::byte>(0x2000u,a),Access::ReadWrite,"body arguments");
    m.mount(cache,std::array{a,a,a,a},Access::ReadWrite,"animation job");
    const auto original=m.checkpoint();
    const auto no_change=[](auto,auto){throw std::runtime_error("topology changed");};
    for(unsigned mode=0;mode<5;++mode) {
        const bool observed=mode==3;
        const bool every=mode==4;
        SourceRuntimeWriteSerial serial(m,every?SourceRuntimeWriteSerial::Visibility::EveryStore:
            SourceRuntimeWriteSerial::Visibility::CallBoundary);
        std::vector<std::uint32_t> stores;
        if(observed)source_runtime_register_write_observer(m,&stores,[&](auto at,auto){stores.push_back(at);});
        const auto before=serial.load();
        const auto guard_checks=checks;
        {
            Pose pose(m,mode!=1,mode==2,no_change);
            require(pose.isolated()==(mode==0),"Completed pose ignored policy, reference or observer");
            m.write(stack,std::array{b,c,b,a});
            m.write(world,std::array{c,b,a,a,b,a,b,c,a,b,c,a});
            m.write(world+5u,std::array{c,c,c,c,c});
            m.write(cache,std::array{b,c,a,c});
            require(m.view(stack,2)[1]==c && m.view(cache,1)[0]==b && m.view(world,10)[8]==c,
                    "Completed body lost a temporary field");
            require((*physical)[world-region]==(pose.isolated()?a:c),
                    "A private body write leaked into the simulation bank");
            rejects([&]{m.release(cache);});
            rejects([&]{m.write(world+64u,std::array{b});});
        }
        if(observed)source_runtime_unregister_write_observer(m,&stores);
        require(m.checkpoint()==original && checks>guard_checks,
                "Body retirement lost memory or a physical guard");
        require(serial.load()==before+(mode==0?4u:8u),"Unexpected body store or rollback count");
        if(observed)require(stores==std::vector<std::uint32_t>{
            stack,world,world+5u,cache,cache,world+5u,world,stack},"Body observer rollback order");
    }
    unsigned calls{};
    detail::SourceRuntimeWordWatch watch([&](auto,auto){++calls;});
    watch.reset(std::array{cache});
    source_runtime_register_write_observer(m,&calls,std::ref(watch));
    {
        Pose external(m,true,false,no_change);
        require(!external.isolated(),"Arbitrary word observer treated as a receipt invalidator");
        m.write(cache,std::array{c});
    }
    source_runtime_unregister_write_observer(m,&calls);
    require(calls==2 && m.checkpoint()==original,"Word observer lost its ordered rollback");
    // Force unwinding with a live private page. The next sample may use
    // the same addresses only after the previous capture has retired.
    try {
        Pose first(m,true,false,no_change);
        m.write(stack,std::array{b,c,b,a});
        {
            Pose second(m,true,false,no_change);
            require(!second.isolated(),"Nested pose replaced the outer frame");
            m.write(stack,std::array{a});
        }
        require(m.view(stack,1)[0]==b,"Nested journal lost the enclosing sample");
        throw 12;
    } catch(int value) {require(value==12,"Lost body publication exception");}
    require(m.checkpoint()==original && Fields::supported(m),"Failed body sample survived an exception");
    m.release(region);
    m.mount(region,std::vector<std::byte>(0x3000u,c),Access::ReadWrite,"rebound body");
    {
        Pose second(m,true,false,no_change);
        require(second.isolated(),"Completed pose field reuse declined");
        m.write(world,std::array{a,b});
        require(m.view(world,1)[0]==a,"Rebound body lost its field");
    }
    require(m.view(world,1)[0]==c,"Retired body reached the rebound page");
}
void retirement_masks() {
    // Include both halves of every 64-byte mask, all possible tail sizes,
    // and fields crossing an unaligned region's interior page boundary.
    for(unsigned tail=0;tail<64;++tail)for(unsigned mode=0;mode<4;++mode) {
        const unsigned base=0x20000u+tail;
        constexpr unsigned n=4096u+128u;
        Memory m;
        std::vector<std::byte> expected(n,a);
        m.mount(base,expected,Access::ReadWrite,"scene retirement");
        SourceRuntimeWriteSerial serial(m,SourceRuntimeWriteSerial::Visibility::CallBoundary);
        const auto original=m.view(base,n);
        Fields frame(m);
        unsigned claimed{},changed{};
        for(unsigned i=0;i<n;++i) {
            const unsigned lane=(base+i)%64;
            const bool owned=i==0 || (base+i)%4096==0 ||
                (mode==0?lane==31 || lane==32:mode==1?lane==tail:mode==2?lane%2==0:lane!=tail);
            if(owned) {
                frame.claim(base+i,1);
                ++claimed;
                if(i%8==0)frame.claim(base+i,1);
            } else if((i+mode)%5!=0) {
                expected[i]=i%2?b:c;
                ++changed;
            }
        }
        auto out=m.mutable_view(base,n);
        for(unsigned i=0;i<n;++i)if((i+mode)%5!=0)out[i]=i%2?b:c;
        require(std::ranges::all_of(original,[](std::byte x){return x==a;}),
                "Retirement changed an input before publication");
        const auto writes=serial.load();
        const auto result=frame.finish();
        require(result.private_bytes==claimed && result.output_bytes==changed &&
                serial.load()==writes && std::ranges::equal(m.view(base,n),expected),
                "Retirement mask lost a byte, counted an unchanged byte or repeated an observation");
    }
}
void pinned_fields() {
    using Writes=detail::SourceRuntimeExcludedWrites;
    Memory m;
    m.mount(0x1000,std::vector<std::byte>(0x3000,a),Access::ReadWrite,"WORLD");
    SourceRuntimeWriteSerial serial(m,SourceRuntimeWriteSerial::Visibility::CallBoundary);
    const auto start=serial.load();
    const auto old=m.view(0x1000u,4);
    const std::array ranges{Writes::Range{0x1180u,0x1184u}};
    Fields f(m);
    unsigned regular{},persistent{},observed{},guard{};
    Writes journal(0x3000u,0x4000u,[&](auto at,auto n) {
        if(at==0x1180u && n==4u) {++persistent;return;}
        if(at<0x1184u && std::uint64_t(at)+n>0x1180u)throw std::runtime_error("resource overlap");
        ++regular;
        f.claim(at,n);
    });
    journal.capture_into(f,ranges);
    source_runtime_register_write_observer(m,&journal,journal);
    const std::array word{b,b,b,b};
    m.write(0x1000u,word);
    require(m.view(0x1000u,4)[0]==b && old[0]==a,"First write used stale input pointer");
    require(!journal.try_capture(0x1000u,old,nullptr),"Pointer to input admitted for pin");
    require(!m.try_callback_free_write(0x1004u,word),"Capture bypassed its owner");
    for(unsigned i=1;i<=24;++i)m.write(0x1000u+4*i,word);
    m.write(0x1180u,word);
    m.write(0x3000u,word);
    rejects([&]{m.write(0x117eu,word);});
    const auto after=serial.load();
    source_runtime_register_write_guard(m,&guard,[&](auto,auto){++guard;throw std::runtime_error("stop");});
    rejects([&]{m.write(0x1100u,word);});
    require(guard==1 && m.view(0x1100u,1)[0]==a && serial.load()==after,"Pinned store crossed write guard");
    source_runtime_unregister_write_guard(m,&guard);
    source_runtime_register_write_observer(m,&observed,[&](auto,auto){++observed;});
    m.write(0x1064u,word);
    source_runtime_unregister_write_observer(m,&observed);
    m.write(0x1ffeu,word);
    m.write(0x2004u,word);
    source_runtime_unregister_write_observer(m,&journal);
    const auto stats=f.finish();
    require(stats.render_writes==28 && regular+stats.pinned_writes==28 &&
            persistent==1 && observed==1 && stats.pinned_writes<=stats.retained_writes,
            "Changed pinned field, persistent or observed counts");
    if(!std::getenv("HALO2_REFERENCE_WRITE_DISPATCH") && !std::getenv("HALO2_REFERENCE_WARM_SCALAR_STORE"))
        require(stats.pinned_writes>=24,"No retained field in the warm dispatcher");
    require(after>=start+27 && serial.load()==after+3 &&
            m.view(0x1ffeu,4)[0]==a && m.view(0x2004u,1)[0]==a &&
            m.view(0x1180u,1)[0]==b && m.view(0x3000u,1)[0]==b,"Changed published field outputs or serial");
}
void reserved_nodes() {
    constexpr auto at=0x41000u;
    constexpr auto bytes=5u*4096u;
    Memory m;
    m.mount(at,std::vector<std::byte>(bytes,a),Access::ReadWrite,"model");
    m.mount(at-64u,std::vector<std::byte>(64u,c),Access::ReadWrite,"edge");
    m.mount(at+bytes,std::vector<std::byte>(4096u,c),Access::ReadOnly,"protected");
    const auto native=m.native_address(at,bytes);
    const auto input=m.view(at,bytes);
    const auto indexed=m.direct_page(at,4)!=nullptr;
    const auto initial=m.checkpoint();
    SourceRuntimeWriteSerial serial(m,SourceRuntimeWriteSerial::Visibility::CallBoundary);
    const auto start=serial.load();
    const auto boundary=at+4094u;
    const std::array data{b,b,b,b};
    Fields fields(m);
    fields.reserve_nodes(boundary,4);
    fields.reserve_nodes(at+8192u,4096u);
    fields.reserve_nodes(at+12288u,4096u);
    fields.reserve_nodes(at+16384u,4095u);
    fields.reserve_nodes(at-4u,4);
    rejects([&]{fields.reserve_nodes(at+bytes,4);});
    rejects([&]{fields.reserve_nodes(at,0);});
    rejects([&]{m.release(at);});
    require(Fields::owns(m,boundary,4) && !Fields::owns(m,boundary,5),"Reserved mask lost its limits");
    require(!Fields::prepare_owned(m,boundary,5),"Activation escaped its exact mask");
    if(indexed) {
        require(!m.direct_page(boundary,1) && !m.direct_page(at+4096,1) &&
                !m.try_write_extent(boundary,4) && !m.try_read_view(boundary,4),
                "Topology probe materialized or exposed an input");
        require(!m.try_callback_free_write(at+8192u,data),"Cold page accepted an unchecked store");
    }
    int guard=0,observed=0;
    source_runtime_register_write_guard(m,&guard,[&](auto,auto){++guard;throw std::runtime_error("denied");});
    rejects([&]{m.write(at+8192u,data);});
    source_runtime_unregister_write_guard(m,&guard);
    require(guard==1 && serial.load()==start,"Denied store escaped into write accounting");
    if(indexed)require(!m.direct_page(at+8192u,1),"Denied store consumed a cold page");
    source_runtime_register_write_observer(m,&observed,[&](auto address,auto n) {
        require(address==boundary && n==4 && m.view(address,n)[0]==a,"Observer lost the source preimage");
        ++observed;
    });
    m.write(boundary,data);
    source_runtime_unregister_write_observer(m,&observed);
    const auto shown=m.native_address(boundary,4);
    require(observed==1 && serial.load()==start+1 && input[4094]==a &&
            std::ranges::equal(m.view(native+4094u,4),data) &&
            m.source_address(shown,4)==boundary && shown!=native+4094u,
            "Cross-page first access published stale node aliases");
    require(Fields::prepare_owned(m,at+8192u,4096u) && Fields::prepare_owned(m,at+8192u,4),
            "Refused ownership of an exact matrix page");
    if(indexed)require(m.direct_page(at+8192u,4) && m.try_write_extent(at+8192u,4),
                         "Prepared chain did not receive a private output");
    m.mutable_view(at+8192u,4)[1]=c;
    m.write(at-2u,data);
    // A later store outside the sparse mask must survive retirement,
    // even if it was the first access on a reserved page.
    m.write(at+bytes-2u,std::array{b,c});
    require(m.checkpoint()==initial && serial.load()==start+4,"Private store changed a pinned input");
    const auto stats=fields.finish();
    require(stats.private_bytes==4+4096+4096+4095+4 && stats.output_bytes==3,
            "Cold page changed private or retained output accounting");
    if(indexed)require(stats.reserved_pages==5 && stats.unused_pages==1,
                         "Unused matrix page was copied before a request");
    require(m.view(at-1u,1)[0]==c && m.view(at,2)[1]==b && m.view(boundary,4)[0]==a &&
            m.view(at+8193u,1)[0]==a && m.view(at+bytes-2u,2)[0]==a && m.view(at+bytes-1u,1)[0]==c &&
            m.native_address(at,bytes)==native,"Retirement lost an input or neighboring output");
    rejects([&]{(void)m.source_address(shown,4);});
    rejects([&]{fields.reserve_nodes(at,1);});
    if(indexed)require(m.direct_page(at+12288u,1)->bytes==input.data()+12288u,
                         "Unused direct page lost its original binding");
    {
        Fields next(m);next.reserve_nodes(at,bytes);
        next.claim(at+1u,4);
        require(m.view(at+1u,1)[0]==b && m.view(at+2u,1)[0]==a,"Reused page retained a stale value");
    }
}
void retained_fields() {
    Memory m;
    constexpr auto base=0x101000u;
    m.mount(base,std::vector<std::byte>(0x2000,a),Access::ReadWrite,"ordinary");
    m.mount(0x1000u,std::array{a,a,a,a},Access::ReadWrite,"same cache slot");
    m.mount(0x1004u,std::array{a,a,a,a},Access::ReadOnly,"read only neighbour");
    m.reserve(0x4000u,4096,512,"mixed commitment");
    m.commit(0x4000u,std::vector<std::byte>(512,a));
    m.reserve(0x6000u,8192,4096,"committed page");
    m.commit(0x6000u,std::vector<std::byte>(4096,a));
    const auto original=m.checkpoint();
    Fields f(m);
    f.claim(base+63,5);
    f.claim(base+9,1);
    f.claim(0x1000u,2);
    f.claim(0x1002u,2);
    rejects([&]{f.claim(0x1004u,1);});
    f.claim(0x4000u,4);
    rejects([&]{f.claim(0x4200u,4);});
    rejects([&]{m.commit(0x4200u,std::array<std::byte,512>{});});
    f.claim(0x6000u,4);
    f.claim(0x6fffu,1);
    rejects([&]{f.claim(0x7000u,1);});
    f.claim(base+4094,8);
    f.claim(base+4097,4);
    require(Fields::owns(m,base+4094,8) && Fields::owns(m,base+4097,4) &&
            Fields::owns(m,base+63,5),"Lost private byte range");
    require(!Fields::owns(m,base+4093,9) && !Fields::owns(m,base+4094,9) &&
            !Fields::owns(m,base+9,55) && !Fields::owns(m,0x1003u,2) &&
            !Fields::owns(m,base,0) && !Fields::owns(m,0xfffffffeu,4),
            "Unclaimed byte admitted to private range");
    m.write(base+4094,std::array{b,b,b,b,b,b,b,b});
    m.write(0x1000u,std::array{b,b,b,b});
    const auto result=f.finish();
    require(!Fields::owns(m,base+4094,8),"Retired field still owned");
    require(result.retained_writes==4 && result.private_bytes==27,
            "Missed retained field or admitted an invalid range");
    require(m.checkpoint()==original,"Page reuse changed input or commitment");
}
void merge_regions() {
    Memory m;
    constexpr auto base=0x20000u;
    m.mount(base+4096u,std::vector<std::byte>(4096u,a),Access::ReadWrite,"old");
    {Fields old(m);old.claim(base+4097u,1);}
    m.release(base+4096u);
    m.mount(base,std::vector<std::byte>(8192u,b),Access::ReadWrite,"combined");
    const auto input=m.checkpoint();
    for(unsigned i=0;i<2;++i) {
        Fields f(m);
        f.claim(base+4095u,4);
        require(Fields::owns(m,base+4095u,4) && Fields::owns(m,base+4096u,3) &&
                !Fields::owns(m,base+4096u,4),"Ownership followed an obsolete region");
        m.write(base+4095u,std::array{a,a,c,c});
        require(f.finish().private_bytes==4u && m.checkpoint()==input,"Frame reused obsolete region");
    }
}
void fields(bool second) {
    Memory m;
    constexpr auto base=0x80000143u,body=0x80001ffbu;
    // Include unaligned edges, a full page boundary and a pair of
    // adjacent image globals owned by separate allocations.
    const auto n=second?0x68a0u:0x40bfu;
    auto storage=std::make_shared<std::vector<std::byte>>(n,a);
    std::size_t checks{};
    auto lease=std::make_shared<SourceRuntimeMemoryBacking>(storage,*storage,
        [&](auto at,auto){++checks;if(at==body+19u)throw std::runtime_error("protected");});
    m.mount(base,lease,Access::ReadWrite,"physical WORLD");
    m.mount(0x4f3ce4u,std::array{a,a,a,a},Access::ReadWrite,"query");
    m.mount(0x4f3ce8u,std::array{a,a,a,a},Access::ReadWrite,"marks");
    m.mount(0x5000u,std::vector<std::byte>(0x3000u,a),Access::ReadWrite,"ordinary");
    SourceRuntimeWriteSerial serial(m,SourceRuntimeWriteSerial::Visibility::CallBoundary);
    const auto original=m.checkpoint();
    const auto native=m.native_address(body,16);
    const auto *bytes=m.view(body,16).data();
    Fields f(m);
    require(!Fields::supported(m),"Double projection");
    rejects([&]{Fields nested(m);});
    rejects([&]{f.claim(0x3000u,1);});
    // Entire node buffers are protected from later render callbacks.
    f.reserve_nodes(body,16);
    const auto shown=m.native_address(body,16);
    require(native!=shown && m.source_address(shown,16)==body && m.source_address(native,16)==body,
            "Native render address binding");
    rejects([&]{m.release(base);});
    std::array<std::byte,16> values;
    values.fill(b);
    m.write(body,values);
    std::array<std::byte,16> read;
    m.read_vector(body,read);
    require(read==values && std::ranges::equal(m.view(native,16),values) &&
            std::ranges::equal(*m.try_read_view(body,16),values) &&
            m.direct_page(body,1)->bytes[body&4095u]==b,"Page crossing lost a node");
    require(bytes[0]==a && (*storage)[body-base+15]==a && m.checkpoint()==original,
            "A render write modified a simulation input");
    rejects([&]{m.write(body+19u,std::array{b});});
    require(checks==2u,"Backing guard bypass");
    int owner{};
    source_runtime_register_write_observer(m,&owner,detail::SourceRuntimeExcludedWrites(
        0x60000000u,0x60100000u,[&](auto at,auto size){f.claim(at,size);}));
    m.write(0x4f3ce4u,std::array{b,b,b,b,b,b});
    m.write(0x5002u,std::array{b,b});
    m.mutable_view(0x5010u,3)[1]=b;
    m.write(base,std::array{b});m.write(base+n-1u,std::array{c});
    source_runtime_unregister_write_observer(m,&owner);
    require(m.view(0x5002u,1)[0]==b && m.view(0x5011u,1)[0]==b && m.view(base,1)[0]==b &&
            m.view(base+n-1u,1)[0]==c && m.view(0x4f3ce8u,1)[0]==b &&
            m.checkpoint()==original,"Observer missed a partial-page write");
    require(!m.try_read_view(0x5ffdu,5),"Mixed borrow crossed projections");
    auto cross=m.mutable_view(0x5ffdu,5);
    cross[0]=cross[4]=c;
    require(m.view(0x6001u,1)[0]==c && m.view(0x5ffdu,1)[0]==c &&
            m.try_read_view(0x5ffdu,5)->data()==cross.data(),"Projection extension");
    m.write(0x4f3ce7u,std::array{c,c,c,c,c});
    m.write(body-1u,std::array{c,c,c});
    m.write(0x5001u,std::array{c,c,c,c});
    m.mutable_view(body+16u,1)[0]=c;
    require(m.checkpoint()==original,"Display wrote into the endpoint");
    const auto stats=f.finish();
    require(stats.output_bytes==8u && stats.private_bytes==29u,"Wrong output or field counts");
    require(m.view(0x4f3ce4u,1)[0]==a && m.view(0x4f3ce9u,1)[0]==a && m.view(0x4f3ceau,1)[0]==c &&
            m.view(0x5001u,1)[0]==c && m.view(0x5002u,1)[0]==a && m.view(0x5004u,1)[0]==c &&
            m.view(0x5011u,1)[0]==a && m.view(base,1)[0]==a && m.view(base+n-1u,1)[0]==a &&
            m.view(0x5ffdu,1)[0]==c && m.view(0x6001u,1)[0]==c && m.view(body-1u,1)[0]==c &&
            m.view(body,1)[0]==a && m.view(body+16u,1)[0]==c,"Display retirement changed fields");
    require(m.native_address(body,16)==native && m.view(body,16).data()==bytes,"Stale original address");
    rejects([&]{(void)m.source_address(shown,16);});
    rejects([&]{f.claim(body,1);});
    const auto expected=m.checkpoint();
    try {
        Fields next(m);next.claim(body,16);
        require(m.view(body,1)[0]==a,"Reused storage retained a stale pose");
        m.write(body,values);
        throw 3;
    }catch(int){}
    require(m.checkpoint()==expected,"Exception left a live projection");
    {
        SourceRuntimeWriteSerial every(m);
        require(!Fields::supported(m),"Every-store observer admitted");
    }
    source_runtime_register_write_observer(m,&owner,[](auto,auto){});
    require(!Fields::supported(m),"Unknown observer admitted");
    source_runtime_unregister_write_observer(m,&owner);
    source_runtime_register_write_guard(m,&owner,[](auto,auto){});
    require(!Fields::supported(m),"Unknown guard admitted");
    source_runtime_unregister_write_guard(m,&owner);
    m.release(base);
}
}
int main() try {
    physical_render_storage();
    completed_body_pose_fields();
    fields(false);fields(true);merge_regions();retained_fields();pinned_fields();reserved_nodes();retirement_masks();
    std::cout<<"Render field ownership, edge, rebind and retirement checks passed\n";
    return 0;
} catch(const std::exception& error) {
    std::cerr<<error.what()<<'\n';return 1;
}
