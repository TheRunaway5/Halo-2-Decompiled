#include "halo2/source_runtime_memory.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include "halo2/detail/source_runtime_word_watch.hpp"
#include "halo2/detail/source_runtime_dirty_pages.hpp"
#include "halo2/detail/source_runtime_excluded_writes.hpp"
#include "halo2/detail/source_runtime_physical_guard.hpp"
#include <algorithm>
#include <atomic>
#include <barrier>
#include <chrono>
#include <cstdlib>
#include <ctime>
#include <future>
#include <iostream>
#include <string_view>
#include <thread>
#include <vector>

using namespace halo2;
namespace {
void need(bool value,const char *message){if(!value)throw std::runtime_error(message);}
using Clock=std::chrono::steady_clock;
void call_boundary_lease() {
    using Serial=SourceRuntimeWriteSerial;
    SourceRuntimeMemory bank,other;
    const std::array initial{std::byte{0}};
    bank.mount(0x1000,initial,SourceRuntimeMemory::Access::ReadWrite,"observed position");
    Serial serial(bank,Serial::Visibility::CallBoundary),foreign(other,Serial::Visibility::CallBoundary);
    unsigned journal{},external{};
    const std::array<const void*,1> allowed{&journal};
    const std::array scratch{SourceRuntimeNativeWriteRange{0x60000000u,0x100000u}};
    const auto lease=[&](const Serial& owner) {
        return SourceRuntimeNativeWriteLease::for_call_boundary(bank,scratch,owner,allowed);
    };
    const auto *ref=std::getenv("HALO2_REFERENCE_WRITE_DISPATCH");
    source_runtime_register_write_observer(bank,&journal,[&](auto,auto){++journal;});
    {
        const auto active=lease(serial);
        need(bool(active)==!(ref && *ref),"call-boundary dispatch mode changed");
        bank.write(0x1000,initial);
        need(journal==1 && serial.load()==1,"lease suppressed an observed ordinary write");
    }
    need(!lease(foreign),"admitted call-boundary serial of another bank");
    {
        Serial every(bank,Serial::Visibility::EveryStore);
        need(!lease(serial),"consolidated scratch stores with per-store visibility");
    }
    source_runtime_register_write_observer(bank,&external,[&](auto,auto){++external;});
    need(!lease(serial),"admitted unknown scratch observer");
    source_runtime_unregister_write_observer(bank,&external);
    source_runtime_register_write_guard(bank,&external,[&](auto,auto){++external;},0x600fffffu);
    need(!lease(serial),"admitted a guard affecting the last scratch byte");
    source_runtime_unregister_write_guard(bank,&external);
    source_runtime_unregister_write_observer(bank,&journal);
    need(!external && journal==1 && serial.load()==1,"lease preflight invoked callbacks or changed the serial");
}
void guarded_render_inputs() {
    using Lease=SourceRuntimeNativeWriteLease;
    using Serial=SourceRuntimeWriteSerial;
    SourceRuntimeMemory bank;
    constexpr auto base=0x80001000u;
    const std::vector<std::byte> initial(0x3000);
    bank.mount(base,initial,SourceRuntimeMemory::Access::ReadWrite,"WORLD, output and resident records");
    const std::array pages{SourceRuntimeNativeWriteRange{base+16,48},
        SourceRuntimeNativeWriteRange{base+0x1000,512},SourceRuntimeNativeWriteRange{base+0x2000,64}};
    Serial serial(bank,Serial::Visibility::CallBoundary);
    const auto *ref=std::getenv("HALO2_REFERENCE_WRITE_DISPATCH");
    const auto checked=[&]{return Lease::for_guarded_stores(bank,pages,serial);};
    const auto state=std::make_shared<detail::PhysicalProtection>();
    source_runtime_register_write_guard(bank,state.get(),detail::PhysicalWriteGuard{state,false},0x80000000ull);
    need(!Lease(bank,pages) && !Lease::for_call_boundary(bank,pages,serial),
         "observed render path admitted a raw-access lease");
    for(const auto& range:pages) {
        state->mark(range.address,true);
        need(!checked(),"render path accepted a protected range");
        state->mark(range.address,false);
    }
    {
        const auto admitted=checked();
        need(bool(admitted)==!(ref && *ref),"render range admission disagrees with dispatch mode");
        (void)bank.mutable_view(pages[0].address,48);
        state->mark(pages[1].address,true);
        bool denied=false;
        try{(void)bank.mutable_view(pages[1].address,4);}
        catch(const std::runtime_error&){denied=true;}
        need(denied && serial.load()==1,"render lease bypassed a changed page guard");
        state->mark(pages[1].address,false);
        (void)bank.mutable_view(pages[0].address,48);
    }
    source_runtime_unregister_write_guard(bank,state.get());
    source_runtime_register_write_guard(bank,state.get(),detail::PhysicalWriteGuard{state,true},0x80000000ull);
    need(!checked(),"admitted a physical guard covering arbitrary addresses");
    source_runtime_unregister_write_guard(bank,state.get());
    source_runtime_register_write_guard(bank,state.get(),[](auto,auto){},0x80000000ull);
    need(!checked(),"admitted an unknown upper-half guard");
    source_runtime_unregister_write_guard(bank,state.get());
    unsigned observer{};
    source_runtime_register_write_observer(bank,&observer,[&](auto,auto){++observer;});
    need(!checked(),"temporary render mutations elided with an observer");
    source_runtime_unregister_write_observer(bank,&observer);
    {
        Serial every(bank,Serial::Visibility::EveryStore);
        need(!checked(),"temporary render mutations elided with a per-store counter");
    }
    need(!observer && serial.load()==2 && std::ranges::equal(bank.view(base,initial.size()),initial),
         "guarded render reads changed WORLD bytes, callbacks or serial");
}
void policy_changes(std::size_t owner_bytes) {
    SourceRuntimeMemory bank,other;
    const std::array initial{std::byte{0},std::byte{0},std::byte{0},std::byte{0}};
    const std::vector<std::byte> backing(owner_bytes);
    for(auto *memory:{&bank,&other})memory->mount(0x1000,backing,SourceRuntimeMemory::Access::ReadWrite,"dispatch owner");
    std::array<int,4> owners{};std::vector<unsigned> actual,expected;
    bool deny_guard{},deny_observer{};
    const auto guard=[&](unsigned i){return [&,i](auto p,auto n){
        need(p==0x1000 && n==4,"dispatch changed complete write extent");actual.push_back(i);
        if(deny_guard && i==1)throw std::runtime_error("guard denied");
    };};
    const auto observer=[&](unsigned i){return [&,i](auto,auto){
        actual.push_back(i);if(deny_observer && i==3)throw std::runtime_error("observer denied");
    };};
    // Pointer order is the original registry order, independent of insertion.
    const bool ascending=std::less<const void *>{}(&owners[0],&owners[1]);
    need(ascending,"test owner array is not in pointer order");
    source_runtime_register_write_guard(bank,&owners[1],guard(1));
    source_runtime_register_write_guard(bank,&owners[0],guard(0));
    source_runtime_register_write_observer(bank,&owners[3],observer(3));
    source_runtime_register_write_observer(bank,&owners[2],observer(2));
    source_runtime_register_write_observer(other,&owners[2],observer(9));
    const std::array value{std::byte{1},std::byte{2},std::byte{3},std::byte{4}};
    SourceRuntimeWriteSerial serial(bank,SourceRuntimeWriteSerial::Visibility::CallBoundary);
    for(unsigned iteration=0;iteration<400;++iteration) {
        actual.clear();bank.write(0x1000,value);
        need(actual==std::vector<unsigned>{0,1,2,3},"dispatch lost guard/observer ordering");
        actual.clear();other.write(0x1000,value);need(actual==std::vector<unsigned>{9},"dispatch reused another bank's policies");
        actual.clear();const auto writes=serial.load();bank.validate_mutable_view(0x1000,4);
        need(actual==std::vector<unsigned>{0,1},"validation-only admission notified write observers");
        need(serial.load()==writes,"validation-only admission advanced the write serial");
        actual.clear();deny_guard=true;
        try{bank.validate_mutable_view(0x1000,4);need(false,"preflight accepted forbidden write");}
        catch(const std::runtime_error &e){need(std::string(e.what())=="guard denied","wrong preflight exception");}
        need(actual==std::vector<unsigned>{0,1} && serial.load()==writes && std::ranges::equal(bank.view(0x1000,4),value),
            "preflight rejection changed bytes, count or ordering");
        actual.clear();
        try{bank.write(0x1000,initial);need(false,"guard accepted forbidden write");}catch(const std::runtime_error &e){need(std::string(e.what())=="guard denied","wrong guard exception");}
        deny_guard=false;
        need(actual==std::vector<unsigned>{0,1} && std::ranges::equal(bank.view(0x1000,4),value),"guard rejection changed bytes or delivered observers");
        actual.clear();deny_observer=true;
        try{bank.write(0x1000,initial);need(false,"observer accepted forbidden write");}catch(const std::runtime_error &e){need(std::string(e.what())=="observer denied","wrong observer exception");}
        deny_observer=false;
        need(actual==std::vector<unsigned>{0,1,2,3} && std::ranges::equal(bank.view(0x1000,4),value),"observer rejection changed bytes or ordering");
        source_runtime_unregister_write_observer(bank,&owners[2]);
        actual.clear();bank.write(0x1000,initial);need(actual==std::vector<unsigned>{0,1,3},"removed observer survived cached dispatch");
        source_runtime_register_write_observer(bank,&owners[2],observer(2));
    }
    for(unsigned i=0;i<2;++i)source_runtime_unregister_write_guard(bank,&owners[i]);
    for(unsigned i=2;i<4;++i)source_runtime_unregister_write_observer(bank,&owners[i]);
    source_runtime_unregister_write_observer(other,&owners[2]);
    actual.clear();bank.write(0x1000,initial);other.write(0x1000,initial);
    need(actual.empty(),"retired bank retained cached callbacks");
}
void partial_words() {
    SourceRuntimeMemory bank;
    constexpr auto rw=SourceRuntimeMemory::Access::ReadWrite,ro=SourceRuntimeMemory::Access::ReadOnly;
    const std::array<std::byte,7> zero{};
    for(unsigned i=0;i<9;++i)bank.mount(0x2201+i*7,zero,i==2?ro:rw,"independent camera field");
    bank.mount(0x3ffe,zero,rw,"camera field spanning pages");
    SourceRuntimeWriteSerial serial(bank);
    constexpr std::array bytes{std::byte{7},std::byte{8},std::byte{9},std::byte{10}};
    unsigned accepted{};
    const auto put=[&](std::uint32_t address,unsigned n) {
        const auto before=serial.load();
        const auto input=std::span(bytes).first(n);
        if(bank.try_callback_free_write(address,input))++accepted;
        else bank.write(address,input);
        need(serial.load()==before+1 && std::ranges::equal(bank.view(address,n),input),
             "partial store lost its value or counted twice");
    };
    bank.write(0x2201,bytes);
    put(0x2204,4);
    put(0x220e,1);
    put(0x2218,2);
    put(0x3fff,4);
    if(std::getenv("HALO2_TEST_REQUIRE_PARTIAL_WORDS"))
        need(accepted==4,"partial scalar fast path did not run");
    const auto before=serial.load();
    for(auto p:{0x2200u,0x2205u,0x220du,0x220fu,0x4002u}) {
        need(!bank.try_callback_free_write(p,bytes),"partial store escaped a single writable owner");
        need(serial.load()==before,"refused partial store advanced its serial");
    }
    unsigned observers{};
    source_runtime_register_write_observer(bank,&observers,[&](auto,auto){++observers;});
    bank.write(0x2208,bytes);
    const auto watched=serial.load();
    need(!bank.try_callback_free_write(0x2204,bytes) && observers==1 && serial.load()==watched,
         "partial store bypassed or invoked a registered observer");
    source_runtime_unregister_write_observer(bank,&observers);
    bank.release(0x2201);
    bank.mount(0x2201,zero,ro,"replacement read-only field");
    bank.write(0x2208,bytes);
    need(!bank.try_callback_free_write(0x2201,bytes) && std::ranges::equal(bank.view(0x2201,7),zero),
         "partial store retained an old writable allocation");
}
void overlapping_scalar_policy() {
    // Exercise the same word with both partial and full page owners. A
    // change of observer identity can invalidate a previously silent store.
    using Bytes=std::array<std::byte,8>;
    for (auto bytes:{8u,4096u}) {
        SourceRuntimeMemory bank;
        bank.mount(0x4000,std::vector<std::byte>(bytes),SourceRuntimeMemory::Access::ReadWrite,"overlap");
        SourceRuntimeWriteSerial serial(bank);
        Bytes expected{std::byte{1},std::byte{2},std::byte{3},std::byte{4},
                       std::byte{5},std::byte{6},std::byte{7},std::byte{8}};
        unsigned calls{},guards{};
        source_runtime_register_write_guard(bank,&guards,[&](auto address,auto width) {
            if(std::uint64_t(address)+width>0x4006)++guards;
        },0x4006);
        bank.write(0x4000,expected);
        std::uint32_t anchor=0;
        detail::SourceRuntimeWordWatch watch{[&](auto p,auto n){
            if(anchor<p+n && p<anchor+4)++calls;
        }};
        source_runtime_register_write_observer(bank,&watch,std::ref(watch));
        const auto slide=[&](unsigned from,unsigned to) {
            const auto old=expected;
            std::copy_n(old.begin()+from,4,expected.begin()+to);
            const auto count=serial.load();
            bank.write(0x4000+to,bank.view(0x4000+from,4));
            need(serial.load()==count+1 && std::ranges::equal(bank.view(0x4000,8),expected),
                 "Overlapping scalar store changed bytes or serial");
        };
        slide(0,1);slide(1,2);slide(2,3);
        need(!calls && guards==2,"Scalar store crossed an inert guard bound");
        anchor=0x4002;
        watch.reset(std::span(&anchor,1));
        slide(2,0);
        need(calls==1,"Warm word store used a stale watch mask");
        anchor=0;
        watch.reset();
        source_runtime_register_write_observer(bank,&calls,[&](auto,auto){++calls;});
        slide(0,1);
        need(calls==2,"New observer was hidden by cached word policy");
        // The first write refreshed the epoch. This one exercises the same
        // warmed dispatch with an opaque observer still registered.
        slide(1,0);
        need(calls==3,"Warm word store bypassed an opaque observer");
        source_runtime_unregister_write_observer(bank,&calls);
        slide(0,1);slide(1,0);
        need(calls==3,"Retired observer was retained by cached word policy");
        source_runtime_unregister_write_observer(bank,&watch);
        source_runtime_unregister_write_guard(bank,&guards);
    }
}
void dirty_group_handoffs() {
    // Hints may arrive from two executors. The owner drains only after
    // the full write handoff, and a failed callback can be retried.
    SourceRuntimeMemory bank;
    bank.mount(0x40000,std::vector<std::byte>(4096),SourceRuntimeMemory::Access::ReadWrite,"dirty tracking");
    for(unsigned binding=0;binding<2;++binding) {
        detail::SourceRuntimeDirtyPages dirty(bank);
        auto drain=[&] {
            std::vector<std::uint32_t> pages;
            dirty.drain([&](auto page){pages.push_back(page);});
            return pages;
        };
        need(drain().empty(),"A rebound page observer inherited earlier marks");
        dirty.mark(0xfffffffcu,64);
        dirty.mark(0x3ffffu,4098);
        dirty.mark(0x1000000u,1);
        dirty.mark(0x80000u,1);
        std::vector<std::uint32_t> prefix;
        try {
            dirty.drain([&](auto p) {
                prefix.push_back(p);
                if(p==0x41000u)throw p;
            });
        } catch(std::uint32_t) {}
        need(prefix==std::vector<std::uint32_t>{0x3f000,0x40000,0x41000},"Dirty callback fault order changed");
        dirty.mark(0x43000u,4);
        need(drain()==std::vector<std::uint32_t>{0x40000,0x41000,0x43000,0x80000,0x1000000,0xfffff000},
             "A failed dirty group lost its prefix, later pages or new hints");
        std::barrier step(3);
        const auto mark=[&](unsigned lane) {
            for(unsigned pass=0;pass<64;++pass) {
                step.arrive_and_wait();
                for(unsigned i=lane;i<128;i+=2) {
                    const auto p=(i<<12)+(pass<<24);
                    dirty.mark(p,4);
                    dirty.mark(p,4);
                    dirty.mark(((i+1u)<<16)|0x80000000u,4);
                }
                step.arrive_and_wait();
            }
        };
        std::thread a(mark,0),b(mark,1);
        bool valid=true;
        for(unsigned pass=0;pass<64;++pass) {
            step.arrive_and_wait();
            step.arrive_and_wait();
            const auto pages=drain();
            valid&=pages.size()==256;
            if(pages.size()==256)for(unsigned i=0;i<128;++i) {
                valid&=pages[i]==(i<<12)+(pass<<24);
                valid&=pages[128+i]==(((i+1u)<<16)|0x80000000u);
            }
        }
        a.join();b.join();
        need(valid && drain().empty(),"Concurrent page groups lost hints or retained retired ones");
        bank.write(0x40000,std::array{std::byte{1}});
    }
}
void dirty_pages() {
    using Journal=detail::SourceRuntimeExcludedWrites;
    SourceRuntimeMemory bank;
    bank.mount(0x1000,std::vector<std::byte>(0x45000),SourceRuntimeMemory::Access::ReadWrite,"camera queues");
    bank.mount(0xfffffffc,std::array<std::byte,4>{},SourceRuntimeMemory::Access::ReadWrite,"last word");
    SourceRuntimeWriteSerial serial(bank,SourceRuntimeWriteSerial::Visibility::CallBoundary);
    detail::SourceRuntimeDirtyPages dirty(bank);
    const auto expect=[&](std::initializer_list<std::uint32_t> pages) {
        std::vector<std::uint32_t> touched;
        dirty.drain([&](auto p){touched.push_back(p);});
        need(std::ranges::equal(touched,pages),"write hints differ from admitted pages");
    };
    constexpr std::array value{std::byte{1},std::byte{3},std::byte{4},std::byte{6}};
    bank.validate_mutable_view(0x4000,2);
    expect({});
    // CommandPublication checks the complete low-address policy. A
    // lease without writes must leave a pristine page journal.
    const std::array policy{SourceRuntimeNativeWriteRange{0,0x80000000ull}};
    {
        const SourceRuntimeNativeWriteLease lease(bank,policy);
        if(std::getenv("HALO2_TEST_REQUIRE_PARTIAL_WORDS"))
            need(bool(lease),"Low-address permission check refused a page tracker");
    }
    expect({});
    {
        const auto lease=SourceRuntimeNativeWriteLease::for_call_boundary(bank,policy,serial);
        bank.write(0x4000,value);
    }
    expect({0x4000});
    // Direct windows can write without dispatch. All admitted extents
    // must remain visible to the publisher even before the first store.
    const std::array ranges{SourceRuntimeNativeWriteRange{0x8ff0,32},SourceRuntimeNativeWriteRange{0xb030,16}};
    bool admitted=false;
    {
        SourceRuntimeNativeWriteWindow window(bank,ranges,serial);
        if(window) {
            admitted=true;
            need(window.store(0x8ffe,value),"Cross-page direct window lost its backing");
        } else need(!std::getenv("HALO2_TEST_REQUIRE_PARTIAL_WORDS"),"Page tracker blocked a direct window");
    }
    if(admitted)expect({0x8000,0x9000,0xb000});
    const std::array invalid{ranges[0],SourceRuntimeNativeWriteRange{0xf0000,4}};
    {
        SourceRuntimeNativeWriteWindow refused(bank,invalid,serial);
        need(!refused,"Direct window escaped its checked mappings");
    }
    expect({});
    bank.write(0x1001,value);
    bank.write(0x1002,value);
    (void)bank.mutable_view(0x2fff,3);
    bank.write(0xfffffffc,value);
    expect({0x1000,0x2000,0x3000,0xfffff000});
    expect({});
    if(!bank.try_callback_free_write(0x4321,value))bank.write(0x4321,value);
    expect({0x4000});
    const auto count=serial.load();
    const std::array<std::uint32_t,2> words{4,5};
    const bool native=source_runtime_try_write_words(bank,0x3fffc,words,serial);
    if(!native) {
        need(!std::getenv("HALO2_TEST_REQUIRE_PARTIAL_WORDS"),"page tracking disabled word windows");
        bank.write(0x3fffc,value);
        bank.write(0x40000,value);
    }
    need(serial.load()==count+2,"page tracking changed native serial");
    expect({0x3f000,0x40000});
    // Simultaneous camera words and pose preimages must still observe
    // their own stores, including silent stack writes and the reverse pass.
    unsigned hits{};
    detail::SourceRuntimeWordWatch watch{[&](auto at,auto){if(at==0x5000)++hits;}};
    watch.reset(std::array{0x5000u});
    source_runtime_register_write_observer(bank,&watch,std::ref(watch));
    unsigned journals{};
    Journal journal(0x2000,0x3000,[&](auto,auto){++journals;});
    source_runtime_register_write_observer(bank,&journal,journal);
    bank.write(0x5000,value);
    if(!bank.try_callback_free_write(0x2001,value))bank.write(0x2001,value);
    const std::array fields{Journal::Field{0x6210,value},Journal::Field{0x7220,value}};
    Journal::publish(bank,fields);
    need(hits==1 && journals==3,"page tracking hid an ordered observer");
    expect({0x2000,0x5000,0x6000,0x7000});
    source_runtime_unregister_write_observer(bank,&journal);
    const std::array stores{Journal::Store{0x6200,0,4},Journal::Store{0x8100,0,4}};
    Journal::restore(bank,stores,value);
    expect({0x6000,0x8000});
    source_runtime_unregister_write_observer(bank,&watch);
    int guard{};
    source_runtime_register_write_guard(bank,&guard,[](auto,auto){throw std::runtime_error("denied");});
    bool refused{};
    try {bank.write(0x6000,value);} catch(const std::runtime_error&) {refused=true;}
    need(refused,"page tracking bypassed a write guard");
    expect({});
    source_runtime_unregister_write_guard(bank,&guard);
    std::thread other([&]{for(unsigned i=0;i<96;++i)bank.write(0xa000,value);});
    for(unsigned i=0;i<96;++i)bank.write(0xb000,value);
    other.join();
    expect({0xa000,0xb000});
}
void watched_words() {
    SourceRuntimeMemory bank;
    bank.mount(0x1000,std::vector<std::byte>(0x43000),SourceRuntimeMemory::Access::ReadWrite,"camera words");
    SourceRuntimeWriteSerial serial(bank);
    std::array words{0x1004u,0x2ffeu,0x4000u,0x5ffcu};
    unsigned hits{},calls{},other{};
    detail::SourceRuntimeWordWatch watch{[&](auto p,auto n){
        ++calls;
        if(std::ranges::any_of(words,[&](auto at){return at<p+n && p<at+4;}))++hits;
    }};
    watch.reset(words);
    source_runtime_register_write_observer(bank,&watch,std::ref(watch));
    const std::array value{std::byte{1},std::byte{2},std::byte{3},std::byte{4}};
    const auto put=[&](std::uint32_t p,bool hit){
        const auto before=serial.load();
        const auto count=hits;
        if(bank.try_callback_free_write(p,value))need(!hit,"fast write crossed a watched word");
        else bank.write(p,value);
        need(hits==count+hit && serial.load()==before+1 && std::ranges::equal(bank.view(p,4),value),
            "word watch changed write, observer or serial");
    };
    put(0x1001,true);
    put(0x1008,false);
    put(0x2ffb,true);
    put(0x2fff,true);
    put(0x3001,true);
    put(0x3ffe,true);
    put(0x5fff,true);
    put(0x41004,false); // Same mask bit as 0x1004.
    const auto before=calls;
    put(0x6000,false);
    if(const auto *mode=std::getenv("HALO2_REFERENCE_WRITE_DISPATCH");!mode || !*mode)
        need(before==calls,"unrelated page reached word watch");
    words.back()=0x6000;
    watch.reset(words);
    put(0x6000,true);
    put(0x5ffc,false);
    for(unsigned n:{8u,12u,16u,24u,36u,48u,52u,64u,65u}) {
        std::vector<std::byte> block(n,std::byte(n));
        need(!bank.try_callback_free_write(0x7000,block),"scalar write accepted a block");
        // An unrelated page, a range ending inside a watched word on
        // the next page, then a range beginning at that word.
        for(auto p:{0x7000u,0x6002u-n,0x6000u}) {
            const auto previous=serial.load();
            const auto seen=hits;
            bank.write(p,block);
            need(serial.load()==previous+1 && hits==seen+(p!=0x7000u) &&
                 std::ranges::equal(bank.view(p,n),block),"block store changed watch or serial");
        }
    }
    source_runtime_register_write_observer(bank,&other,[&](auto,auto){++other;});
    put(0x7000,false);
    need(other==1,"word filter skipped an independent observer");
    source_runtime_unregister_write_observer(bank,&other);
    watch.reset();
    words.fill(0);
    put(0x6000,false);
    source_runtime_unregister_write_observer(bank,&watch);
    source_runtime_register_write_observer(bank,&watch,[&](auto,auto){++other;});
    put(0x7000,false);
    need(other==2,"word filter survived replacement at the same owner address");
    source_runtime_unregister_write_observer(bank,&watch);
}
void excluded_stack() {
    SourceRuntimeMemory bank;
    bank.mount(0x1000,std::vector<std::byte>(0x3000),SourceRuntimeMemory::Access::ReadWrite,"stack and object inputs");
    SourceRuntimeWriteSerial serial(bank);
    unsigned records{},all{},guards{};
    bool reject{};
    detail::SourceRuntimeExcludedWrites journal(0x1800,0x3800,[&](auto at,auto n) {
        ++records;
        if(reject)throw std::runtime_error("full journal");
        need(at<0x1800u || at+n>0x3800u,"stack was journaled");
    });
    source_runtime_register_write_observer(bank,&journal,journal);
    const auto store=[&](std::uint32_t at,unsigned n,bool visible,bool second=false) {
        const auto before=serial.load(),seen=std::uint64_t(records),full=std::uint64_t(all);
        const std::vector<std::byte> bytes(n,std::byte(before+1));
        if(bank.try_callback_free_write(at,bytes))need(!visible && !second,"store hid a journal or second observer");
        else bank.write(at,bytes);
        need(records==seen+visible && all==full+second && serial.load()==before+1 &&
             std::ranges::equal(bytes,bank.view(at,n)),"stack exclusion changed observer or serial");
    };
    for(unsigned n:{1u,2u,4u,8u,16u,52u,64u,65u}) {
        store(0x1800,n,false);store(0x3800-n,n,false);
        store(0x17ff,n,true);store(0x3801-n,n,true);
        store(0x3800,n,true);store(0x1fff,n,false);
    }
    source_runtime_register_write_observer(bank,&all,[&](auto,auto){++all;});
    store(0x2000,4,false,true);store(0x17ff,16,true,true);
    source_runtime_unregister_write_observer(bank,&all);
    source_runtime_register_write_guard(bank,&guards,[&](auto,auto){++guards;});
    store(0x2000,4,false);need(guards==1,"exclusion hid a write guard");
    source_runtime_unregister_write_guard(bank,&guards);
    store(0x2000,4,false);
    reject=true;
    const auto prior=bank.view(0x1000,1)[0];
    const std::array data{std::byte{123}};
    bool failed=false;
    try{bank.write(0x1000,data);}catch(const std::runtime_error&){failed=true;}
    need(failed && bank.view(0x1000,1)[0]==prior,"journal rejection wrote object data");
    source_runtime_unregister_write_observer(bank,&journal);
    source_runtime_register_write_observer(bank,&journal,[&](auto,auto){++all;});
    store(0x2000,4,false,true);
    source_runtime_unregister_write_observer(bank,&journal);
}
void restore_preimages() {
    using Journal=detail::SourceRuntimeExcludedWrites;
    using Access=SourceRuntimeMemory::Access;
    SourceRuntimeMemory bank;
    bank.mount(0x1000,std::vector<std::byte>(0x2000),Access::ReadWrite,"restore pages");
    bank.mount(0x5010,std::vector<std::byte>(64),Access::ReadWrite,"edge");
    bank.mount(0x6000,std::vector<std::byte>(4096),Access::ReadOnly,"protected");
    std::vector<Journal::Store> rows;
    std::vector<std::byte> data;
    for(unsigned n=0;n<111;++n) {
        const auto at=n==46 ? 0x5010u : n==73 ? 0x1fffu : 0x1200u+n%3;
        const auto width=n%5==0 ? 52u : 4u;
        rows.push_back({at,data.size(),width});
        data.insert(data.end(),width,std::byte(n+1));
    }
    SourceRuntimeMemory reference;
    reference.restore(bank.checkpoint());
    for(auto it=rows.rbegin();it!=rows.rend();++it)
        reference.write(it->address,std::span<const std::byte>(data).subspan(it->offset,it->size));
    SourceRuntimeWriteSerial serial(bank);
    bank.write(0x1000,std::array{std::byte{}});
    Journal::restore(bank,rows,data);
    need(bank.checkpoint()==reference.checkpoint() && serial.load()==1+rows.size(),
         "restoration changed overlap order, partial pages or serial");
    std::vector<std::uint32_t> seen;
    source_runtime_register_write_observer(bank,&seen,[&](auto at,auto){seen.push_back(at);});
    Journal::restore(bank,rows,data);
    source_runtime_unregister_write_observer(bank,&seen);
    need(seen.size()==rows.size(),"restore bypassed a new write observer");
    for(std::size_t i=0;i<rows.size();++i)
        need(seen[i]==rows[rows.size()-1-i].address,"preimage callback order changed");
    bank.write(0x1000,std::array{std::byte{}});
    const auto before=serial.load();
    rows[40].address=0x6000;
    bool refused=false;
    try{Journal::restore(bank,rows,data);}catch(const std::exception&){refused=true;}
    need(refused && serial.load()-before==rows.size()-41 &&
         bank.view(0x6000,1)[0]==std::byte{},"restore repeated or lost a store at a rejected page");
    rows[40].address=0x1210;
    rows[40].offset=data.size();
    refused=false;
    try{Journal::restore(bank,rows,data);}catch(const std::out_of_range&){refused=true;}
    need(refused,"invalid restore extent was admitted");
    bank.write(0x1000,std::array{std::byte{4}});
    need(bank.view(0x1000,1)[0]==std::byte{4},"restore fault retained a write-policy borrow");
}
void journal_range_lookup() {
    using Journal=detail::SourceRuntimeExcludedWrites;
    std::array ranges{Journal::Range{0x10,0x20},Journal::Range{0x30,0x32},
        Journal::Range{0x32,0x38},Journal::Range{0xfffffff8u,0x100000000ull}};
    std::vector<Journal::Store> rows;
    std::vector<std::byte> bytes;
    std::size_t used{};
    Journal journal(0,0,[](auto,auto){});
    auto check=[&](std::span<const Journal::Range> owners,std::size_t &hint) {
        journal.capture_into({owners,rows,bytes,used,64});
        for(auto at:{0u,9u,0x10u,0x1fu,0x20u,0x25u,0x2fu,0x30u,0x31u,0x32u,
                     0x37u,0x38u,0x39u,0xffffffb8u,0xfffffff7u,0xfffffff8u,0xffffffffu}) {
            for(auto n:{0u,1u,2u,4u,8u,12u,52u,64u,65u}) {
                if(std::uint64_t(at)+n>0x100000000ull)continue;
                const bool fits=n && used<=64 && n<=64-used && rows.size()<rows.capacity()
                    && n<=bytes.capacity()-bytes.size();
                const bool allowed=fits && std::none_of(owners.begin(),owners.end(),[&](const auto &r){
                    return at<r.end && std::uint64_t(at)+n>r.first;
                });
                need(journal.can_capture(at,n,&hint)==allowed && journal.can_capture(at,n)==allowed,
                     "Presentation range hint missed a boundary or quota");
            }
        }
    };
    std::size_t hint=~std::size_t{};
    check(ranges,hint);
    rows.reserve(2);bytes.reserve(128);
    check(ranges,hint);
    for(std::size_t i=0;i<=ranges.size()+1;++i) {
        hint=i;
        check(ranges,hint);
        check(std::span(ranges).first(1),hint);
        check({},hint);
    }
    journal.capture_into({ranges,rows,bytes,used,64});
    need(journal.can_capture(0x20,16,&hint) && hint==1,"Missing middle range");
    ranges[0].end=0x21;
    need(!journal.can_capture(0x20,16,&hint),"Range hint ignored a changed lower boundary");
    ranges[0].end=0x20;
    hint=1;
    ranges[1].first=0x2f;
    need(!journal.can_capture(0x20,16,&hint),"Range hint ignored a changed upper boundary");
    used=63;check(ranges,hint);
    used=0;rows.resize(rows.capacity());check(ranges,hint);
    rows.clear();bytes.resize(bytes.capacity());check(ranges,hint);
}
void journal_preimages() {
    using Journal=detail::SourceRuntimeExcludedWrites;
    SourceRuntimeMemory bank;
    bank.mount(0x1000,std::vector<std::byte>(0x3000),SourceRuntimeMemory::Access::ReadWrite,"presentation");
    bank.mount(0x4700,std::vector<std::byte>(98),SourceRuntimeMemory::Access::ReadWrite,"short object");
    SourceRuntimeWriteSerial serial(bank);
    const std::array ranges{Journal::Range{0x1100,0x1108},Journal::Range{0x1204,0x1250}};
    std::vector<Journal::Store> records;
    std::vector<std::byte> data;
    records.reserve(32);data.reserve(1024);
    std::size_t used{},persistent{},callbacks{},other{};
    bool reject{};
    Journal journal(0x2000,0x3000,[&](auto at,auto n) {
        ++callbacks;
        if(reject)throw std::runtime_error("rejected preimage");
        for(auto region:ranges)if(at<region.end && at+n>region.first) {++persistent;return;}
        records.push_back({at,data.size(),n});
        auto old=bank.view(at,n);
        data.insert(data.end(),old.begin(),old.end());used+=n;
    });
    journal.capture_into({ranges,records,data,used,512});
    source_runtime_register_write_observer(bank,&journal,journal);
    const auto store=[&](std::uint32_t at,unsigned n,bool record=true) {
        const auto original=bank.view(at,n);
        const std::vector<std::byte> expected(original.begin(),original.end());
        const auto count=records.size(),offset=used;
        const auto before=serial.load();
        const std::vector<std::byte> value(n,std::byte(before+1));
        if(at<0x2000 || at+n>0x3000)
            need(!bank.try_callback_free_write(at,value),"visible preimage used callback-free interface");
        bank.write(at,value);
        need(serial.load()==before+1 && std::ranges::equal(bank.view(at,n),value),"journal write lost its serial or bytes");
        need(records.size()==count+record && data.size()==used && used==offset+(record?n:0),"journal size mismatch");
        if(record)need(records.back().address==at && records.back().size==n && records.back().offset==offset &&
            std::ranges::equal(std::span(data).subspan(offset),expected),"journal recorded the wrong preimage");
    };
    store(0x2000,4,false);
    for(unsigned n:{1u,2u,4u,16u,52u,64u,65u})store(0x1000,n);
    store(0x10f0,16);store(0x10ff,2,false);store(0x1100,4,false);store(0x1108,16);
    store(0x1200,4);store(0x1201,4,false);store(0x124f,2,false);store(0x1250,4);
    need(persistent==4,"resource intersection skipped the registered handler");
    store(0x4700,52);store(0x4700,52);
    store(0x1ffc,8);store(0x2ff8,16);
    source_runtime_register_write_observer(bank,&other,[&](auto,auto){++other;});
    const auto prior=callbacks;
    store(0x1000,4);store(0x1000,4);
    need(callbacks==prior+2 && other==2,"second observer lost normal ordering");
    source_runtime_unregister_write_observer(bank,&other);
    while(used<512)store(0x1040,16);
    reject=true;
    const auto old=bank.view(0x1000,1)[0];
    bool failed=false;
    try{bank.write(0x1000,std::array{std::byte{99}});}catch(const std::runtime_error&){failed=true;}
    need(failed && bank.view(0x1000,1)[0]==old,"journal quota bypassed observer refusal");
    source_runtime_unregister_write_observer(bank,&journal);
}
void paired_pose_observers(bool journal_first) {
    using Journal=detail::SourceRuntimeExcludedWrites;
    SourceRuntimeMemory bank;
    bank.mount(0x1000,std::vector<std::byte>(0x5000),SourceRuntimeMemory::Access::ReadWrite,"tracked poses");
    SourceRuntimeWriteSerial serial(bank);
    int owners[3]{};
    auto *first=&owners[journal_first?0:1],*second=&owners[journal_first?1:0];
    std::vector<Journal::Store> rows;
    std::vector<std::byte> data;
    rows.reserve(384);data.reserve(2048);
    std::size_t used{},watched{},persistent{};
    std::vector<unsigned> order;
    const std::array ranges{Journal::Range{0x3400,0x3410}};
    Journal journal(0x1000,0x2000,[&](auto address,auto size) {
        if(address==0x3008)order.push_back(1);
        if(address<0x3410 && address+size>0x3400){++persistent;return;}
        const auto before=bank.view(address,size);
        rows.push_back({address,data.size(),size});
        data.insert(data.end(),before.begin(),before.end());used+=size;
    });
    journal.capture_into({ranges,rows,data,used,2048});
    std::uint32_t anchor=0x3008;
    bool reject=false;
    detail::SourceRuntimeWordWatch watch{[&](auto address,auto size) {
        if(address<anchor+4 && address+size>anchor) {
            if(reject)throw std::runtime_error("rejected watched pose");
            ++watched;
            if(address==0x3008)order.push_back(2);
        }
    }};
    const auto move_anchor=[&](std::uint32_t value){anchor=value;watch.reset(std::span(&anchor,1));};
    move_anchor(anchor);
    source_runtime_register_write_observer(bank,first,journal);
    source_runtime_register_write_observer(bank,second,std::ref(watch));
    const std::array bytes{std::byte{1},std::byte{2},std::byte{3},std::byte{4}};
    const auto write=[&](auto address) {
        const auto before=serial.load();
        bank.write(address,bytes);
        need(serial.load()==before+1,"paired store lost its single serial increment");
    };
    write(0x1000);
    need(!bank.try_callback_free_write(0x4000,bytes),"callback-free write hid the journal");
    for(unsigned i=0;i<100;i+=4) {
        const auto before=serial.load();
        Journal::publish(bank,std::array{Journal::Field{0x4000+i,bytes},Journal::Field{0x4001+i,bytes},
            Journal::Field{0x4002+i,bytes},Journal::Field{0x4003+i,bytes}});
        need(serial.load()==before+4,"paired fields lost a serial increment");
    }
    need(rows.size()==100 && used==400 && !watched,"paired store missed overlapping preimages");
    const auto before_watch=serial.load();
    Journal::publish(bank,std::array{Journal::Field{0x1000,bytes},Journal::Field{0x3008,bytes},
        Journal::Field{0x1004,bytes}});
    need(serial.load()==before_watch+3 && std::ranges::equal(bank.view(0x1004,4),bytes),
         "paired fields repeated their prefix or missed the unwatched suffix");
    need(order==(journal_first?std::vector<unsigned>{1,2}:std::vector<unsigned>{2,1}),
         "paired callbacks changed owner order");
    move_anchor(0x1008);
    need(!bank.try_callback_free_write(anchor,bytes),"excluded stack hid a watched address");
    write(anchor);
    write(0x33ff);
    need(watched==2 && rows.size()==101 && persistent==1,"stack watch or persistent intersection lost");
    move_anchor(0x2fff);
    write(0x2ffe);
    need(watched==3 && rows.size()==102,"page-crossing watch was skipped");
    move_anchor(0x100c);
    reject=true;
    bool stopped=false;
    const auto before_fault=serial.load();
    try{
        Journal::publish(bank,std::array{Journal::Field{0x1020,bytes},Journal::Field{anchor,bytes},
            Journal::Field{0x1024,bytes}});
    }catch(const std::runtime_error&){stopped=true;}
    reject=false;
    need(stopped && serial.load()==before_fault+2 && std::ranges::equal(bank.view(0x1020,4),bytes) &&
         bank.view(anchor,1)[0]==std::byte{} && bank.view(0x1024,1)[0]==std::byte{},
         "watched refusal changed the completed field prefix or ran a later store");
    unsigned other{};
    source_runtime_register_write_observer(bank,&owners[2],[&](auto,auto){++other;});
    write(0x1000);write(0x4040);
    need(other==2,"typed pair hid a third observer");
    source_runtime_unregister_write_observer(bank,&owners[2]);
    source_runtime_unregister_write_observer(bank,first);
    move_anchor(0x4030);
    const auto before=serial.load();
    Journal::restore(bank,rows,data);
    need(serial.load()==before+rows.size() && watched==10,"batched rollback crossed the receipt watch");
    for(auto value:bank.view(0x4000,104))need(value==std::byte{},"restore lost a preimage");
    source_runtime_unregister_write_observer(bank,second);

    // Two filters of the same kind cannot jointly describe a watch and journal.
    detail::SourceRuntimeWordWatch another{[&](auto p,auto){if(p==0x1000)++other;}};
    another.reset(std::array<std::uint32_t,1>{0x1000});
    source_runtime_register_write_observer(bank,first,std::ref(watch));
    source_runtime_register_write_observer(bank,second,std::ref(another));
    write(0x1000);write(anchor);write(0x1000);
    need(other==4 && watched==11,"same-type observers were treated as a pair");
    source_runtime_unregister_write_observer(bank,first);
    source_runtime_unregister_write_observer(bank,second);
}
void parallel_banks() {
    using Memory=SourceRuntimeMemory;
    using Serial=SourceRuntimeWriteSerial;
    Memory command,display;
    constexpr std::uint32_t own=0x1000,foreign=0x2000;
    constexpr unsigned repeats=32768;
    constexpr std::array first{std::byte{1},std::byte{2},std::byte{3},std::byte{4}};
    constexpr std::array second{std::byte{5},std::byte{6},std::byte{7},std::byte{8}};
    for(auto *bank:{&command,&display})
        bank->mount(own,std::vector<std::byte>(8192),Memory::Access::ReadWrite,"two executor pages");
    Serial serial(command);
    detail::SourceRuntimeDirtyPages dirt(command);
    command.write(own,first); // The second subscription starts after this store.
    std::barrier phase(2);
    std::atomic<unsigned> observed{};
    const auto publish=[&](Memory &memory,std::uint32_t at,auto value) {
        unsigned fast{};
        for(unsigned i=0;i<repeats;++i) {
            if(memory.try_callback_free_write(at,value))++fast;
            else memory.write(at,value);
        }
        return fast;
    };
    auto worker=std::async(std::launch::async,[&] {
        Serial local(display),follower(command);
        phase.arrive_and_wait();
        const auto independent=publish(display,own,second);
        phase.arrive_and_wait();
        // Same bank and serial, disjoint bytes. Writes on either executor
        // may take the warm path, only one may use a single-writer count.
        const auto shared=publish(command,foreign,second);
        phase.arrive_and_wait();
        phase.arrive_and_wait();
        const auto watched=publish(command,foreign,second);
        phase.arrive_and_wait();
        phase.arrive_and_wait();
        bool refused{};
        const bool escaped=command.try_callback_free_write(foreign,first);
        try{command.write(foreign,first);}catch(const std::runtime_error&){refused=true;}
        need(!escaped && refused,"worker used retired permissions");
        need(local.load()==repeats && follower.load()==5*repeats,"parallel subscriber base or count changed");
        need(!watched,"foreign callback-free store bypassed the shared observer");
        return std::pair{independent,shared};
    });
    phase.arrive_and_wait();
    const auto fast=publish(command,own,first);
    phase.arrive_and_wait();
    const auto contested=publish(command,own,first);
    phase.arrive_and_wait();
    source_runtime_register_write_observer(command,&observed,[&](auto,auto){++observed;});
    phase.arrive_and_wait();
    const auto watched=publish(command,own,first);
    phase.arrive_and_wait();
    source_runtime_unregister_write_observer(command,&observed);
    source_runtime_register_write_guard(command,&observed,[](auto,auto){throw std::runtime_error("protected page");});
    phase.arrive_and_wait();
    const auto [independent,shared]=worker.get();
    source_runtime_unregister_write_guard(command,&observed);
    need(bool(fast)==bool(independent) && bool(contested)==bool(shared),"independent fast dispatch unavailable on worker");
    need(serial.load()==5*repeats+1 && observed==2*repeats && !watched,
         "contested serial, observer count or refusal changed");
    need(std::ranges::equal(command.view(own,4),first) && std::ranges::equal(command.view(foreign,4),second) &&
         std::ranges::equal(display.view(own,4),second),"concurrent store or rejected guard changed bytes");
    std::vector<std::uint32_t> dirty;
    dirt.drain([&](auto page){dirty.push_back(page);});
    need(dirty==std::vector<std::uint32_t>{own,foreign},"concurrent dirty pages escaped publication");
}
void foreign_journal() {
    using Journal=detail::SourceRuntimeExcludedWrites;
    SourceRuntimeMemory bank;
    bank.mount(0x1000,std::vector<std::byte>(8192),SourceRuntimeMemory::Access::ReadWrite,"private journal");
    SourceRuntimeWriteSerial serial(bank);
    std::vector<Journal::Store> stores;stores.reserve(8);
    std::vector<std::byte> arena;arena.reserve(128);
    std::size_t used{},calls{};
    Journal journal(0x2000,0x3000,[&](auto,auto){++calls;throw std::runtime_error("foreign journal");});
    journal.capture_into({{},stores,arena,used,128});
    source_runtime_register_write_observer(bank,&journal,journal);
    const auto refused=std::async(std::launch::async,[&]{
        const std::array bytes{std::byte{9},std::byte{8},std::byte{7},std::byte{6}};
        bank.write(0x2000,bytes); // Install a warm dispatch on the foreign thread.
        try{bank.write(0x1000,bytes);}catch(const std::runtime_error&){return true;}
        return false;
    }).get();
    source_runtime_unregister_write_observer(bank,&journal);
    need(refused && calls==1 && stores.empty() && arena.empty() && !used &&
         bank.view(0x1000,1).front()==std::byte{} && serial.load()==2,
         "foreign warm dispatch captured or published another executor's preimage");
}
void replace_live_observers() {
    SourceRuntimeMemory bank;
    bank.mount(0x1000,std::vector<std::byte>(8192),SourceRuntimeMemory::Access::ReadWrite,"changing callback");
    SourceRuntimeWriteSerial serial(bank);
    std::array<std::atomic<unsigned>,2> seen{};
    std::array<std::uint64_t,2> stores{};
    const auto run=[&](std::stop_token stop,unsigned index) {
        const auto at=(index+1)*4096u;
        const std::array<std::byte,4> value{};
        while(!stop.stop_requested()) {
            if(!bank.try_callback_free_write(at,value))bank.write(at,value);
            if(!(++stores[index]%128u))std::this_thread::yield();
        }
    };
    {
        std::jthread a(run,0u),b(run,1u);
        // Reuse the exact same bank and owner while both executors keep
        // dispatching. Each callback must retire before its replacement.
        for(unsigned generation=1;generation<=16;++generation) {
            auto token=std::make_shared<const unsigned>(generation);
            std::weak_ptr<const unsigned> lifetime=token;
            source_runtime_register_write_observer(bank,&seen,[&,id=std::move(token)](auto at,auto){
                seen[at/4096u-1].store(*id);
            });
            const auto end=Clock::now()+std::chrono::seconds(2);
            while((seen[0]!=generation || seen[1]!=generation) && Clock::now()<end)
                std::this_thread::yield();
            source_runtime_unregister_write_observer(bank,&seen);
            need(lifetime.expired() && seen[0]==generation && seen[1]==generation,
                 "live dispatch kept a stale observer or missed its replacement");
        }
    }
    need(serial.load()==stores[0]+stores[1],"live policy replacement changed the serial");
}
void concurrent_retirement() {
    SourceRuntimeMemory bank;int owner;
    std::promise<void> entered,release,removing;auto released=release.get_future();
    std::atomic<unsigned> calls{};
    source_runtime_register_write_observer(bank,&owner,[&](auto,auto){++calls;entered.set_value();released.wait();});
    std::thread writer([&]{source_runtime_validate_write(bank,0x1000,4);});
    entered.get_future().wait();
    auto retired=std::async(std::launch::async,[&]{removing.set_value();source_runtime_unregister_write_observer(bank,&owner);});
    removing.get_future().wait();
    const auto blocked=retired.wait_for(std::chrono::milliseconds(20))==std::future_status::timeout;
    release.set_value();writer.join();retired.get();
    source_runtime_validate_write(bank,0x1000,4);
    need(blocked && calls==1,"policy retirement overtook active callback or cached a retired observer");
}
void recursive_and_large_banks() {
    SourceRuntimeMemory outer,inner;std::array<int,40> owners{};std::vector<unsigned> calls;
    source_runtime_register_write_guard(inner,&owners[0],[&](auto,auto){calls.push_back(1);});
    source_runtime_register_write_guard(outer,&owners[1],[&](auto,auto){calls.push_back(0);source_runtime_validate_write(inner,2,1);});
    source_runtime_register_write_observer(outer,&owners[2],[&](auto,auto){calls.push_back(2);});
    for(unsigned repeat=0;repeat<8;++repeat) {
        calls.clear();source_runtime_validate_write(outer,1,1);
        need(calls==std::vector<unsigned>{0,1,2},"recursive write replaced the active outer dispatch");
    }
    source_runtime_unregister_write_guard(inner,&owners[0]);
    source_runtime_unregister_write_guard(outer,&owners[1]);
    source_runtime_unregister_write_observer(outer,&owners[2]);
    for(unsigned i=0;i<owners.size();++i)
        source_runtime_register_write_observer(outer,&owners[i],[&,i](auto,auto){calls.push_back(i);});
    calls.clear();source_runtime_validate_write(outer,1,1);
    need(calls.size()==owners.size(),"dispatch truncated a large observer bank");
    for(unsigned i=0;i<owners.size();++i)need(calls[i]==i,"large observer bank changed pointer order");
    for(auto &owner:owners)source_runtime_unregister_write_observer(outer,&owner);
    calls.clear();source_runtime_validate_write(outer,1,1);need(calls.empty(),"empty dispatch retained large-bank callbacks");
}
void benchmark() {
    SourceRuntimeMemory bank;std::array<int,3> owners{};
    bank.mount(0x60000000,std::vector<std::byte>(65536),SourceRuntimeMemory::Access::ReadWrite,"real translated stack bank");
    std::atomic<std::uint64_t> first{},second{};
    source_runtime_register_write_guard(bank,&owners[0],[](auto p,auto n){if(std::uint64_t(p)+n>0x80000000ull)throw std::runtime_error("physical boundary");});
    source_runtime_register_write_observer(bank,&owners[1],[&](auto,auto){first.fetch_add(1,std::memory_order_relaxed);});
    source_runtime_register_write_observer(bank,&owners[2],[&](auto,auto){second.fetch_add(1,std::memory_order_relaxed);});
    constexpr unsigned iterations=2000000;const std::array value{std::byte{4},std::byte{3},std::byte{2},std::byte{1}};
    const auto start=Clock::now();
    const auto cpu_start=std::clock();
    for(unsigned i=0;i<iterations;++i)bank.write(0x60000000+(i&16383u)*4,value);
    const auto cpu_ns=double(std::clock()-cpu_start)*1.e9/(CLOCKS_PER_SEC*double(iterations));
    const auto ns=std::chrono::duration<double,std::nano>(Clock::now()-start).count()/iterations;
    need(first==iterations && second==iterations,"benchmark mutation auditing changed");
    for(unsigned i=0;i<16384;++i)need(std::ranges::equal(bank.view(0x60000000+i*4,4),value),"benchmark complete bytes changed");
    source_runtime_unregister_write_guard(bank,&owners[0]);
    for(unsigned i=1;i<3;++i)source_runtime_unregister_write_observer(bank,&owners[i]);
    std::cout<<"write_ns="<<ns<<" write_process_cpu_ns="<<cpu_ns<<" iterations="<<iterations<<" exact_audits="<<first<<','<<second<<'\n';
    std::array<std::byte,4> read{};
    const auto read_start=std::clock();
    for(unsigned i=0;i<iterations;++i)bank.read(0x60000000+(i&16383u)*4,read);
    const auto read_cpu_ns=double(std::clock()-read_start)*1.e9/(CLOCKS_PER_SEC*double(iterations));
    need(read==value,"benchmark small read changed complete scalar bytes");
    std::cout<<"read_process_cpu_ns="<<read_cpu_ns<<'\n';
}
}
int main(int argc,char **argv)try {
    policy_changes(4);policy_changes(4096);partial_words();dirty_pages();watched_words();excluded_stack();journal_preimages();
    dirty_group_handoffs();
    call_boundary_lease();guarded_render_inputs();journal_range_lookup();overlapping_scalar_policy();
    paired_pose_observers(true);paired_pose_observers(false);
    restore_preimages();parallel_banks();foreign_journal();replace_live_observers();
    concurrent_retirement();recursive_and_large_banks();
    if(argc==2 && std::string_view(argv[1])=="--benchmark")benchmark();
    std::cout<<"PASS dispatch ordering, exceptions, policy replacement, bank isolation and concurrent retirement\n";
}catch(const std::exception &error){std::cerr<<error.what()<<'\n';return 1;}
