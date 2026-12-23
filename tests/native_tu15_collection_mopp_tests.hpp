#pragma once
#include "native_tu15_collection_segments_tests.hpp"
#include "physics/runtime/native_tu15_mopp_aabb_traversal.hpp"

namespace collection_mopp_tests {
using namespace collection_segment_tests;
namespace traversal=native_mopp_aabb_abi_detail;
constexpr Word program=stack+0x1200u,cache=stack+0x600u,variables=stack+0x700u,header=stack+0x800u;
struct Query : Seed {
    unsigned scales{};
    explicit Query(unsigned i):Seed(i) {
        std::mt19937 random(0x309940u+i);
        abi.gp[1]=cache;
        put(abi.gp[4],0x63000000u);argument(0,variables);argument(1,program);
        put(cache,header);put(header,output);put(header+4,0);put(header+8,0x80000010u);
        for(unsigned axis=0;axis<3;++axis) {
            put(variables+axis*4,1024);put(variables+16+axis*4,Word(-128));
        }
        auto at=program-stack;
        const auto append=[&](Word b){data.at(at++)=std::byte(b);};
        const Word delta=1+4u*(1u+i%7u);
        switch(i%4u) {
        case 0:append(0x10);append(64);append(192);append(delta);break;
        case 1:append(0x13);append(64);append(192);append(delta);break;
        case 2:append(0x20);append(128);append(delta);break;
        case 3:append(0x23);append(64);append(192);append(0);append(0);append(0);append(delta);break;
        }
        for(unsigned branch=0;branch<2;++branch) {
            for(unsigned n=0;n<1u+i%7u;++n) {
                append(1+(i+n+branch)%4u);
                for(unsigned axis=0;axis<3;++axis)append(random());
                ++scales;
            }
            append(0x30u+random()%32u);
        }
    }
};
struct Stop {};
struct Result {
    Registers final;
    std::vector<Registers> entries;
    std::vector<Word> pcs;
    bool stopped{};
};
Result run(Fixture &f,const Seed &seed,bool interrupt) {
    physics_step_detail::FpScope env(*seed.abi.floating_point);
    Result result{};
    std::function<void(State &,Word,Word,bool)> child;
    child=[&](State &s,Word target,Word,bool tail) {
        check(target==0x309940u && !tail,"unexpected MOPP child");
        result.entries.push_back(Registers::capture(s));result.pcs.push_back(f.cursor);
        if(interrupt)throw Stop{};
        check(traversal::bridge(s,child),"MOPP child refused");
    };
    try{check(traversal::bridge(f.state,child),"MOPP root refused");}
    catch(const Stop &){result.stopped=true;}
    result.final=Registers::capture(f.state);
    return result;
}
void compare(const Query &seed,bool control,Scope::Access access,bool interrupt=false) {
    Fixture a(seed),b(seed);
    const auto expected=run(a,seed,interrupt);
    Scope active(b.bank,b.serial,b.services,b.receipts,access);
    OrdinaryStores callbacks(b);
    const auto actual=run(b,seed,interrupt);
    check(expected.entries.size()==1 && expected.stopped==interrupt,"recursive MOPP fixture missed branch");
    check(expected.stopped==actual.stopped && expected.pcs==actual.pcs &&
          expected.entries.front().same(actual.entries.front()),"MOPP child ABI differs");
    check(expected.final.same(actual.final) && a.cursor==b.cursor,"MOPP return ABI differs");
    check(a.serial.load()==b.serial.load(),"MOPP write serial differs");
    const auto ordinary=(interrupt?0u:4u)+(actual.pcs[0]==0x309bf9u?2u:0u);
    check(callbacks.count==(control?b.serial.load():ordinary),"MOPP ordinary store count differs");
    check(std::ranges::equal(a.bank.view(stack,seed.data.size()),b.bank.view(stack,seed.data.size())),
          "MOPP stack or output differs");
    if(!control)check(b.receipts.checks==(interrupt?2u:seed.scales+3u),"MOPP test missed a direct block");
}
// The live World owner is the only path allowed to supply a native self
// call. The routed case above intentionally observes the child boundary.
Query world_query(unsigned i,unsigned variant) {
    Query seed(i);
    const Word local=seed.abi.gp[4]-72u-84u;
    const auto op=seed.data[program-stack];
    const auto start=program-stack+(op==std::byte{0x20}?3:op==std::byte{0x23}?7:4);
    switch(variant) {
    case 1: seed.data[start]=std::byte{0};break; // immediate return
    case 2:
    case 8: { // The child or grandchild replaces the first child's saved EBP.
        constexpr Word second=stack+0x1600u;
        std::memcpy(seed.data.data()+(second-stack),seed.data.data()+(cache-stack),64);
        seed.put(second,second+64u);seed.put(second+64u,output+128u);
        seed.put(second+68u,0);seed.put(second+72u,16);
        if(variant==8) {
            seed.data[start]=std::byte{0x20};seed.data[start+1]=std::byte{128};
            seed.data[start+2]=std::byte{1};seed.data[start+3]=std::byte{0x31};
            seed.data[start+4]=std::byte{0};
        } else seed.data[start]=std::byte{0x31};
        seed.put(variables+0x2cu,second-1u);
        seed.put(header,local+8u);break;
    }
    case 3: // The old count must be read again after the key store.
        seed.data[start]=std::byte{0x31};seed.put(variables+0x2cu,0);
        seed.put(header,header+4u);break;
    case 4: // Empty left branch.
    case 9: // Both branches append keys.
    case 10: // Grandchild spans a page boundary.
    case 11: // Adjacent frames on different pages.
        if(variant==10 || variant==11) {
            seed.abi.gp[4]=stack+4096u+72u+84u+(variant==10?40u:0u);
            seed.put(seed.abi.gp[4],0x63000000u);
            seed.argument(0,variables);seed.argument(1,program);
        }
        seed.data[start]=std::byte{0x20};seed.data[start+1]=std::byte{128};
        seed.data[start+2]=std::byte{1};seed.data[start+3]=variant==4?std::byte{0}:std::byte{0x31};
        if(seed.scales==2)seed.data[start+4]=std::byte{0x31};
        else {
            seed.data[start+4]=std::byte{0x51};seed.data[start+5]=std::byte{0x12};
            seed.data[start+6]=std::byte{0x34};
        }
        break;
    }
    return seed;
}
void compare_world(unsigned i,Scope::Access access,bool control,unsigned variant) {
    const auto seed=world_query(i,variant);
    const auto op=seed.data[program-stack];
    const Word local=seed.abi.gp[4]-72u-84u;
    Fixture a(seed),b(seed);
    const auto expected=run(a,seed,false);
    if(variant==5)b.receipts.anchor=local+8u;
    if(variant==6)b.receipts.anchor=local+80u;
    if(variant==7)b.receipts.anchor=output;
    Scope active(b.bank,b.serial,b.services,b.receipts,access,Scope::TraversalCalls::world);
    OrdinaryStores callbacks(b);
    const auto actual=run(b,seed,false);
    check(expected.entries.size()==(variant==4 || variant>=8?2u:1u),"MOPP child test missed a split");
    const bool routed=control || variant==5 || variant==6;
    check(actual.entries.size()==(routed?expected.entries.size():0u),"unexpected MOPP self-call route");
    if(variant==8)
        check(b.bank.view(stack+0x1600u+68u,1).front()==std::byte{1},"MOPP ignored the replaced saved EBP");
    if(routed)check(expected.pcs==actual.pcs && expected.entries.front().same(actual.entries.front()),
                    "MOPP fallback changed argument state");
    check(expected.final.same(actual.final) && a.cursor==b.cursor,"MOPP native child return differs");
    check(a.serial.load()==b.serial.load(),"MOPP native child store count differs");
    check(std::ranges::equal(a.bank.view(stack,seed.data.size()),b.bank.view(stack,seed.data.size())),
          "MOPP native child stack or key differs");
    if(!routed && !variant)
        check(callbacks.count==(op==std::byte{0x23}?4u:2u),"MOPP leaf missed its native return");
}
void world_interruptions(Scope::Access access) {
    const auto seed=world_query(0,0);
    Fixture full(seed);
    check(!run(full,seed,false).stopped,"MOPP trace stopped before the final leaf");
    for(const bool guard:{false,true})for(unsigned stop=1;stop<=full.serial.load();++stop) {
        Fixture a(seed),b(seed);
        const auto observe=[&](Fixture &f) {
            unsigned writes{};
            const auto stop_here=[&](auto,auto){if(++writes==stop)throw Stop{};};
            if(guard)source_runtime_register_write_guard(f.bank,&writes,stop_here);
            else source_runtime_register_write_observer(f.bank,&writes,stop_here);
            const auto result=run(f,seed,false);
            if(guard)source_runtime_unregister_write_guard(f.bank,&writes);
            else source_runtime_unregister_write_observer(f.bank,&writes);
            return result;
        };
        const auto original=observe(a);
        Scope active(b.bank,b.serial,b.services,b.receipts,access,Scope::TraversalCalls::world);
        const auto native=observe(b);
        check(original.stopped && native.stopped && original.final.same(native.final) &&
              original.pcs==native.pcs && a.cursor==b.cursor,"MOPP interruption changed visible state");
        check(a.serial.load()==b.serial.load() &&
              std::ranges::equal(a.bank.view(stack,seed.data.size()),b.bank.view(stack,seed.data.size())),
              "MOPP interruption changed the write prefix");
    }
}
void child_pages(Scope::Access access) {
    Query seed{0u};
    Fixture f(seed);
    Scope scope(f.bank,f.serial,f.services,f.receipts,access,Scope::TraversalCalls::world);
    const auto code=f.bank.view(program,1u).data();
    const auto pages=f.bank.view(stack,8192u).data();
    for(Word low=1;low<84u;++low) {
        const Word at=stack+4096u-low;
        const auto *bytes=pages+4096u-low;
        const auto usable=[&](const void *p,const void *q) {
            return native_collection_mopp::child_frame(f.bank,at,p,1,q,1);
        };
        check(usable(code,&f.cursor),"MOPP lost a writable child stack");
        check(!usable(bytes,&f.cursor) && !usable(bytes+low,&f.cursor) &&
              !usable(code,bytes+low-1u) && !usable(code,bytes+83u),
              "MOPP child aliased its cursor or code");
    }
    using Access=SourceRuntimeMemory::Access;
    constexpr Word end=0x61001000u;
    f.bank.mount(end-4096u,std::vector<std::byte>(4096),Access::ReadWrite,"child lower");
    f.state.gp[4]=end+40u;
    const auto serial=f.serial.load();
    const auto pc=f.cursor;
    native_collection_mopp::Child child{};
    const auto refused=[&] {
        return !native_collection_mopp::prepare_child(f.state,scope,program,0x309b0eu,child) &&
               f.serial.load()==serial && f.cursor==pc;
    };
    check(refused(),"MOPP admitted an absent upper page");
    f.bank.mount(end,std::vector<std::byte>(4096),Access::ReadOnly,"child constant");
    check(refused(),"MOPP admitted a read-only upper page");
    f.bank.release(end);
    f.bank.mount(end,std::vector<std::byte>(4096),Access::ReadWrite,"child upper");
    f.receipts.anchor=end+36u;
    check(refused(),"MOPP ignored an upper page receipt");
    f.receipts.anchor=0;
    unsigned calls{};
    source_runtime_register_write_guard(f.bank,&calls,[&](auto,auto){++calls;});
    check(refused() && !calls,"MOPP bypassed a cross-page write guard");
    source_runtime_unregister_write_guard(f.bank,&calls);
}
void safety(Scope::Access access) {
    Query seed{1u};Fixture f(seed),foreign(seed);
    const auto current=[&]{return Scope::for_child(f.state,Scope::Access::traversal);};
    check(!current(),"MOPP entered without a live owner");
    Scope active(f.bank,f.serial,f.services,f.receipts,access);
    check(current()==&active && !Scope::for_child(foreign.state,Scope::Access::traversal),
          "MOPP accepted the wrong owner");
    f.trace=true;check(!current(),"MOPP bypassed instruction trace");f.trace=false;
    f.observer=[](const auto &){};
    check(!current(),"MOPP bypassed observer");f.observer={};
    f.state.selected_observation_pcs=false;
    check(!current(),"MOPP accepted canonical PCs");f.state.selected_observation_pcs=true;
    try {
        Scope nested(f.bank,f.serial,f.services,f.receipts,Scope::Access::traversal);
        check(current()==&nested && !Scope::for_child(f.state),"vehicle scope admitted a segment owner");
        throw Stop{};
    } catch(const Stop &) {}
    check(current()==&active && bool(Scope::for_child(f.state))==(access==Scope::Access::collection),
          "MOPP scope lost its parent during unwind");
    const auto reg=Registers::capture(f.state);
    f.receipts.anchor=f.state.gp[4]-0x48u;
    check(!native_collection_mopp::enter(f.state,active),"MOPP entered protected save area");
    f.receipts.anchor=0;
    native_collection_mopp::Child child{};
    check(!native_collection_mopp::prepare_child(f.state,active,stack+0x2000u,0x309b0eu,child) &&
          !native_collection_mopp::prepare_child(f.state,active,f.state.gp[4]-4u,0x309b0eu,child),
          "MOPP accepted a missing or stack-aliased child opcode");
    unsigned calls{};
    source_runtime_register_write_guard(f.bank,&calls,[&](auto,auto){++calls;});
    check(!native_collection_mopp::enter(f.state,active) && !calls,"MOPP bypassed write guard");
    check(!native_collection_mopp::prepare_child(f.state,active,program,0x309b0eu,child) && !calls,
          "MOPP bypassed child guard");
    source_runtime_unregister_write_guard(f.bank,&calls);
    const auto sp=f.state.gp[4]-0x48u;
    native_mopp_aabb_detail::Progress p{};
    p.variables=variables;p.cache=cache;p.opcode=1;p.program=program;
    native_collection_mopp::Scale q;
    const auto allowed=[&]{return native_collection_mopp::bind_scale(f.bank,p,sp,&f.cursor,q);};
    check(allowed(),"MOPP scale unexpectedly refused valid input");
    p.variables=sp+0x10u;check(allowed(),"MOPP rejected in-place scale");
    p.variables+=4u;check(!allowed(),"MOPP accepted partially overlapping transform");
    p.variables=variables;p.cache=sp;check(!allowed(),"MOPP accepted bounds alias");
    p.cache=cache;p.program=sp+0x10u;check(!allowed(),"MOPP accepted program alias");
    p.program=0xffffffffu;check(!allowed(),"MOPP accepted wrapped program");
    p.program=stack+0xffeu;check(allowed(),"MOPP refused ordinary crossing scale bytes");
    SourceRuntimeMemory split;
    split.mount(stack,std::span(seed.data).first(4096),SourceRuntimeMemory::Access::ReadWrite,"first half");
    split.mount(stack+4096,std::span(seed.data).last(4096),SourceRuntimeMemory::Access::ReadWrite,"second half");
    check(!native_collection_mopp::bind_scale(split,p,sp,&f.cursor,q),"MOPP accepted split scale operands");
    check(!f.serial.load() && !f.cursor && reg.same(Registers::capture(f.state)),
          "MOPP refusal changed owner");
}
void verify() {
    const auto *ref=std::getenv("HALO2_REFERENCE_WRITE_DISPATCH");
    const bool control=native_collection_mopp::reference() || traversal::reference_read_scope() || (ref && *ref);
    const auto count=control?64u:1024u;
    for(const auto access:{Scope::Access::collection,Scope::Access::traversal}) {
        for(unsigned i=0;i<count;++i) {
            try{const Query q{i};compare(q,control,access);if(i<64u)compare(q,control,access,true);}
            catch(const std::exception &e){throw std::runtime_error("MOPP "+std::to_string(i)+" "+e.what());}
        }
        safety(access);
        child_pages(access);
        world_interruptions(access);
        const bool routed=control || native_collection_mopp::reference_children() ||
            !traversal::retained_world_self_call(Fixture(Query(0)).state,0x309940u,0x306009u,false);
        for(unsigned i=0;i<384;++i) {
            try{compare_world(i,access,routed,(i/4u)%12u);}
            catch(const std::exception &e){throw std::runtime_error("MOPP native child "+std::to_string(i)+" "+e.what());}
        }
    }
    std::cout<<"PASS 309940 768 nested World queries with register, alias, page and callback checks\n";
    std::cout<<"PASS 309940 "<<2u*count<<" "<<(control?"control":"direct")
             <<" recursive queries, 2 scopes, 4 split families, 128 interrupted calls\n";
}
} // namespace collection_mopp_tests
