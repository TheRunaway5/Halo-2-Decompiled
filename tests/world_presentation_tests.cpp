#include "halo2/multiplayer_presentation.hpp"
#include "../src/gameplay/multiplayer/local_render_publication.hpp"
#include "../src/gameplay/multiplayer/local_completed_pose.hpp"
#include "../src/gameplay/multiplayer/local_world_view.hpp"
#include "../src/gameplay/multiplayer/local_simulation_clock.hpp"
#include "../src/gameplay/multiplayer/local_reference_audio.hpp"
#include "../src/gameplay/multiplayer/local_particle_visibility.hpp"
#include "../src/gameplay/multiplayer/local_scene_projection.hpp"
#include "../src/gameplay/multiplayer/local_display_feedback.hpp"
#include "../src/gameplay/multiplayer/local_texture_partition.hpp"
#include "../src/rendering/renderer/source_transparent_storage_tu15.hpp"
#include "halo2/source_geometry_schedule_tu15.hpp"
#include "halo2/source_texture_schedule_tu15.hpp"
#include "halo2/render_interpolation.hpp"
#include "halo2/particle_presentation.hpp"
#include "halo2/model_interpolation.hpp"
#include "halo2/model_node_interpolation.hpp"
#include "halo2/math.hpp"
#include <algorithm>
#include <bit>
#include <cstring>
#include <iostream>
#include <limits>
#include <set>
using namespace halo2;
namespace {
void check(bool b,const char *m){if(!b)throw FormatError(m);}
void near(float a,float b,const char *m){check(std::abs(a-b)<.0001f,m);}
void near(Vec3 a,Vec3 b,const char *m){check(length(a-b)<.0001f,m);}
void reference_audio_clock() {
    for(unsigned samples=1;samples<=9;++samples) {
        LocalReferenceAudio clock("1797385482");
        std::uint64_t frames{};
        for(unsigned command=1;command<=1200;++command) {
            for(unsigned sample=0;sample<samples;++sample)frames+=clock.interval(samples);
            check(frames==1600ull*command,"Reference audio drifted from the 30 Hz command");
        }
    }
    for(auto text:{"","-1","10junk","4294967296"}) {
        bool rejected=false;
        try{LocalReferenceAudio clock(text);}catch(const FormatError&){rejected=true;}
        check(rejected,"Reference audio accepted an invalid timestamp");
    }
}
void local_geometry_schedule() {
    using Schedule=SourceGeometryScheduleTu15;
    SourceRuntimeMemory command,display;
    const auto admit=[](auto header){return header==7 || header==11;};
    {
        Schedule schedule(command);
        bool rejected=false;
        try{Schedule duplicate(display);}catch(const std::logic_error&){rejected=true;}
        check(rejected,"Geometry schedule allowed a second command owner");
        Schedule::request(display,9,1);
        {Schedule::Prediction ignore(display,9);}
        {Schedule::Prediction empty(command,0);}
        for(unsigned i=0;i<2;++i) {
            Schedule::Prediction prediction(command,7);
            Schedule::request(command,7,1); // 130833 is covered by its enclosing action.
            rejected=false;
            try{(void)schedule.publish(admit);}catch(const std::logic_error&){rejected=true;}
            check(rejected,"Geometry prediction published before it returned");
        }
        Schedule::request(command,11,0);
        Schedule::request(command,7,0xffffffffu);
        rejected=false;
        try{(void)schedule.publish([](auto header){return header==7;});}
        catch(const std::runtime_error&){rejected=true;}
        check(rejected,"Geometry schedule accepted an unregistered section");
        const auto actions=schedule.publish(admit);
        check(actions.size()==4 && actions[0].header==7 && !actions[0].request_flags &&
              actions[1].header==7 && !actions[1].request_flags &&
              actions[2].header==11 && actions[2].request_flags==0u &&
              actions[3].header==7 && actions[3].request_flags==0xffffffffu,
              "Geometry predictions, order or direct request flags changed during publication");
        schedule.advance([&]{Schedule::request(command,11,2);});
        check(schedule.publish(admit).empty(),"Geometry completion fed back into a repeated display");
        try{schedule.advance([]{throw std::runtime_error("drain");});}catch(const std::runtime_error&){}
        Schedule::request(command,7,3);
        const auto next=schedule.publish(admit);
        check(next.size()==1 && next[0].request_flags==3u && actions.size()==4,
              "Geometry drain failure lost later command work or mutated a sealed packet");
    }
    Schedule replacement(display);
    check(replacement.publish(admit).empty(),"Geometry schedule survived command teardown");
}
void local_texture_schedule() {
    using Memory=SourceRuntimeMemory;
    using Word=std::uint32_t;
    constexpr Word allocator=0x2100u,pressure=0x4ef1c0u,epoch=0x4f2d58u,deadline=0x4f2d50u;
    Memory command,display;
    const auto get=[](const Memory& m,Word at){return Bytes(m.view(at,4)).u32(0);};
    const auto put=[](Memory& m,Word at,Word value){m.write(at,std::as_bytes(std::span(&value,1)));};
    const auto mount=[&](Word at,Word size){
        command.mount(at,std::vector<std::byte>(size),Memory::Access::ReadWrite,"texture clock");
    };
    mount(allocator,0x70);mount(pressure,4);mount(0x4f2d34u,4);mount(deadline,12);
    put(command,0x4f2d34u,allocator);put(command,epoch,0xfffffffeu);
    display.restore(command.checkpoint());
    SourceTextureScheduleTu15 clock;
    // Test the transfer, including both deadline paths. The actual native
    // 12F110 body is exercised separately by the texture-cache frame test.
    unsigned wall_reads=0;
    const auto run=[&](Memory& owner) {
        const auto now=[&]{return Word(source_execution_input(owner,SourceExecutionInputKind::Milliseconds,0,
            [&]{return ++wall_reads;}));};
        put(owner,epoch,get(owner,epoch)+1u);
        put(owner,allocator+0x38,get(owner,allocator+0x38)+1u);
        if(now()>get(owner,deadline))put(owner,deadline,now()+200u);
        put(owner,deadline+4,0);
    };
    const auto send=[&](Word p){
        put(command,pressure,p);
        clock.capture(command,[&]{run(command);});
    };
    send(27);send(12);
    auto pending=clock.publish();
    send(6);
    check(pending.size()==2 && wall_reads==4,"Texture clock lost a skipped command");
    put(display,pressure,19);
    std::vector<Word> observed;
    const auto play=[&]{observed.push_back(get(display,pressure));run(display);};
    pending.consume(display,play);
    pending.consume(display,play);
    check(observed==std::vector<Word>{27,12} && !get(display,epoch) && get(display,pressure)==19 &&
          get(display,deadline)==202 && wall_reads==4 && !pending.size(),
          "Texture publication borrowed a clock, replayed a command twice or lost queue pressure");
    clock.publish().consume(display,play);
    check(get(display,epoch)==1 && observed.back()==6 && !clock.publish().size(),
          "Repeated fraction advanced the texture schedule");
    send(18);auto stale=clock.publish();
    put(display,allocator+0x38,55);
    bool refused{};
    try{stale.consume(display,play);}catch(const FormatError&){refused=true;}
    check(refused && observed.size()==3 && get(display,pressure)==19,"Recycled texture epoch received a cache call");
}
void local_texture_partition_ownership() {
    using Memory=SourceRuntimeMemory;
    using Word=std::uint32_t;
    constexpr Word tracker=0x10000,allocator=0x20000,base=0x80002000u,user=base+4096,h=user-36;
    constexpr Word token=0x83420000u,length=0x1234;
    Memory m;
    const auto put=[&](Word at,Word value){m.write(at,std::as_bytes(std::span(&value,1)));};
    const auto mount=[&](Word at,Word size){
        m.mount(at,std::vector<std::byte>(size),Memory::Access::ReadWrite,"texture partition");
    };
    mount(tracker,0x508c);mount(allocator,0x30fc);mount(0x4f2d24,0x14);mount(base,8*4096);
    put(0x4f2d24u,tracker);put(0x4f2d34u,allocator);put(0x4f2d30u,base);put(0x4f2d2cu,h);
    put(allocator+0x20,0x12fd10);put(allocator+0x24,0x12fcb0);put(allocator+0x28,0x12fc70);
    put(allocator+0x2c,2);put(allocator+0x30,8);put(allocator+0x34,12);
    put(allocator+0x64,allocator+0x70);put(allocator+0x68,0x77656565);
    const auto row=[&](Word pool,Word stride) {
        put(pool+0x20,512);put(pool+0x24,stride);put(pool+0x44,pool+0x4c);
        const Word bits=pool+0x4c+512*stride;
        put(pool+0x48,bits);put(bits,1);
        put(pool+0x4c,token>>16);
    };
    row(tracker,40);row(allocator+0x70,24);
    put(tracker+0x4c,(token>>16)|0x10000);
    put(allocator+0xbc+4,4);
    put(h,token);put(h+4,user^0x02281972u);put(h+8,user);put(h+12,length);
    std::vector<std::pair<Word,std::size_t>> held;
    LocalSceneProjection::RequiredBits pins;
    const auto inspect=[&] {
        held.clear();pins.clear();
        local_texture_partition(m,[&](Word begin,std::size_t size){held.emplace_back(begin,size);},
            [&](Word begin,std::size_t size){m.view(begin,size);},
            [&](Word address,Word mask){pins[address]|=mask;});
    };
    inspect();
    check(held==decltype(held){{base,4096},{user+length,7*4096-length}},
          "Texture partition took ownership of gameplay heap bytes or exposed its allocator");
    const auto page_bits=allocator+0xbcu+512u*24u,tracker_bits=tracker+0x4cu+512u*40u;
    check(pins==LocalSceneProjection::RequiredBits{{tracker_bits,1u},{page_bits,1u}},
          "Physical user allocation lost its exact occupancy bindings");
    for(const bool release_display:{true,false}) {
        const auto state=m.checkpoint();
        Memory display;display.restore(state);
        LocalSceneProjection projection(m,display,state,
            {{tracker,tracker+0x508c},{allocator,allocator+0x30fc}}, {},pins);
        put(page_bits,3);put(tracker_bits,5);
        check(!projection.publish(true).size(),"A neighboring texture slot affected a permanent allocation");
        const Word clear=0;
        const auto at=release_display?tracker_bits:page_bits;
        auto& owner=release_display?display:m;
        owner.write(at,std::as_bytes(std::span(&clear,1)));
        bool refused{};
        try{projection.require_bindings();}catch(const FormatError&){refused=true;}
        check(refused,"A released physical allocation retained its gameplay publication");
        put(page_bits,1);put(tracker_bits,1);
    }
    const auto corrupt=[&](Word at,Word value) {
        const Word old=Bytes(m.view(at,4)).u32(0);
        put(at,value);
        bool refused{};
        try{inspect();}catch(const FormatError&){refused=true;}
        put(at,old);
        check(refused && held.empty(),"Invalid physical allocation crossed to the command packet");
    };
    corrupt(h+4,0);corrupt(h+20,1);corrupt(h+32,h);corrupt(h,token+0x10000u);
    corrupt(tracker+0x4c+512*40,0);corrupt(allocator+0xbc+4,3);corrupt(allocator+0xbc+8,1);
}
void local_transparent_storage() {
    using Memory=SourceRuntimeMemory;
    using Word=std::uint32_t;
    namespace layout=transparent_storage_tu15;
    constexpr auto rw=Memory::Access::ReadWrite;
    constexpr layout::Addresses storage{0x10000u,0x30000u,0x40000u};
    static_assert(layout::storage_sizes==layout::Addresses{0x1c000u,0x800u,0x1203cu});
    const auto put=[](Memory& m,Word at,Word value){m.write(at,std::as_bytes(std::span(&value,1)));};
    const auto get=[](const Memory& m,Word at){return Bytes(m.view(at,4)).u32(0);};
    const auto mount=[&](Memory& memory) {
        memory.mount(0x4c2aa0u,std::vector<std::byte>(16),rw,"transparent queue");
        memory.mount(0x52dfd0u,std::vector<std::byte>(4),rw,"transparent hash");
        for(unsigned n=0;n<storage.size();++n)
            memory.mount(storage[n],std::vector<std::byte>(layout::storage_sizes[n]+4),rw,"allocation and neighbor");
    };
    const auto install=[&](Memory& memory) {
        for(unsigned n=0;n<storage.size();++n)put(memory,layout::cells[n],storage[n]);
    };
    const auto rejected=[](auto operation) {
        try{operation();}catch(const std::exception&){return true;}
        return false;
    };
    {
        Memory command;
        mount(command);
        const auto read=[&](Word at){return get(command,at);};
        const auto refuse=[&] {
            unsigned admitted=0;
            const auto mark=[&](Word,Word){++admitted;};
            check(rejected([&]{layout::partition(command,read,mark,mark);}) && !admitted,
                  "Incomplete transparent storage entered a publication");
        };
        refuse(); // A cold game must run the constructor first.
        check(rejected([&]{layout::prepare_for_publication(command,read,[](Word){return 0x100u;});}),
              "An unsuccessful transparent constructor passed");
        check(rejected([&] {
            layout::prepare_for_publication(command,read,[&](Word) {
                put(command,layout::cells[0],storage[0]);
                return 1u; // Original AL only proves that the primary allocation succeeded.
            });
        }),"Missing index and hash allocations passed the success check");
        refuse();
        unsigned retries{};
        check(rejected([&]{layout::prepare_for_publication(command,read,[&](Word){++retries;return 1u;});}) &&
              !retries,"A partially constructed transparent tuple was allocated twice");
        install(command);
        put(command,layout::cells[1],storage[0]+4);
        refuse(); // overlapping index
        install(command);
        put(command,layout::cells[2],0x70000u);
        refuse(); // no committed hash
    }
    for(unsigned test=0;test<storage.size();++test) {
        Memory command,display;
        mount(command);
        const auto read=[&](Word at){return get(command,at);};
        unsigned calls{};
        Word site{};
        const auto construct=[&](Word address){++calls;site=address;install(command);return 1u;};
        layout::prepare_for_publication(command,read,construct);
        layout::prepare_for_publication(command,read,construct);
        check(calls==1 && site==0x1e0f0u,"Transparent admission lost cold or warm ownership");
        std::vector<LocalSceneProjection::Range> held,bound;
        layout::partition(command,read,[&](Word at,Word n){held.push_back({at,at+n});},
            [&](Word at,Word n){bound.push_back({at,at+n});});
        const auto admitted=command.checkpoint();
        display.restore(admitted);
        LocalSceneProjection projection(command,display,admitted,held,bound);
        const auto last=storage[test]+layout::storage_sizes[test]-4;
        put(command,last,11);
        put(command,last+4,22);
        put(display,last,33);
        put(command,0x4c2aa0u,1);
        projection.publish(true).apply(display);
        check(get(display,last)==33 && get(display,last+4)==22 && !get(display,0x4c2aa0u),
              "Transparent data crossed the command boundary or hid a neighboring change");
        put(test==1?display:command,layout::cells[test],storage[test]+4);
        check(rejected([&]{projection.require_bindings();}),"Retargeted transparent binding survived activation");
    }
}
void local_particle_commands() {
    using Word=std::uint32_t;
    using Memory=SourceRuntimeMemory;
    constexpr Word queue=0x7000u,second=queue+LocalParticleCommands::stride;
    Memory command,display;
    command.mount(0x4c2aa0u,std::vector<std::byte>(12),Memory::Access::ReadWrite,"transparent counters");
    command.mount(queue,std::vector<std::byte>(2*LocalParticleCommands::stride),Memory::Access::ReadWrite,"particle slots");
    const auto put=[](Memory& m,Word at,Word value){m.write(at,std::as_bytes(std::span(&value,1)));};
    const auto get=[](const Memory& m,Word at){return Bytes(m.view(at,4)).u32(0);};
    put(command,LocalParticleCommands::pool,queue);
    put(command,0x4c2aa0u,2);
    for(auto at:{queue,second}) {
        put(command,at,3);
        put(command,at+0x20u,0x176b30u);
        put(command,at+0x24u,0x101u);
        put(command,at+0x28u,0x202u);
        put(command,at+0x6cu,0x303u);
    }
    display.restore(command.checkpoint());
    LocalParticleCommands pending;
    // The second view is shorter. The first one rewrote exactly the same
    // pointers as last command, while a display reused that inactive slot.
    pending.completed(command);
    put(command,0x4c2aa0u,1);
    pending.completed(command);
    put(display,second+0x24u,0x404u);
    put(display,second+0x28u,0x505u);
    put(display,second+0x6cu,0x606u);
    put(display,second+12u,0x123456ffu);
    put(display,second+0x2cu,0x707u);
    LocalSceneFields fields;
    auto add=[&](Word at,auto bytes){fields.add(at,bytes);};
    check(pending.publish(command,add)==2 && pending.publish(command,add)==0 && fields.size()==8+2*37,
          "Command particle prefixes were lost or published twice");
    put(command,second+0x24u,0x808u);
    fields.apply(display);
    check(get(display,0x4c2aa0u)==1 && get(display,second+0x24u)==0x101u &&
          get(display,second+0x28u)==0x202u && get(display,second+0x6cu)==0x303u &&
          get(display,second+12u)==0x12345600u && get(display,second+0x2cu)==0x707u,
          "Particle publication lost retained fields or copied display-owned padding");
    const auto reject=[](auto f) {
        try{f();}catch(const FormatError&){return;}
        throw FormatError("Invalid transparent command was published");
    };
    put(command,0x4c2aa0u,LocalParticleCommands::capacity+1);
    reject([&]{pending.completed(command);});
    put(command,0x4c2aa0u,2);
    pending.completed(command);
    put(command,second+0x20u,0u);
    const auto before=fields.size();
    reject([&]{pending.publish(command,add);});
    put(command,LocalParticleCommands::pool,queue+4u);
    reject([&]{pending.publish(command,add);});
    check(fields.size()==before,"Invalid particle owner staged a partial command");
}
void weather_random_feedback() {
    const auto reject=[](auto operation) {
        try {operation();}catch(const FormatError&){return;}
        throw FormatError("Invalid weather stream was accepted");
    };
    reject([]{LocalWeatherRandom stream(0,0);});
    reject([]{LocalWeatherRandom stream(5,0);});
    for(unsigned views=1;views<=4;++views) {
        std::uint32_t audio=0x6011abcdu;
        LocalWeatherRandom stream(views,audio);
        auto expected=audio;
        for(unsigned view=0;view<views;++view) {
            reject([&]{stream.visit(view+1);});
            reject([&]{stream.accept(audio);});
            auto& seed=stream.visit(view);
            check(seed==expected,"Weather lost the preceding listener or viewport");
            expected=seed=seed*1664525u+1013904223u;
            reject([&]{stream.visit(view);});
            check(audio==0x6011abcdu,"Weather wrote into the audio stream during collection");
        }
        ++audio;
        reject([&]{stream.accept(audio);});
        check(audio==0x6011abceu,"Stale display replaced a command seed");
        --audio;
        check(stream.accept(audio) && audio==expected,"Weather did not return the last viewport");
        reject([&]{stream.accept(audio);});
        LocalWeatherRandom empty(views,audio);
        for(unsigned view=0;view<views;++view)empty.visit(view);
        check(!empty.accept(audio) && audio==expected,"Empty weather consumed an extra random value");
    }
}
void local_cluster_evidence() {
    using Memory=SourceRuntimeMemory;
    using Evidence=LocalClusterVisits::Evidence;
    constexpr std::uint32_t bsp=0x474c24u,guard=0x4f3ce1u,counter=0x4f3ce4u,marks=0x4f3ce8u;
    Memory bank;
    const auto mount=[&](auto at,auto n){
        bank.mount(at,std::vector<std::byte>(n),Memory::Access::ReadWrite,"cluster evidence");
    };
    const auto put=[&](auto at,std::uint32_t value){bank.write(at,std::as_bytes(std::span(&value,1)));};
    const auto sample=[&] {Evidence result;result.sample(&bank);return result;};
    Evidence gap;
    gap.sample(nullptr);
    gap.sample(&bank);
    mount(bsp,4);put(bsp,0xffffu);gap.sample(&bank);
    put(bsp,0u);mount(guard,1);mount(counter,4);
    gap.sample(&bank);
    check(gap.missing==4 && !gap.samples && !gap.busy,"Missing BSP or mark bank counted as an idle query");
    bank.mutable_view(guard,1)[0]=std::byte{1};
    gap.sample(&bank);
    check(gap.busy==1 && !gap.samples,"Active query counted as complete");
    bank.mutable_view(guard,1)[0]=std::byte{};
    // The first instance-visit word is outside the 512 cluster slots.
    mount(marks,512*4);mount(0x4f44e8u,4);
    put(counter,0x30u);put(marks+13*4,0x3cu);put(marks+511*4,0xffffffffu);
    const auto prior=sample();
    check(prior.samples==1 && !prior.missing && !prior.busy && prior.ahead==1 && !prior.next,
          "A surviving later query stamp was omitted");
    put(0x4f44e8u,1u);
    check(sample().order==prior.order,"Instance visits leaked into cluster feedback evidence");
    put(marks+511*4,0xfffffffeu);
    check(sample().order!=prior.order,"Last cluster mark did not affect verification");
    put(marks+511*4,0xffffffffu);
    put(marks+13*4,0);put(marks+12*4,0x3cu);
    const auto shifted=sample();
    check(shifted.ahead==prior.ahead && shifted.order!=prior.order,"Mark order did not affect verification");
    put(marks+12*4,0);put(marks+13*4,0x3cu);
    put(bsp,1u);
    check(sample().order!=prior.order,"Another BSP inherited a matching signature");
    put(bsp,0u);put(counter,0x3bu);
    const auto reused=sample();
    check(reused.next==1 && reused.order!=prior.order,"Counter did not identify a reused visit mark");
    Evidence forward=prior;forward.sample(&bank);
    put(counter,0x30u);
    Evidence reverse=reused;reverse.sample(&bank);
    check(forward.samples==2 && forward.ahead==reverse.ahead && forward.next==reverse.next &&
          forward.order!=reverse.order,"Display order collapsed into aggregate counts");
    put(counter,0xffffffffu);
    std::ranges::fill(bank.mutable_view(marks,512*4),std::byte{0xff});
    put(marks+13*4,0u);put(marks+14*4,0x7fffffffu);
    const auto wrapped=sample();
    check(wrapped.ahead==1 && wrapped.next==1,"Rollover or ambiguous half-range changed visit order");
}
void local_display_feedback() {
    using Memory=SourceRuntimeMemory;
    using Word=std::uint32_t;
    Memory command,display;
    constexpr Word locals=0x1000,players=0x4f54f0u,base=0x4f655cu,stamp=0x4922c0u;
    const auto mount=[&](Word at,Word size){
        command.mount(at,std::vector<std::byte>(size),Memory::Access::ReadWrite,"local feedback");
    };
    const auto put=[](Memory& m,Word at,Word value){m.write(at,std::as_bytes(std::span(&value,1)));};
    const auto get=[](const Memory& m,Word at){return Bytes(m.view(at,4)).u32(0);};
    const auto reject=[](auto f,const char* error) {
        try{f();}catch(const FormatError&){return;}
        throw FormatError(error);
    };
    mount(locals,0x1c);mount(players,4);mount(base,4*0x358);
    mount(stamp,8);mount(0x474c24u,2);
    constexpr Word active=0x4f3ce1u,epoch=0x4f3ce4u,marks=0x4f3ce8u;
    mount(active,1);mount(epoch,4);mount(marks,512u*4u);
    put(command,epoch,0x3bu);
    put(command,players,locals);
    for(unsigned i=0;i<4;++i)put(command,locals+12+4*i,0x12340000u+i);
    put(command,stamp,0xffffffffu);put(command,stamp+4,9);
    const auto admitted=command.checkpoint();
    display.restore(admitted);
    LocalSceneProjection projection(command,display,admitted,{});

    LocalDisplayObservers observers;
    LocalSceneFields packet;
    const auto append=[&](Word at,auto bytes){packet.add(at,bytes);};
    for(unsigned i:{0u,3u}) {
        observers.published(i);
        put(display,base+i*0x358,0x111u+i);
        put(display,base+i*0x358+0x50,0x222u+i);
        put(display,base+i*0x358+0x4c,0x777u);
    }
    put(display,base+0x358,0x55);
    reject([&]{observers.published(0);},"Duplicate observer was admitted");
    const auto sealed=observers.seal(display);
    put(display,base,0x333);
    sealed.collect(command,append);
    projection.accept(packet);
    check(observers.mask()==9 && packet.size()==32 && get(command,base)==0x111 &&
          get(command,base+3*0x358+0x50)==0x225 && !get(command,base+0x4c) && !get(command,base+0x358),
          "Local observer lost a camera input or published displacement or inactive views");
    put(display,locals+24,0x43210003u);
    const auto size=packet.size();
    reject([&]{observers.seal(display).collect(command,append);},"Recycled player inherited another observer");
    put(command,locals+24,0x43210003u);
    reject([&]{sealed.collect(command,append);},"Late feedback reached a recycled command player");
    check(packet.size()==size,"A rejected observer staged part of the split view");
    put(command,locals+24,0x12340003u); // Restore the fixture before checking an unrelated stamp.

    LocalDisplayStamp frame(command);
    check(!frame.finish(command,display,false).size(),"A rejected submission advanced decal time");
    reject([&]{frame.finish(command,display,true);},"Missing submission stamp was admitted");
    put(display,stamp,0);put(display,stamp+4,10);
    reject([&]{frame.finish(command,display,false);},"A rejected frame published a successful stamp");
    const auto receipt=frame.finish(command,display,true);
    check(get(command,stamp)==0xffffffffu,"The overlapped command saw an unjoined submission");
    projection.accept(receipt);
    check(!get(command,stamp) && get(command,stamp+4)==10 && !projection.publish(true).size(),
          "Lens submission lost its high word or echoed to the display");
    reject([&]{frame.finish(command,display,true);},"The same submitted stamp was accepted twice");

    // A pose rollback can restore the previous traversal counter and leave
    // the later shadow pass's marks in untouched cells. Preserve that exact
    // combination, including a mark equal to the *next* counter on Dune.
    put(display,marks+13u*4u,0x3cu);put(display,marks+511u*4u,0xffffffffu);
    const LocalClusterVisits visits(display);
    put(display,marks+13u*4u,0u);
    LocalSceneFields clusters;
    const auto stage=[&](Word at,auto bytes){clusters.add(at,bytes);};
    command.mutable_view(active,1)[0]=std::byte{1};
    reject([&]{visits.collect(command,stage);},"Published into an active cluster query");
    command.mutable_view(active,1)[0]=std::byte{};
    display.mutable_view(active,1)[0]=std::byte{1};
    reject([&]{(void)LocalClusterVisits(display);},"Sealed an active cluster query");
    display.mutable_view(active,1)[0]=std::byte{};
    command.mutable_view(0x474c24u,2)[0]=std::byte{1};
    reject([&]{visits.collect(command,stage);},"Accepted visits from a previous BSP");
    command.mutable_view(0x474c24u,2)[0]=std::byte{};
    check(!clusters.size(),"A failed cluster handoff staged partial records");
    visits.collect(command,stage);
    check(clusters.size()==4u+512u*4u && !get(command,marks+13u*4u),"Unaccepted cluster feedback leaked");
    projection.accept(clusters);
    check(get(command,epoch)==0x3bu && get(command,marks+13u*4u)==0x3cu &&
          get(command,marks+511u*4u)==0xffffffffu && !projection.publish(true).size(),
          "Cluster feedback altered the clock, lost the last slot or echoed");
    put(command,epoch,0x3cu);put(command,marks+13u*4u,0u);
    const auto next=projection.publish(true);
    check(next.size()==8u,"Returning a cluster stamp to its old value was dropped");
    next.apply(display);
    check(get(display,epoch)==0x3cu && !get(display,marks+13u*4u),"Cluster command missed the next display");
}
void local_scene_bindings() {
    using Memory=SourceRuntimeMemory;
    using Word=std::uint32_t;
    const auto bytes=[](Word n){return std::vector<std::byte>(n);};
    constexpr auto rw=Memory::Access::ReadWrite;
    const auto put=[](Memory& m,Word at,Word value){m.write(at,std::as_bytes(std::span(&value,1)));};
    const auto rejected=[](auto f,const char* error) {
        try{f();}catch(const FormatError&){return;}
        throw FormatError(error);
    };
    constexpr Word cell=0x1000,resource=0x2ff6,operand=0x5000;
    for(unsigned which=0;which<8;++which) {
        Memory command,display;
        command.mount(cell,bytes(4),rw,"private allocation binding");
        command.mount(resource,bytes(32),rw,"private allocation");
        command.mount(operand,bytes(16),rw,"transferable input");
        put(command,cell,resource);
        put(command,resource+8,0x87654321);
        const auto admitted=command.checkpoint();
        display.restore(admitted);
        const auto activate=[&] {
            return LocalSceneProjection(command,display,admitted,
                {{cell,cell+4},{resource,resource+32}},{{cell,cell+4},{resource+8,resource+12}});
        };
        if(which>=6) {
            // Admit the span before installing the write observer to model
            // a writer that changed a private binding without a page hint.
            auto span=(which==6?command:display).mutable_view(resource+10,1);
            auto projection=activate();
            check(!projection.publish(true).size(),"Clean binding produced a packet");
            span[0]^=std::byte{1};
            if(which==6)rejected([&]{projection.publish(true);},"Unreported command retarget escaped audit");
            else rejected([&]{projection.require_bindings(true);},"Unreported display retarget escaped audit");
            rejected([&]{projection.require_bindings();},"Failed full audit did not retire activation");
            continue;
        }
        if(which>=4) {
            put(display,which==4?cell:operand,0x122u);
            rejected(activate,"Mismatched activation inputs passed");
            continue;
        }
        auto projection=activate();
        put(display,resource,1234);put(command,resource,5678);
        check(!projection.publish(true).size(),"Private allocation leaked into a command");
        if(which==0)put(command,cell,resource+8);
        if(which==1)put(display,resource+10,42);
        if(which==2) {
            display.release(resource);
            display.mount(resource,bytes(32),rw,"private allocation");
            put(display,resource+8,0x87654321);
        }
        if(which==3) {
            command.release(cell);
            command.mount(cell,bytes(4),rw,"private allocation binding");
            put(command,cell,resource);
        }
        rejected([&]{projection.require_bindings();},"Replaced private allocation or pointer passed");
        rejected([&]{projection.publish();},"Retired binding was reused after rejection");
    }
}
void local_scene_slot_runs() {
    // Unaligned mounts and private byte ranges split source dwords.
    // A dirty hint must not turn an unchanged display slot back into
    // the command's copy, even between two modified neighbors.
    using Word=std::uint32_t;
    using ByteVector=std::vector<std::byte>;
    constexpr Word base=0x1ff9, size=0x2022, begin_private=0x28a1, end_private=0x2a73;
    SourceRuntimeMemory command,display;
    ByteVector previous(size),expected(size,std::byte{0x51});
    command.mount(base,previous,SourceRuntimeMemory::Access::ReadWrite,"packed scene fields");
    const auto initial=command.checkpoint();
    display.restore(initial);
    LocalSceneProjection owner(command,display,initial,{{begin_private,end_private}});
    display.write(base,expected);
    for(unsigned pass=0;pass<128;++pass) {
        auto next=previous;
        for(Word j=0;j<size;++j) {
            // Exercise every narrow mask, both sides of vector boundaries,
            // and sparse/full/alternating changes at shifting byte offsets.
            const Word mask=pass<16 ? (pass%16u)*0x11111111u :
                pass<48 ? 1u<<(pass-16u) : pass<80 ? ~(1u<<(pass-48u)) :
                pass<112 ? std::rotl(0xc001ff81u,int(pass-80u)) :
                           (pass*0x9e3779b9u)^((base+j)>>7u);
            const auto lane=((j+base)>>2)&31u;
            if((mask&(1u<<lane)) && ((base+j+pass)&3u)==0)next[j]^=std::byte{0x32};
        }
        command.write(base,next);
        if(pass%3u==0)owner.require_bindings();
        auto packet=owner.publish(pass%5u==0);
        std::vector<std::pair<Word,Word>> runs;
        for(Word at=base;at<base+size;) {
            if(at==begin_private)at=end_private;
            const Word stop=std::min({base+size,(at|4095u)+1,at<begin_private?begin_private:base+size});
            bool open=false;
            while(at<stop) {
                const Word bytes=std::min(4u-(at&3u),stop-at);
                const auto offset=at-base;
                if(std::memcmp(previous.data()+offset,next.data()+offset,bytes)) {
                    if(!open)runs.emplace_back(at,0);
                    runs.back().second+=bytes;
                    std::memcpy(expected.data()+offset,next.data()+offset,bytes);
                    open=true;
                } else open=false;
                at+=bytes;
            }
        }
        previous.swap(next);
        auto position=runs.begin();
        packet.visit([&](Word address,auto payload) {
            check(position!=runs.end() && position->first==address && position->second==payload.size(),
                  "Packed scene slot order or boundaries differ");
            ++position;
        });
        packet.apply(display);
        check(position==runs.end() && std::ranges::equal(expected,display.view(base,size)) &&
              !owner.publish(true).size(),"Packed scene publication leaked private bytes or repeated a store");
    }
}
void local_scene_projection() {
    using Memory=SourceRuntimeMemory;
    using Word=std::uint32_t;
    constexpr Word base=0x1ff8,private_word=base+4,second=base+8;
    const auto put=[](Memory& m,Word at,Word value){m.write(at,std::as_bytes(std::span(&value,1)));};
    const auto get=[](const Memory& m,Word at){return Bytes(m.view(at,4)).u32(0);};
    Memory command,display;
    command.mount(base,std::vector<std::byte>(24),Memory::Access::ReadWrite,"scene values");
    command.mount(0x4000,std::vector<std::byte>(16),Memory::Access::ReadOnly,"static tag");
    const auto admitted=command.checkpoint();
    display.restore(admitted);
    LocalSceneProjection projection(command,display,admitted,
        {{private_word+2,second},{private_word,private_word+3}});
    put(display,base,0x55555555u);put(display,private_word,32);
    put(display,second+4,0xccu);
    put(command,private_word,44);put(command,second,0xdeadbeefu);
    projection.require_bindings();
    put(display,second+8,31);
    projection.require_bindings();
    put(command,second,0x12345678u);
    projection.require_bindings();
    auto published=projection.publish(true);
    put(command,second,1);
    published.apply(display);
    check(published.size()==4 && get(display,second)==0x12345678u &&
          get(display,base)==0x55555555u && get(display,private_word)==32 && get(display,second+4)==0xccu &&
          get(display,second+8)==31,
          "An owned scene packet borrowed its producer or overwrote neighboring retained values");
    projection.publish(true).apply(display);
    check(get(display,second)==1 && !projection.publish(true).size(),"A repeated view republished a command");
    put(command,base,7);
    projection.publish(true).apply(display);
    check(get(display,base)==7,"A changed command word inherited the old display high bytes");

    LocalSceneFields feedback;
    const Word marked=10;
    feedback.add(second,std::as_bytes(std::span(&marked,1)));
    projection.accept(feedback);
    check(get(command,second)==marked && !projection.publish(true).size(),"View feedback echoed to the next view");
    put(command,second,1);
    check(projection.publish(true).size()==4,"A command restoring its pre-feedback value disappeared");
    feedback.add(private_word,std::as_bytes(std::span(&marked,1)));
    bool refused=false;
    try{projection.accept(feedback);}catch(const FormatError&){refused=true;}
    check(refused && get(command,second)==1,"Rejected private feedback modified the first valid field");

    // A new resource cannot enter the publication by coincidental address.
    for(auto* owner:{&command,&display})
        owner->mount(0x3000,std::vector<std::byte>(16),Memory::Access::ReadWrite,"late private resource");
    put(command,0x3000,12);
    check(!projection.publish(true).size() && !get(display,0x3000),"Late resources became command inputs");
    display.release(base);
    display.mount(base,std::vector<std::byte>(24),Memory::Access::ReadWrite,"scene values");
    refused=false;
    try{(void)projection.publish();}catch(const FormatError&){refused=true;}
    check(refused,"Identical replacement address retained an old publication");
}
void local_particle_visibility() {
    using Clock=LocalParticleVisibility;
    using Word=std::uint32_t;
    for(Word previous:{0u,19u,0x7ffffffeu,0xfffffffeu})for(Word elapsed=0;elapsed<=96;++elapsed)
        for(Word age=0;age<128;++age) {
            const Word frame=previous+elapsed;
            const auto next=Clock::command_stamp(previous,frame,previous-age);
            check(frame-next==age+1,"Particle age followed the number of displays");
        }
    SourceRuntimeMemory memory;
    const auto mount=[&](Word address,Word size) {
        memory.mount(address,std::vector<std::byte>(size),SourceRuntimeMemory::Access::ReadWrite,"particle visibility");
    };
    constexpr Word pool=0x10000,data=0x20000,active=0x30000,frame=0x4c6854;
    mount(frame,4);mount(0x52d71c,4);mount(pool,0x50);mount(data,52*40);mount(active,8);
    const auto store=[&](Word at,Word value){memory.write(at,std::as_bytes(std::span(&value,1)));};
    const auto stamp=[&](Word i){return Bytes(memory.view(data+i*52+48,4)).u32(0);};
    store(0x52d71c,pool);store(pool+32,40);store(pool+36,52);store(pool+56,38);
    store(pool+68,data);store(pool+72,active);store(active,0x80000005);store(active+4,0xa1);
    constexpr Word clusters=0x4d1ee0;
    mount(clusters,64);
    for(Word i:{0u,1u,2u,31u,32u,37u,39u}) {
        store(data+i*52,0x6c00u+i);
        store(data+i*52+48,i==31?99:100);
        store(data+i*52+28,0x3f800000);
    }
    Clock clock;
    std::uint64_t retimed{};
    store(frame,100);store(clusters+60,~0u);
    check(!clock.prepare(memory,false,retimed),"First command inferred a previous display");
    clock.capture(memory);
    store(frame,101);store(data+48,101);
    check(!clock.prepare(memory,true,retimed) && !retimed && stamp(0)==101 &&
          Bytes(memory.view(clusters+60,4)).u32(0)==~0u,"Exact command view repeated its traversal");
    store(frame,104);
    for(Word i:{0u,1u,31u,32u,37u,39u})store(data+i*52+48,104);
    store(data+32*52,0x6f00); // recycled index, new salt
    store(data+28,0x3f000000);
    check(clock.prepare(memory,true,retimed) && retimed==4 &&
          stamp(0)==103 && stamp(1)==104 && stamp(2)==103 && stamp(31)==102 &&
          stamp(32)==104 && stamp(37)==103 && stamp(39)==104,
          "Skipped view aged an inactive or recycled location");
    check(Bytes(memory.view(data+28,4)).u32(0)==0x3f800000 &&
          Bytes(memory.view(clusters+60,4)).u32(0)==0 &&
          Bytes(memory.view(frame,4)).u32(0)==104,"Command replay changed physical visibility ownership");
    clock.capture(memory);
    check(clock.prepare(memory,false,retimed) && stamp(0)==102 && stamp(31)==101 &&
          Bytes(memory.view(frame,4)).u32(0)==104,"A blocked display prevented a command from aging locations");
    store(frame,108);store(pool+36,48);
    bool refused=false;
    try{clock.prepare(memory,false,retimed);}catch(const FormatError&){refused=true;}
    check(refused && stamp(2)==102,"An invalid location stride admitted particle writes");
    store(pool+36,52);
    store(frame,0xffffffffu);
    store(data+0x14,0x77);
    SourceRuntimeMemory display;
    display.restore(memory.checkpoint());
    const auto mark=[&](Word at,Word value){display.write(at,std::as_bytes(std::span(&value,1)));};
    mark(frame,0);
    mark(data+0x14,0x55);
    mark(data+0x1c,0x40000000);
    mark(data+0x30,0);
    mark(data+37*52+0x30,0xfffffff0u);
    mark(clusters,0x8001);mark(clusters+60,0x10000);
    const Clock::CompletedView finished(display);
    mark(data+0x30,9);mark(clusters,9);
    const auto verify_unchanged=[&] {
        const auto before=memory.checkpoint();
        bool rejected=false;
        try{finished.deliver(memory);}catch(const FormatError&){rejected=true;}
        check(rejected && before==memory.checkpoint(),"Stale view published partial particle feedback");
    };
    store(data+37*52,0x6d00);verify_unchanged();
    store(data+37*52,0x6c00+37);
    store(active+4,1u);verify_unchanged();
    store(active+4,0xa1);
    store(frame,2);verify_unchanged();
    store(frame,0xffffffffu);
    finished.deliver(memory);
    const auto value=[&](Word p){return Bytes(memory.view(p,4)).u32(0);};
    check(value(frame)==0 && !stamp(0) && stamp(37)==0xfffffff0u &&
          value(data+0x1c)==0x40000000 && value(data+0x14)==0x77 &&
          value(clusters)==0x8001 && value(clusters+60)==0x10000,
          "Completed split view did not deliver its exact owned visibility fields");
    verify_unchanged();
}
void local_clock() {
    for(unsigned count=1;count<=9;++count) {
        ReferenceRenderSamples schedule(count);
        for(unsigned frame=0;frame<11*count;++frame) {
            check(schedule.advance()==(frame%count==0),"Reference view advanced the wrong endpoint");
            check(schedule.sample_number()==frame%count+1,"Capture selected the wrong display in a command");
            near(schedule.fraction(.5f),(float(frame%count)+.5f)/count,"Reference sample lost its phase");
            near(schedule.elapsed(1.f/30)*count,1.f/30,"Reference duration drifted");
        }
    }
    using namespace std::chrono;
    const auto origin=steady_clock::time_point{};
    LocalSimulationClock clock(origin);
    check(clock.poll_by(origin+1ms,10ms)==origin+11ms &&
          clock.poll_by(origin+30ms,5ms)==clock.deadline() &&
          clock.poll_by(origin+44ms,5ms)<origin+44ms,"unavailable swapchain held the simulation clock");
    const auto until=[&](nanoseconds dt) {
        clock.sample(origin+dt);
        unsigned count=0;
        while(clock.due()) {clock.consumed();++count;}
        return count;
    };
    check(clock.deadline()==origin+33333334ns && !until(33333333ns) && until(33333334ns)==1,
        "fixed clock rounded its first deadline early");
    check(until(400ms)==11 && clock.fraction()==0.,"render stalls dropped game commands");
    check(clock.presentation_fraction(origin+399ms)==0. &&
          clock.presentation_fraction(origin+425ms)==.75 &&
          clock.presentation_fraction(origin+500ms)==1. &&
          clock.fraction()==0. && !clock.due() && clock.deadline()==origin+433333334ns,
          "view sampling advanced the simulation or borrowed a future endpoint");
    check(!until(400ms) && !until(425ms) && clock.fraction()==.75,"repeated samples consumed input twice");
    for(int i=426;i<=10000;++i)until(milliseconds(i));
    check(clock.deadline()==origin+10s+33333334ns && clock.fraction()==0.,
        "sub-tick render samples drifted from the simulation clock");
    check(until(24h)==(24*60*60-10)*30 && clock.fraction()==0.,"long session drifted");
    LocalSimulationClock scheduled(origin);
    auto now=origin;
    unsigned steps{},calls{},waits{};
    const auto poll=[&](auto finish,unsigned stop) {
        return scheduled.service([&](auto deadline) {
            ++waits;
            now=std::min(deadline,finish);
            return finish<=deadline;
        },[&]{return now;},[&]{return steps<stop;},[&] {
            ++calls;
            scheduled.sample(now);
            while(scheduled.due()){scheduled.consumed();++steps;}
        });
    };
    check(!poll(origin+9ms,30) && !steps && !calls,"short draw consumed future input");
    check(poll(origin+260ms,30) && steps==7 && calls==7,"draw held the fixed tick scheduler");
    check(poll(origin+400ms,30) && steps==12 && calls==12,"completion on deadline lost an update");
    check(poll(origin+2s,14) && steps==14,"service ran through capture boundary");
    const auto prior_waits=waits;
    check(!poll(origin+2s,14) && waits==prior_waits,"stopped producer waited for another deadline");
    check(scheduled.service([](auto){return true;},[&]{return origin+1s;},[]{return true;},[&] {
        ++calls;scheduled.sample(origin+1s);
        while(scheduled.due()){scheduled.consumed();++steps;}
    }) && calls==15 && steps==30,"delayed completion left fixed simulation behind the next camera");
    LocalSimulationClock delayed(origin);
    auto completion=delayed.deadline();
    unsigned joins{},updates{};
    check(delayed.service([&](auto){++joins;return true;},[&]{return completion;},[]{return true;},[&] {
        delayed.sample(completion);
        while(delayed.due())delayed.consumed();
        if(++updates==1)completion=delayed.deadline();
    }) && joins==1 && updates==2 && delayed.deadline()==origin+100ms,
          "a slow tick stranded the next command or waited twice on a completed submission");
    check(delayed.service([](auto){return true;},[&]{return origin+1s;},[]{return true;},
        [&]{check(++updates==3,"completed submission spun on a stalled command");}),
        "a late completion did not attempt the pending command");
}
void local_completed_poses() {
    constexpr std::uint32_t first=0x10001u,second=0x20001u;
    std::vector<SourcePresentedModelPoseTu15> rows(2);
    rows[0].object=second;rows[0].nodes.resize(2);rows[0].nodes.back().position.x=-13.f;
    rows[1].object=first;rows[1].nodes.resize(3);rows[1].nodes.back().position.x=27.f;
    auto frame=std::make_shared<SourcePresentedModelFrameTu15>(std::move(rows));
    const auto first_nodes=frame->nodes(*frame->find(first));
    const auto second_nodes=frame->nodes(*frame->find(second));
    bool refused=false;
    try{(void)LocalCompletedPose(frame,0x30001u);}catch(const FormatError&){refused=true;}
    check(refused,"Completed WORLD pose accepted a colliding stale full datum");
    LocalCompletedPoses poses;
    poses.remember(0,first,LocalCompletedPose(frame,first));
    poses.remember(2,second,LocalCompletedPose(frame,second));
    std::weak_ptr<const SourcePresentedModelFrameTu15> lease=frame;
    frame.reset();
    check(!lease.expired() && poses.find(3,first)->data()==first_nodes.data() &&
          poses.find(3,second)->data()==second_nodes.data() && !poses.find(1,second),
          "Borrowed WORLD poses lost their lease, alias or camera order");
    auto cached=poses.pose(0,first)->for_view(true);
    auto observed=cached.for_view(false);
    check(cached.borrowed() && cached.nodes().data()==first_nodes.data() &&
          !observed.borrowed() && observed.nodes().data()!=first_nodes.data() &&
          !std::memcmp(observed.nodes().data(),first_nodes.data(),first_nodes.size_bytes()),
          "Adjacent camera or observer lost the original WORLD pose");
    cached.mutable_nodes().back().position.x=-29.f;
    check(!cached.borrowed() && cached.at(2).position.x==-29.f &&
          observed.at(2).position.x==27.f && poses.find(0,first)->back().position.x==27.f,
          "Writable IK leaked into an observed or presented bank");
    refused=false;
    try{(void)observed.at(3);}catch(const std::out_of_range&){refused=true;}
    check(refused,"Attachment read beyond its complete WORLD pose");
    std::vector<Transform> sampled(1);sampled.front().position.x=55.f;
    const auto* owned=sampled.data();
    poses.remember(1,first,LocalCompletedPose(std::move(sampled)));
    cached=poses.pose(1,first)->for_view(true);
    cached.mutable_nodes()[0].position.x=35.f;
    check(!cached.borrowed() && cached.nodes().data()!=owned,"Writable hierarchy aliased the camera cache");
    check(poses.find(0,first)->back().position.x==27.f && poses.find(3,first)->data()==owned &&
          poses.find(3,first)->front().position.x==55.f && poses.find(3,second)->back().position.x==-13.f,
          "Camera-local history changed an earlier camera or another salt");
    poses.remember(0,first,LocalCompletedPose(std::vector<Transform>{}));
    check(!lease.expired() && poses.find(0,first) && poses.find(0,first)->empty(),
          "Empty completion lost its identity or released another camera's lease");
    poses.remember(2,second,LocalCompletedPose(std::vector<Transform>{}));
    check(lease.expired(),"Completed WORLD bank survived its last borrowed row");
}
void local_model_consumers() {
    MultiplayerState current,shown;
    auto& p=shown.players[0];
    p.connected=true;p.source_unit=0x10001;p.source_weapon=0x20002;p.secondary_weapon.datum=0x30003;
    shown.players[1].connected=true;shown.players[1].dead=true;shown.players[1].source_previous_unit=0x40004;
    current.players[0].source_unit=0x50005;
    current.corpses.emplace_back().object=0x60006;
    current.world_weapons.emplace_back().handle=0x70007;
    LocalModelConsumers consumers(current,shown);
    for(const auto id:{0x10001u,0x20002u,0x30003u,0x40004u})
        check(consumers.nodes(id,true) && consumers.sections(id),"player lost completed model inputs");
    for(const auto id:{0x50005u,0x60006u,0x70007u})
        check(consumers.nodes(id,true) && !consumers.sections(id),"nonplayer WORLD node consumer lost");
    check(!consumers.nodes(0x80008,true) && !consumers.sections(0x80008) &&
          consumers.nodes(0x80008,false),"collector discarded a history update or copied an unused pose");
    check(consumers.sections(0x90002),"colliding owner filtered without full identity check");
    shown.players[0].source_weapon=0x10008;
    LocalModelConsumers replacement(current,shown);
    check(replacement.sections(0x10008) && !replacement.sections(0x20002),
          "corrected publication reused stale collector consumers");
}
void static_world_view() {
    LocalWorldView view;
    SourcePortalBsp portals;
    BspAtmosphere atmosphere;
    SourceBspAdmissionBsp geometry;
    BspFogSample fog;
    std::array<std::uint32_t,16> doors{};
    std::array<std::int16_t,4> rect{0,0,480,640};
    Vec3 eye{1,2,0};
    std::optional<float> foreground;
    const auto render=[&](bool retain=true) {
        view.prepare(retain,portals,atmosphere,geometry,fog,doors,eye,{1,0,0},{0,0,1},1.2f,foreground,
            rect,{20,30,460,610},1);
    };
    const auto& t=view.totals;
    view.prepare_visibility(true,portals,fog.cluster,doors,eye,{1,0,0},{0,0,1},1.2f,rect,{20,30,460,610},1);
    check(!t.views && !t.admissions && !t.foreground_views && t.visibility==1,
          "An effect command prepared display-only banks");
    render();render();
    check(t.views==2 && t.projections==1 && t.cameras==1 && t.visibility==1 && t.admissions==1,
        "unchanged camera rebuilt static view banks");
    RenderViewport viewport{11,12,960,540};
    const auto verify_banks=[&] {
        for(bool fp:{false,true}) {
            const auto expected=source_view_shader_bank(fp?view.camera.foreground:view.camera.world,1024.f,
                eye,viewport,fp);
            const auto& actual=view.effect_bank(viewport,fp);
            check(std::memcmp(actual.data(),expected.data(),sizeof(expected))==0,
                "World or foreground shader rows lost the submitting camera or viewport");
        }
    };
    verify_banks();verify_banks();
    const auto& shared=view.light_bank({12,11,552,971});
    const auto expected_light=source_view_shader_bank(view.camera.world,1024.f,eye,viewport,false);
    check(std::memcmp(shared.data(),expected_light.data(),sizeof(expected_light))==0,
          "BSP light constants differ from the signed camera rectangle");
    check(t.effect_banks==2,"unchanged effect banks rebuilt");
    viewport.left=13;verify_banks();
    check(t.effect_banks==4,"physical rectangle did not invalidate both effect banks");
    const Vec3 forward{1,0,0};
    check(view.locate(true,atmosphere,eye).cluster==-1,"outside-BSP location changed");
    view.sample_fog(true,atmosphere,eye,forward);
    view.fog_bank(eye,forward);
    const auto& sample=view.sample_fog(true,atmosphere,eye,forward);
    check(view.fog_bank(eye,forward)==bsp_fog_constants(sample,eye,forward) &&
        t.locations==1 && t.fog_samples==1 && t.fog_banks==1,"fog sample was not shared");
    view.sample_fog(true,atmosphere,eye,{0,1,0});
    check(t.locations==1 && t.fog_samples==2,"turning changed the camera leaf or kept stale fog");
    BspAtmosphere replacement;
    view.sample_fog(true,replacement,eye,forward);
    check(t.locations==2 && t.fog_samples==3,"another BSP reused the previous location");
    const auto full=view.shader_inputs(480);
    render();view.shader_inputs(480);
    check(t.shader_views==1 && full.lod.multipliers==source_shader_lod_view(0,480,480,false,false).multipliers,
        "ordinary model views did not share exact shader inputs");
    const auto scaled=view.shader_inputs(240);
    check(t.shader_views==2 && scaled.lod.multipliers==source_shader_lod_view(0,480,240,false,false).multipliers &&
        scaled.coverage.viewport_height_metric==source_shader_coverage_camera(view.camera.world,480,240).viewport_height_metric &&
        scaled.coverage.viewport_height_metric!=full.coverage.viewport_height_metric,"source height did not refresh shader inputs");
    doors[15]=0x80000000u;render();
    check(t.cameras==1 && t.visibility==2 && t.admissions==2,"portal bit did not invalidate visibility");
    fog.planar_datum=0x10001;render();
    view.shader_inputs(240);
    check(t.shader_views==2,"fog or portal change rebuilt camera shader inputs");
    check(t.visibility==2 && t.admissions==3,"fog identity did not invalidate BSP admission");
    eye.z=-0.f;render();
    view.sample_fog(true,replacement,eye,forward);
    check(t.locations==3 && t.fog_samples==4,"signed zero did not invalidate the camera leaf");
    verify_banks();
    check(t.effect_banks==6,"camera change did not invalidate both effect banks");
    view.shader_inputs(240);
    check(t.shader_views==3,"world camera change retained stale shader inputs");
    check(t.cameras==2 && t.visibility==3 && t.admissions==4 && t.projections==1,"lost exact pose bits");
    foreground=1.f;render();
    (void)view.shader_inputs(240);
    verify_banks();
    check(t.effect_banks==7,"first-person zoom invalidated the world effect bank");
    check(t.cameras==2 && t.visibility==3 && t.admissions==4 && t.shader_views==3 &&
        t.foreground_projections==1 && t.foreground_views==3 &&
        view.camera.foreground.projection!=view.camera.world.projection,
        "foreground FOV rebuilt the world or missed the foreground");
    eye.y+=.5f;render();
    check(t.cameras==3 && t.foreground_projections==1 && t.foreground_views==4,
        "camera motion repeated the foreground projection program");
    auto expected=view.camera.render_input;
    auto input=view.camera.input;input.projection_angle=*foreground;
    expected.projection_program=source_frustum_projection(input).projection_program;
    const auto constants=source_view_shader_constants(source_view_projection(expected),1024.f,true);
    check(std::equal(view.camera.foreground_constants.begin(),view.camera.foreground_constants.end(),constants.begin()),
        "moving foreground lost its new eye");
    foreground=1.2f;render();
    check(t.cameras==3 && t.foreground_projections==1 && view.camera.foreground.projection==view.camera.world.projection,
        "equal FOV did not use the current world projection");
    foreground=1.f;render();
    rect[3]=800;render();
    check(t.projections==2 && t.cameras==4 && t.admissions==6 && t.foreground_projections==2,
        "viewport did not invalidate camera");
    fog.cluster=0;
    bool rejected=false;
    try {render();} catch(const FormatError&) {rejected=true;}
    check(rejected,"invalid cluster reused prior portal visibility");
    fog.cluster=-1;render();
    check(t.visibility==6 && t.admissions==7,"failed portal build published partial data");
    render(false);
    check(t.projections==3 && t.cameras==5 && t.visibility==7 && t.admissions==8,"uncached view reused results");
    render();
    SourceBspResidentPlan owner{std::span<const Vertex>{}},other{std::span<const Vertex>{}};
    std::array<std::byte,0x4204> surfaces{};
    SourceBspShaderView shader{view.camera.world,view.admission,0,480,1,false,1.f,surfaces,480};
    view.select(owner,shader);view.select(owner,shader);
    check(t.selections==1,"unchanged shader plan rebuilt");
    surfaces.back()=std::byte{1};view.select(owner,shader);
    shader.detail_multiplier=1.125f;view.select(owner,shader);
    shader.view_modifier=true;view.select(owner,shader);
    shader.outer_top=10;view.select(owner,shader);
    shader.source_lod_height=240;view.select(owner,shader);
    shader.local_players=2;view.select(owner,shader);
    view.select(other,shader);
    check(t.selections==8,"BSP selection inputs did not invalidate the plan");
    const auto camera_copy=view.camera.world;
    SourceBspShaderView foreign{camera_copy,view.admission,10,480,2,true,1.125f,surfaces,240};
    view.select(other,foreign);view.select(other,foreign);view.select(other,shader);
    check(t.selections==11,"foreign projection borrowed the local plan");
    shader.breakable_visibility=std::span(surfaces).first(3);
    rejected=false;
    try {view.select(other,shader);} catch(const FormatError&) {rejected=true;}
    shader.breakable_visibility=surfaces;view.select(other,shader);
    doors[0]=4;render();view.select(other,shader);
    check(rejected && t.selections==13,"invalid breakable bank or changed portal retained a plan");
    other=SourceBspResidentPlan{std::span<const Vertex>{}};
    view.select(other,shader);
    check(t.selections==14,"replacement map inherited the old map's bindings");
    render(false);
    view.select(other,shader);view.select(other,shader);
    check(t.selections==16,"uncached selection retained a plan");
}
void snapshots() {
    MultiplayerState a,b;a.tick=10;b.tick=11;
    auto &p=a.players[0];p.connected=true;p.source_player=0x10000;p.source_unit=0x10001;
    p.position={0,2,4};p.yaw=3.1f;p.crouch=0;
    p.grenade_action.graph=1;p.grenade_action.clip=2;p.grenade_action.activity=3;
    p.grenade_action.animation_active=true;p.grenade_action.frame=4;
    b.players[0]=p;b.players[0].position={4,2,4};b.players[0].yaw=-3.1f;b.players[0].crouch=1;
    b.players[0].grenade_action.frame=5;b.players[0].health=.5f;
    a.world_weapons.push_back({0x20001,2,{0,0,0},{1,0,0},{0,0,1},6,12});
    b.world_weapons=a.world_weapons;b.world_weapons[0].position={8,0,0};b.world_weapons[0].loaded=3;
    a.weapon_projectiles.push_back({0x30002,3,{0,0,0},{},{1,0,0},{0,0,1}});
    b.weapon_projectiles=a.weapon_projectiles;b.weapon_projectiles[0].position={12,0,0};
    NativeGrenadeProjectile g;g.datum=0x40003;g.definition=4;g.type=0;g.position={0,0,0};
    a.grenade_projectiles.push_back(g);g.position={16,0,0};b.grenade_projectiles.push_back(g);
    MultiplayerState retained;
    LevelContent empty;
    SceneObjects scene(empty,0),replacement(empty,0);
    const auto compare_publication=[&](const MultiplayerState& to) {
        LocalRenderPublication published(a,to);
        check(!published.bound(scene),"new publication inherited a prior scene");
        struct Hud {
            unsigned calls{};
            const MultiplayerState* endpoint{};
            float last_time{};
            void animate(const MultiplayerState& state,unsigned,unsigned,int,unsigned,double seconds) {
                ++calls;endpoint=&state;last_time=float(seconds);
            }
        } first_hud,second_hud;
        check(published.animate_hud(first_hud,0,0) && !published.animate_hud(first_hud,0,0) &&
            first_hud.calls==1 && first_hud.endpoint==&to && first_hud.last_time==float(to.tick)*tick_seconds,
            "HUD animation did not consume the publication exactly once");
        check(published.animate_hud(first_hud,0,1) && published.animate_hud(second_hud,0,0) &&
            published.animate_hud(first_hud,1,0) && published.animate_hud(first_hud,0,0) &&
            first_hud.calls==4 && second_hud.calls==1,"HUD sample crossed a screen, player or owner");
        published.bind_scene(scene);
        check(published.bound(scene) && !published.bound(replacement),"scene lifetime crossed a world replacement");
        published.invalidate_scene();
        check(!published.bound(scene),"reset render owner kept a stale scene");
        check(published.animate_hud(first_hud,0,0),"reset graphics owner kept stale HUD constants");
        published.bind_scene(scene);
        for(const float fraction:{.5f,.1f,1.f,0.f,.99f,.75f}) {
            const auto old=retained.players[0].position;
            published.prepare(fraction);
            near(retained.players[0].position,old,"preparation modified an in-flight presentation");
            published.present(retained);
            check(published.bound(scene),"interpolation retired a live scene");
            const auto expected=multiplayer_presentation(a,to,fraction);
            const auto& actual=retained.players[0];const auto& want=expected.players[0];
            const auto command=LocalRenderPublication::command_player(a,to,0,fraction);
            near(command.position,want.position,"Command sampling changed the player root");
            check(command.source_player_camera.has_value()==want.source_player_camera.has_value() &&
                  command.source_unit==want.source_unit && command.grenade_action.frame==want.grenade_action.frame,
                  "Command sampling lost a player transition");
            check(retained.tick==to.tick && retained.variant_name==to.variant_name &&
                actual.source_unit==want.source_unit && actual.dead==want.dead &&
                actual.yaw==want.yaw && actual.crouch==want.crouch && actual.grenade_action.frame==want.grenade_action.frame,
                "published player retained an old sample");
            near(actual.position,want.position,"published player root drifted");
            if(want.source_player_camera)near(actual.source_player_camera.value().position,
                want.source_player_camera->position,"published camera lost its endpoint");
            check(retained.world_weapons.size()==to.world_weapons.size() &&
                retained.weapon_projectiles.size()==to.weapon_projectiles.size() &&
                retained.grenade_projectiles.size()==to.grenade_projectiles.size(),"publication retained a removed owner");
            for(unsigned i=0;i<to.world_weapons.size();++i) {
                const auto& item=retained.world_weapons[i];
                near(item.position,expected.world_weapons[i].position,"published weapon root drifted");
                near(item.forward,expected.world_weapons[i].forward,"published weapon basis drifted");
                check(item.loaded==to.world_weapons[i].loaded,"published weapon retained old discrete state");
            }
            if(!to.weapon_projectiles.empty())near(retained.weapon_projectiles[0].position,
                expected.weapon_projectiles[0].position,"published projectile drifted");
            if(!to.grenade_projectiles.empty())near(retained.grenade_projectiles[0].position,
                expected.grenade_projectiles[0].position,"published grenade drifted");
        }
    };
    compare_publication(b);
    auto changed=b;changed.variant_name="New publication";
    changed.world_weapons.push_back(b.world_weapons.front());
    changed.world_weapons.back().forward={0,1,0};changed.world_weapons.back().loaded=1;
    compare_publication(changed);
    changed.tick+=2;changed.players[0].source_player_camera.emplace();
    changed.players[0].source_player_camera->position={5,2,1};
    compare_publication(changed);
    for(unsigned i=0;i<=4;++i) {
        const float f=float(i)/4;const auto shown=multiplayer_presentation(a,b,f);
        near(shown.players[0].position,{float(i),2,4},"player missed fractional render sample");
        near(shown.world_weapons[0].position.x,float(i)*2,"dropped weapon missed fractional render sample");
        near(shown.weapon_projectiles[0].position.x,float(i)*3,"weapon projectile missed fractional render sample");
        near(shown.grenade_projectiles[0].position.x,float(i)*4,"grenade missed fractional render sample");
        near(shown.players[0].crouch,f,"crouch did not interpolate");
        near(shown.players[0].grenade_action.frame,4+f,"body throw animation did not interpolate");
        check(shown.tick==b.tick && shown.world_weapons[0].loaded==3 && shown.players[0].health==.5f,
            "presentation blended discrete gameplay state");
    }
    const auto half=multiplayer_presentation(a,b,.5f);
    near(std::abs(half.players[0].yaw),3.14159265f,"yaw took the long path across angle wrap");
    auto teleported=b;teleported.tick+=4;teleported.players[0].source_teleport_serial=3;
    for(float f:{0.f,.25f,.5f,.75f,1.f}) {
        const auto shown=multiplayer_presentation(a,teleported,f);
        near(shown.players[0].position,teleported.players[0].position,"Short teleport across lost snapshots blended its root");
        near(shown.players[0].yaw,teleported.players[0].yaw,"Teleport blended its exit heading");
    }
    check(a.players[0].position.x==0 && b.players[0].position.x==4 && a.world_weapons[0].loaded==6,
        "sampling changed authoritative endpoints");
    auto cut=b;cut.players[0].source_unit+=0x10000;cut.world_weapons[0].handle+=0x10000;
    cut.weapon_projectiles[0].datum+=0x10000;cut.grenade_projectiles[0].datum+=0x10000;
    const auto replaced=multiplayer_presentation(a,cut,0);
    compare_publication(cut);
    near(replaced.players[0].position,cut.players[0].position,"respawn retained previous unit root");
    near(replaced.world_weapons[0].position,cut.world_weapons[0].position,"recycled weapon blended");
    near(replaced.weapon_projectiles[0].position,cut.weapon_projectiles[0].position,"recycled projectile blended");
    near(replaced.grenade_projectiles[0].position,cut.grenade_projectiles[0].position,"recycled grenade blended");
    cut=b;cut.players[0].dead=true;cut.grenade_projectiles[0].parent=0x123;
    const auto dead=multiplayer_presentation(a,cut,0);
    compare_publication(cut);
    near(dead.players[0].position,cut.players[0].position,"death interpolated across visibility transition");
    near(dead.grenade_projectiles[0].position,cut.grenade_projectiles[0].position,"attachment interpolated across transition");
    cut=b;cut.world_weapons.clear();cut.weapon_projectiles.clear();cut.grenade_projectiles.clear();
    const auto gone=multiplayer_presentation(a,cut,.5f);
    compare_publication(cut);
    check(gone.world_weapons.empty() && gone.weapon_projectiles.empty() && gone.grenade_projectiles.empty(),
        "removed object remained in presentation");
    cut=b;cut.tick=a.tick;
    compare_publication(cut);
    near(multiplayer_presentation(a,cut,0).players[0].position,cut.players[0].position,"same tick acquired motion history");
}
void scene_history() {
    SceneObjects::Object o;o.handle=0x10002;o.created_tick=1;o.placement=3;
    SceneInterpolation history;history.reset(5,std::span{&o,1});
    o.position={4,2,0};o.rotation.x=3.14159265f;o.scale=2;history.capture(6,std::span{&o,1});
    const auto half=history.sample(o,.5f);
    near(half.position,{2,1,0},"scene root did not interpolate");near(half.scale,1.5f,"scene scale did not interpolate");
    near(length(half.basis[0]),1,"rotation interpolation shrank basis");
    near(dot(half.basis[0],half.basis[1]),0,"rotation interpolation sheared basis");
    const auto endpoint=history.sample(o,1);o.position={8,2,0};history.capture(7,std::span{&o,1});
    near(history.sample(o,0).position,endpoint.position,"scene tick boundary discontinuity");
    o.position={12,2,0};history.capture(8,std::span{&o,1});
    near(history.sample(o,.5f).position,{10,2,0},"multiple steps between draws retained stale endpoint");
    auto born=o;born.handle+=0x10000;near(history.sample(born,0).position,born.position,"scene lifetime salt ignored");
    born=o;born.bsp=2;near(history.sample(born,0).position,born.position,"scene BSP cut ignored");
    history.reset(8,std::span{&o,1});near(history.sample(o,0).position,o.position,"restore kept interpolation history");
    o.position.x=20;history.capture(12,std::span{&o,1});near(history.sample(o,0).position,o.position,"missing scene steps invented motion");
}
void body_lifecycle() {
    MultiplayerState before;before.tick=100;before.source_body_poses_authoritative=true;
    auto &player=before.players[0];player.connected=true;player.source_player=0x10000;
    player.source_unit=0x20001;player.source_weapon=0x30002;player.secondary_weapon.datum=0x30003;
    before.source_body_poses={{player.source_unit,{Transform{}}},{player.source_weapon,{Transform{}}},
        {player.secondary_weapon.datum,{Transform{}}}};
    const auto transition=[&](const MultiplayerState &old,const MultiplayerState &after,const char *message) {
        SourceWorldInterpolation history;
        capture_multiplayer_body_poses(history,old,old,true);
        capture_multiplayer_body_poses(history,old,after);
        for(float f:{0.f,.25f,.5f,.75f,1.f})for(const auto &pose:after.source_body_poses)
            near(history.sample(pose.object,f).front().position,pose.nodes.front().position,message);
    };
    auto seated=before;++seated.tick;seated.players[0].source_parent=0x40003;seated.players[0].source_seat=0;
    auto short_teleport=before;short_teleport.tick+=4;short_teleport.players[0].source_teleport_serial=2;
    for(auto &pose:short_teleport.source_body_poses)pose.nodes.front().position={1,2,0};
    transition(before,short_teleport,"Short teleport across packet loss retained body or carried-weapon history");
    seated.players[0].position={4,2,1};
    for(auto &pose:seated.source_body_poses)pose.nodes.front().position={4,2,1};
    transition(before,seated,"Vehicle entry retained the standing body or held weapon at the pre-entry position");
    auto exited=seated;++exited.tick;exited.players[0].source_parent=null_datum;exited.players[0].source_seat=-1;
    for(auto &pose:exited.source_body_poses)pose.nodes.front().position={5,3,0};
    transition(seated,exited,"Vehicle exit retained the attached body or held weapon pose");
    auto other_seat=seated;++other_seat.tick;other_seat.players[0].source_seat=1;other_seat.players[0].position={7,2,1};
    for(auto &pose:other_seat.source_body_poses)pose.nodes.front().position={7,2,1};
    transition(seated,other_seat,"Seat transfer blended through the previous seat body/weapon pose");
    near(multiplayer_presentation(seated,other_seat,0).players[0].position,other_seat.players[0].position,
        "Seat transfer retained its previous seat root");
    auto dead=before;++dead.tick;dead.players[0].dead=true;
    dead.players[0].source_previous_unit=player.source_unit;dead.players[0].source_unit=null_datum;
    dead.source_body_poses.resize(1);dead.source_body_poses.front().nodes.front().position={1,2,0};
    dead.corpses.emplace_back();dead.corpses.back().object=player.source_unit;
    transition(before,dead,"Death retained the standing pose instead of the completed corpse pose");
    auto seated_death=dead;seated_death.tick=seated.tick+1;
    transition(seated,seated_death,"Seated death retained the old attached body pose");
    auto respawn=dead;++respawn.tick;respawn.players[0].dead=false;respawn.players[0].source_unit=0x30001;
    respawn.source_body_poses.front().nodes.front().position={3,2,0};
    respawn.source_body_poses.push_back({respawn.players[0].source_unit,{Transform{}}});
    respawn.source_body_poses.back().nodes.front().position={10,2,0};
    SourceWorldInterpolation history;capture_multiplayer_body_poses(history,dead,dead,true);
    capture_multiplayer_body_poses(history,dead,respawn);
    near(history.sample(player.source_unit,.5f).front().position,{2,2,0},"Respawn froze the retained corpse's motion");
    near(history.sample(respawn.players[0].source_unit,0).front().position,{10,2,0},"Respawn retained the old live model");
    auto moving=seated;++moving.tick;
    for(auto &pose:moving.source_body_poses)pose.nodes.front().position={6,2,1};
    capture_multiplayer_body_poses(history,seated,seated,true);capture_multiplayer_body_poses(history,seated,moving);
    near(history.sample(player.source_unit,.5f).front().position,{5,2,1},"Ordinary seated movement stopped interpolating");
    auto world_before=before,world_seated=seated;
    world_before.source_body_poses.push_back({0x40003,{Transform{}}});
    world_seated.source_body_poses.push_back({0x40003,{Transform{}}});
    world_seated.source_body_poses.back().nodes.front().position={2,0,0};
    capture_multiplayer_body_poses(history,world_before,world_before,true);
    capture_multiplayer_body_poses(history,world_before,world_seated);
    near(history.sample(0x40003,.5f).front().position,{1,0,0},"Player entry discarded the vehicle's independent motion history");
    auto teleported=before;++teleported.tick;teleported.players[0].position={20,0,0};
    for(auto &pose:teleported.source_body_poses)pose.nodes.front().position={20,0,0};
    transition(before,teleported,"Teleport blended the old body/weapon across the map");
}
void same_tick_refresh() {
    SceneObjects::Object object;object.handle=0x10001;object.created_tick=1;object.placement=2;
    SceneInterpolation scene;scene.reset(9,std::span(&object,1));
    object.position={2,0,0};scene.capture(10,std::span(&object,1));
    auto joined=object;joined.handle=0x20002;joined.position={4,0,0};
    auto rows=std::array{object,joined};scene.refresh(10,rows);
    near(scene.sample(object,.5f).position,{1,0,0},"Same-tick scene join erased a surviving motion endpoint");
    near(scene.sample(joined,0).position,joined.position,"Same-tick scene join invented an earlier owner");
    scene.refresh(10,std::span(&joined,1));scene.refresh(10,rows);
    near(scene.sample(object,0).position,object.position,"Removed scene owner reacquired old history within one tick");
    bool rejected=false;try{scene.refresh(11,rows);}catch(const FormatError&){rejected=true;}
    check(rejected,"Scene refresh advanced its completed clock");

    MultiplayerState before;before.tick=9;before.source_body_poses_authoritative=true;
    before.players[0].connected=true;before.players[0].source_player=0x30001;before.players[0].source_unit=0x40002;
    SourceWorldPose pose;pose.object=0x40002;pose.nodes.resize(1);before.source_body_poses.push_back(pose);
    auto current=before;++current.tick;current.source_body_poses[0].nodes[0].position={2,0,0};
    SourceWorldInterpolation history;capture_multiplayer_body_poses(history,before,before,true);
    capture_multiplayer_body_poses(history,before,current);
    auto extra=pose;extra.object=0x50003;extra.nodes[0].position={4,0,0};current.source_body_poses.push_back(extra);
    refresh_multiplayer_body_poses(history,before,current);
    near(history.sample(pose.object,.5f)[0].position,{1,0,0},"Same-tick body join erased a surviving skin endpoint");
    near(history.sample(extra.object,0)[0].position,{4,0,0},"Same-tick body join invented skin history");
    current.players[0].source_parent=0x60004;refresh_multiplayer_body_poses(history,before,current);
    near(history.sample(pose.object,0)[0].position,{2,0,0},"Same-tick attachment blended an obsolete pose owner");
    history.refresh(10,std::span(&extra,1));history.refresh(10,current.source_body_poses);
    near(history.sample(pose.object,0)[0].position,{2,0,0},"Readded same-tick body revived retired history");
    for(auto bad:{9u,11u}){rejected=false;try{history.refresh(bad,current.source_body_poses);}catch(const FormatError&){rejected=true;}
        check(rejected,"Body refresh admitted a different completed tick");}
    auto duplicate=current.source_body_poses;duplicate.push_back(duplicate.front());
    rejected=false;try{history.refresh(10,duplicate);}catch(const FormatError&){rejected=true;}
    check(rejected,"Body refresh admitted duplicate full identities");
    current.tick=11;current.source_body_poses[0].nodes[0].position={3,0,0};history.capture(11,current.source_body_poses);
    near(history.sample(pose.object,0)[0].position,{2,0,0},"Next body tick lost its refreshed endpoint");
}
void particles_and_phase() {
    ParticleSimulationState a,b;a.salt=b.salt=5;a.position={0,0,0};b.position={4,0,0};
    a.velocity={120,0,0};b.velocity={-120,0,0};a.age=.2f;b.age=.4f;a.phase=1;b.phase=2;
    const auto p=particle_presentation(&a,b,.5f);
    near(p.position,{2,0,0},"particle extrapolated past a collision");near(p.age,.3f,"particle age was not sampled");
    near(p.phase,1.5f,"particle phase was not sampled");
    b.salt++;near(particle_presentation(&a,b,0).position,b.position,"recycled particle blended");
    near(particle_presentation(nullptr,b,0).position,b.position,"new particle invented a previous position");
    RenderModel model;ModelBone root,child;root.name=1;child.name=2;child.parent=0;
    child.bind.translation={1,0,0};model.bones={root,child};
    AnimationClip clip;clip.frame_count=2;clip.nodes={1,2};clip.parents={-1,0};
    clip.components={1,0};clip.frames.resize(4);clip.channels.resize(2);
    clip.channels[0][0].times={0,1};clip.channels[0][0].keys={{{0,0,0,1}},{{0,0,1,0}}};
    const Transform frame;
    const auto nodes=pose_model_nodes_world_between_frames(model,frame,clip,{1,0,.5f});
    near(length(nodes[1].position-nodes[0].position),1,"interpolation shortened a child bone across loop wrap");
    near(std::abs(nodes[1].position.y),1,"loop pose held the final key instead of moving between completed poses");
    for(unsigned endpoint=0;endpoint<=1;++endpoint) {
        const auto actual=pose_model_nodes_world_between_frames(model,frame,clip,{1,0,float(endpoint)});
        const auto expected=pose_model_nodes_world_frame(model,frame,&clip,float(1-endpoint));
        check(actual.size()==expected.size(),"pose interpolation changed node inventory");
        for(unsigned n=0;n<actual.size();++n)
            check(std::bit_cast<std::array<std::uint32_t,13>>(actual[n])==
                  std::bit_cast<std::array<std::uint32_t,13>>(expected[n]),"pose endpoint changed original node words");
    }
}
void completed_model_animations() {
    RenderModel model;model.bones.resize(3);
    model.bones[1].parent=0;model.bones[2].parent=1;
    Transform first,last;last.position={2,0,0};
    last.basis={Vec3{0,1,0},Vec3{-1,0,0},Vec3{0,0,1}};
    Transform child;child.position={1,0,0};
    const std::vector<Transform> a{first,compose_transform(first,child),
        compose_transform(compose_transform(first,child),child)};
    const std::vector<Transform> b{last,compose_transform(last,child),
        compose_transform(compose_transform(last,child),child)};
    ModelNodeInterpolation history;history.capture(10,a);history.capture(11,b);
    const auto words=[](const Transform &t){return std::bit_cast<std::array<std::uint32_t,13>>(t);};
    for(unsigned hz:{60u,120u,144u,240u}) {
        std::set<std::array<std::uint32_t,13>> samples;
        for(unsigned frame=0;frame<=hz;++frame) {
            const float f=float(frame)/hz;
            const auto nodes=history.sample(model,f);
            near(nodes[0].position.x,2*f,"completed source pose snapped between ticks");
            near(length(nodes[1].position-nodes[0].position),1,"completed pose shortened a child bone");
            near(length(nodes[2].position-nodes[1].position),1,"completed pose shortened a grandchild bone");
            samples.insert(words(nodes[0]));
        }
        check(samples.size()==hz+1,"high-refresh samples did not produce distinct poses");
        // One second of actual 30 Hz updates and this render cadence. History
        // must survive frames with no game step and exact tick boundaries.
        ModelNodeInterpolation timed;timed.capture(0,a);unsigned tick{},fractional{};
        std::set<float> positions;
        for(unsigned frame=0;frame<=hz;++frame) {
            const auto completed=frame*30/hz;
            const float f=float(frame*30%hz)/hz;
            while(tick<completed) {
                ++tick;auto next=a;for(auto &node:next)node.position.x+=2*tick;
                timed.capture(tick,next);
            }
            const auto nodes=timed.sample(model,f);
            const float expected=completed?2*(float(completed-1)+f):0;
            near(nodes[0].position.x,expected,"30 Hz history skipped a high-refresh render fraction");
            near(length(nodes[1].position-nodes[0].position),1,"High-refresh bone hierarchy changed length");
            positions.insert(nodes[0].position.x);fractional+=completed && f>0;
        }
        check(fractional>10 && positions.size()>hz-10,"High-refresh render clock stayed on whole source ticks");
    }
    for(unsigned n=0;n<a.size();++n) {
        check(words(history.sample(model,0)[n])==words(a[n]),"completed pose changed previous endpoint words");
        check(words(history.sample(model,1)[n])==words(b[n]),"completed pose changed current endpoint words");
    }
    // Multiple views/frames in one game tick must not turn current into previous.
    history.capture(11,b);near(history.sample(model,.5f)[0].position.x,1,"same-tick render destroyed pose history");
    history.capture(12,a);near(history.sample(model,0)[0].position,b[0].position,"completed pose broke tick continuity");
    history.capture(14,b);near(history.sample(model,0)[0].position,b[0].position,"missing ticks invented completed poses");
    history.capture(3,a);check(!history.paired(),"checkpoint rewind retained future animation");
    history.capture(4,a);
    for(float f:{.125f,.5f,.875f})for(unsigned n=0;n<a.size();++n)
        check(words(history.sample(model,f)[n])==words(a[n]),"Stationary source idle acquired interpolation jitter");
    // Camera movement is immediate; both arms and weapon remain camera-relative.
    const auto camera_a=camera_transform({4,5,6},{1,0,0},{0,0,1});
    const auto camera_b=camera_transform({20,30,40},{0,1,0},{0,0,1});
    auto fp_a=a,fp_b=b;
    for(auto &node:fp_a)node=compose_transform(camera_a,node);
    for(auto &node:fp_b)node=compose_transform(camera_b,node);
    ModelNodeInterpolation fp;fp.capture(20,fp_a,camera_a);fp.capture(21,fp_b,camera_b);
    const auto half=fp.sample(model,.5f,camera_b);
    const auto relative=compose_transform(inverse_transform(camera_b),half[0]);
    near(relative.position,{1,0,0},"FP interpolation lagged behind the current camera");
    for(unsigned n=0;n<b.size();++n)
        check(words(fp.sample(model,1,camera_b)[n])==words(fp_b[n]),"FP current source endpoint changed words");
    RenderModel held;held.bones.resize(1);Transform grip;grip.position={.3f,0,0};
    const std::array held_a{compose_transform(first,grip)},held_b{compose_transform(last,grip)};
    ModelNodeInterpolation attached;attached.capture(30,held_a,first);attached.capture(31,held_b,last);
    for(float f:{0.f,.25f,.5f,.75f,1.f}) {
        const auto hand=render_transform(first,last,f);
        const auto gun=attached.sample(held,f,hand);
        near(compose_transform(inverse_transform(hand),gun.front()).position,grip.position,
            "Held weapon drifted out of the interpolated hand marker");
    }
    for(float bad:{-1.f,2.f,std::numeric_limits<float>::quiet_NaN()}) {
        bool rejected=false;try{fp.sample(model,bad,camera_b);}catch(const FormatError&){rejected=true;}
        check(rejected,"completed pose admitted an invalid fraction");
    }
}
}
int main(){try{
    local_clock();
    reference_audio_clock();
    local_geometry_schedule();
    local_texture_schedule();
    local_texture_partition_ownership();
    local_transparent_storage();
    local_particle_commands();
    weather_random_feedback();
    local_cluster_evidence();
    local_display_feedback();
    local_scene_bindings();
    local_scene_projection();
    local_scene_slot_runs();
    local_particle_visibility();
    local_completed_poses();
    local_model_consumers();
    static_world_view();
    snapshots();scene_history();body_lifecycle();same_tick_refresh();particles_and_phase();completed_model_animations();
    for(float bad:{-1.f,2.f,std::numeric_limits<float>::quiet_NaN()}) {
        bool rejected=false;try{multiplayer_presentation({}, {},bad);}catch(const FormatError&){rejected=true;}
        check(rejected,"invalid fraction was admitted");
    }
    std::cout<<"PASS world interpolation, vehicle entry/exit/seat transfer, death, respawn and retained corpse motion\n";
}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}}
