// Exercise the private production BF0C0 arithmetic with both storage paths.
#include "gameplay/objects/native_object_factory_nodebuild_tu15.cpp"
#include "gameplay/multiplayer/world_node_bank.hpp"
#include "rendering/shadows/presented_node_claim.hpp"
#include "physics/runtime/native_tu15_frame_node_chain_kernel.hpp"
#include "halo2/detail/source_runtime_excluded_writes.hpp"
#include "halo2/detail/source_runtime_dirty_pages.hpp"
#include "halo2/detail/source_runtime_physical_guard.hpp"
#include "halo2/source_runtime_host_physical_memory.hpp"
#include "native_tu15_frame_palette_fixture.hpp"
#include <cerrno>
#include <future>
#include <iostream>
#include <optional>
#include <random>
#include <string_view>

// The BFF20 check links just its real owner and the source memory bank.
// Stop at the first map service so connected objects must retain the
// original ordered writes before this callback.
namespace halo2::native_object_factory_tu15 {
void object_disconnect_from_map(SourcePhysicsContactMemory&,std::uint32_t,PlacementFp&) {throw 301u;}
void object_reconnect_to_map(SourcePhysicsContactMemory&,std::uint32_t,std::uint32_t,PlacementFp&) {throw 302u;}
}

namespace {
using namespace halo2;
namespace factory=halo2::native_object_factory_tu15;
namespace chain=halo2::native_frame_nodes;
using Fields=halo2::detail::SourceRuntimeRenderFields;
using Bank=SourceRuntimeMemory;
using Word=std::uint32_t;
using Serial=SourceRuntimeWriteSerial;
constexpr Word base=0x560000,model=base+0xd400,records=base+0x7000;
enum class Scenario {
    ordinary, missing_byte, observer, guard, watched, uninitialized,
    output_alias, parent, record_end, count, unmapped, self, end
};

void require(bool condition,const char *reason) {
    if(!condition)throw std::runtime_error(reason);
}

struct MeasuredBuild {
    factory::Frame& frame;
    unsigned stores{},direct{};
    static const chain::Build emit;
    void verify(bool emitted)const {
        const bool reference=std::getenv("HALO2_REFERENCE_DIRECT_PLACEMENT_MATRICES");
        require(direct==unsigned(emitted && !reference) && stores==unsigned(emitted && reference),
            "Private matrix publication reached an unexpected writer");
    }
};

const chain::Build MeasuredBuild::emit{
    [](void* context,const chain::Chain& c,const chain::Views& views,SourceRuntimeNativeWriteWindow& window) {
        auto& probe=*static_cast<MeasuredBuild*>(context);
        ++probe.stores;
        factory::build_children.stores(&probe.frame,c,views,window);
    },
    [](void* context,const chain::Chain& c,const chain::Views& views,std::span<std::byte> output) noexcept {
        auto& probe=*static_cast<MeasuredBuild*>(context);
        if(output.data()!=views.matrices.data() || output.size()!=c.count*sizeof(chain::Matrix))
            std::terminate();
        ++probe.direct;
        return factory::build_children.direct(&probe.frame,c,views,output);
    }
};

// Independently run 144CF0 and 145560 on observable memory. Compare the
// private writer's individual stores as well as the final 52-byte products.
struct ChainTrace final : SourcePhysicsContactMemory {
    static constexpr Word start=0x56e400u,nodes=start+3,orientations=start+0x301u,count=7;
    static constexpr Word size=count*sizeof(chain::Matrix);
    struct Store {
        Word address,width;
        std::uint64_t value;
        bool operator==(const Store&) const=default;
    };
    std::array<std::byte,1280> bytes{};
    std::array<Store,20*(count-1)> stores{};
    unsigned used{},fault{};
    void read(Word at,std::span<std::byte> out) const override {
        if(out.size()>bytes.size() || at-start>bytes.size()-out.size())
            throw std::runtime_error("Unexpected scalar node read");
        std::memcpy(out.data(),bytes.data()+(at-start),out.size());
    }
    void write(Word at,std::span<const std::byte> in) override {
        if((in.size()!=4 && in.size()!=8) || at<nodes || std::uint64_t(at)+in.size()>nodes+size ||
            used>=stores.size())
            throw std::runtime_error("Unexpected node store");
        auto& entry=stores[used++];
        entry.address=at;entry.width=Word(in.size());
        std::memcpy(&entry.value,in.data(),in.size());
        if(used==fault)throw used;
        for(std::size_t k=0;k<in.size();++k)bytes.at(at-start+k)=in[k];
    }
    void w32(Word at,Word value){write(nodes+at,std::as_bytes(std::span(&value,1)));}
    void w64(Word at,Word a,Word b) {
        const std::array pair{a,b};
        write(nodes+at,std::as_bytes(std::span(pair)));
    }
    void row(Word at,const std::array<Word,3>& v){w32(at,v[0]);w64(at+4,v[1],v[2]);}
    auto output(){return std::span(bytes).subspan(nodes-start,size);}
    auto inputs(){return std::span(bytes).subspan(orientations-start,count*sizeof(chain::Orientation));}
};

void chain_math(unsigned seed,Word largest,Word epsilon,bool ordinary,unsigned fault=0) {
    using Trace=ChainTrace;
    std::mt19937 rng(seed);
    Trace initial;
    initial.fault=fault;
    const auto mode=[](Word n) {
        return ((n&3u)<<13)|((n&4u)?0x40u:0)|((n&8u)?0x8000u:0);
    };
    const Word target=mode(seed)|(rng()&0x1fbfu);
    const Word host=mode(seed>>4)|((ordinary && seed%8==0)?0u:0x1f80u)|(seed&63u);
    chain::Chain input{Trace::count,Trace::nodes,Trace::orientations,model,factory::epsilon_flag,
        factory::epsilon_value,{},target};
    input.mask[0]=1u<<2;
    constexpr std::array<Word,12> edge{
        0,0x80000000u,1u,0x807fffffu,0x00800000u,0x7f7fffffu,0x7f800000u,
        0xff800000u,0x7fc00001u,0xff800042u,0x3f800000u,0xbe654321u};
    const auto value=[&]() -> Word {return seed&1 ? edge[rng()%edge.size()] : rng();};
    for(Word i=0;i<initial.bytes.size();i+=4) {
        const auto v=value();
        std::memcpy(initial.bytes.data()+i,&v,4);
    }
    initial.bytes[factory::epsilon_flag-Trace::start]=std::byte{1};
    std::memcpy(initial.bytes.data()+factory::epsilon_value-Trace::start,&epsilon,4);
    for(Word i=1;i<input.count;++i) {
        chain::Orientation local{1u,0x80000000u,0xbe800000u,0x3f800000u,value(),value(),value(),value()};
        if(i==3 || i==4)for(unsigned j=0;j<4;++j)
            local[j]=(rng()&0x80000000u)|(0x3e800000u+rng()%0x01800000u);
        if(input.driven(i))local[0]=0xff800001u; // must never be inspected by the preflight
        if(i==input.count-1) {
            std::fill_n(local.begin(),4,0u);
            local[seed%4]=largest|((seed&16u)?0x80000000u:0);
        }
        std::memcpy(initial.inputs().data()+i*sizeof(local),local.data(),sizeof(local));
    }
    const auto check=[&](Trace& trace,bool scalar,bool production) {
        chain::Views views{trace.inputs(),trace.output(),{0,0,0,2,1,3,5},epsilon};
        const auto* scalar_math=std::getenv("HALO2_REFERENCE_NODE_ORIENTATION_MATH");
        const bool enabled=!std::getenv("HALO2_REFERENCE_PLACEMENT_CHAIN_MATH") &&
            !(scalar_math && *scalar_math);
        factory::NodeRebuildFp fp{0x067fu,0x4205u,target};
        factory::Frame frame(trace,fp,factory::Frame::Storage::on_access);
        const auto saved=_mm_getcsr();
        _mm_setcsr(host);
        const bool shared=factory::private_chain_math(input,views);
        const auto checked=_mm_getcsr();
        unsigned thrown=0;
        try {
            if(scalar) {
                for(Word i=1;i<input.count;++i)if(!input.driven(i)) {
                    const Word at=Trace::nodes+i*52u;
                    factory::orientation(frame,at,Trace::orientations+i*32u);
                    factory::product(frame,Trace::nodes+views.parent[i]*52u,at,at);
                }
            } else if(production) {
                trace.used=unsigned(factory::build_children.direct(&frame,input,views,trace.output()));
            } else factory::write_direct_children(&frame,input,views,trace);
        } catch(unsigned n) {thrown=n;}
        const auto result=_mm_getcsr();
        _mm_setcsr(saved);
        require(shared==(ordinary && enabled) && checked==host,"Incorrect private chain math preflight");
        require(fp.mxcsr==target && fp.control_word==0x067fu && fp.status==0x4205u && thrown==fault,
            "Changed source arithmetic or private chain interruption");
        if(ordinary)require(result==host,"Ordinary private chain lost host FP control or status");
        return result;
    };
    auto reference=initial,recorded=initial;
    const auto status=check(reference,true,false);
    require(check(recorded,false,false)==status && reference.stores==recorded.stores &&
        reference.bytes==recorded.bytes && reference.used==recorded.used,
        "Private chain changed a store, partial matrix or caller status");
    if(!fault) {
        auto direct=initial;
        require(check(direct,false,true)==status && direct.bytes==reference.bytes && direct.used==reference.used,
            "Direct node writer differed from observable 144CF0 and 145560");
    }
}

void chain_math_cases() {
    constexpr Word epsilon=factory::epsilon_f;
    for(unsigned seed=0;seed<256;++seed) {
        // Every pair of host and source rounding, DAZ and FTZ controls.
        for(auto word:{0x3e800000u,0x3f4ccccdu,0x40000000u})chain_math(seed,word,epsilon,true);
        for(auto word:{0u,1u,0x3e7fffffu,0x40000001u,0x7f7fffffu,0x7f800000u,
                       0x7fc00123u,0x7f800042u})chain_math(seed,word,epsilon,false);
        for(auto threshold:{epsilon-1,epsilon+1,1u,0x7f800042u})
            chain_math(seed,0x3f800000u,threshold,false);
    }
    for(unsigned fault=1;fault<=100;++fault) {
        chain_math(fault,0x3f800000u,epsilon,true,fault);
        if(fault<=85)chain_math(fault,0x3f800000u,0x7f800042u,false,fault);
    }
    std::cout<<"3840 private arithmetic pairs, 185 ordered store interruptions passed\n";
}

// BF640 consumes the opposite mask to BF0C0. Cover the post-sample loop
// with a 33-node unit, selected and untouched parents, and both mask words.
enum class DeferredCase {
    ordinary, sparse, rebound, alias, partial, self, zero, epsilon, flag, missing,
    unbound, watched, every, guard, observer, render, one_run, cold, excluded,
    persistent, wrapped, extra, three_runs, crossing, end
};
void deferred_chain(DeferredCase which,unsigned seed) {
    using Binding=native_deferred_nodes::Binding;
    struct Owner {
        Bank& bank;
        Serial& serial;
        DeferredCase which;
        model_writes::Counts writes{};
        static void open(void* self,model_writes::Scope& scope,SourceRuntimeNativeWriteRange range,
                         model_writes::DeferredRows* rows) {
            auto& o=*static_cast<Owner*>(self);
            if(o.which!=DeferredCase::watched)scope.borrow(o.bank,range,o.serial,&o,o.writes,rows);
        }
        model_writes::Service model_store_service(bool light) {
            require(!light,"Unexpected deferred lighting service");
            return which==DeferredCase::unbound?model_writes::Service{}:model_writes::Service{this,open};
        }
    };
    const bool render=which>=DeferredCase::render;
    constexpr Word count=33;
    const Word nodes=render && which!=DeferredCase::crossing?0x81000180u:0x81000df7u;
    std::array<Word,8> selected{0x7ffeu};
    if(which==DeferredCase::sparse)selected={0x90002002u,1u};
    if(render && which!=DeferredCase::one_run)selected={0xfeu | (0x7fu<<15)};
    if(which==DeferredCase::three_runs)selected[0]|=1u<<11;
    Word rotations=base+0x4f33u;
    if(which==DeferredCase::alias)rotations=nodes;
    if(which==DeferredCase::partial)rotations=nodes+49u;
    if(which==DeferredCase::missing)rotations=base+0xffcfu;
    std::vector<std::byte> input(65536);
    const auto put=[&](Word at,Word value){std::memcpy(input.data()+at-base,&value,sizeof(value));};
    put(model+0x4cu,records);
    put(factory::epsilon_flag,which==DeferredCase::flag?0:1);
    put(factory::epsilon_value,which==DeferredCase::epsilon?0:factory::epsilon_f);
    std::mt19937 rng(seed);
    unsigned children=0;
    for(Word i=1;i<count;++i) {
        const bool active=selected[i/32]&(1u<<(i%32));
        children+=active;
        put(records+0x60u*i+4u,which==DeferredCase::self && i==3?i:(seed&1u?i-1:rng()%i));
        chain::Orientation q{0x3f410203u,0xbee34567u,seed&1u?1u:0x80000000u,0x3f000000u,
            Word(rng()),Word(rng()),Word(rng()),0x3f800000u};
        if(!active)q[0]=0xff800001u;
        if(which==DeferredCase::zero && i==3)std::fill_n(q.begin(),4,0u);
        std::memcpy(input.data()+0x4f33u+i*sizeof(q),q.data(),sizeof(q));
    }
    std::array<chain::Matrix,count> prior;
    for(auto& row:prior)for(auto& word:row)word=rng();
    struct Result {
        std::array<chain::Matrix,count> rows;
        std::vector<std::array<Word,2>> events;
        std::vector<Word> pages;
        std::uint64_t stores{};
        Word host{},mode{},status{},flag{},epsilon{};
        bool failed{};
        bool operator==(const Result&)const=default;
    };
    const auto run=[&](bool candidate) {
        Result result;
        Bank bank,other;
        bank.mount(base,input,Bank::Access::ReadWrite,"BF640 sampled inputs");
        if(which==DeferredCase::rebound) {
            bank.mount(nodes,std::vector<std::byte>(sizeof(prior)),Bank::Access::ReadWrite,"old palette");
            bank.release(nodes);
        }
        auto rows=std::make_shared<decltype(prior)>(prior);
        auto backing=std::make_shared<SourceRuntimeMemoryBacking>(rows,std::as_writable_bytes(std::span(*rows)));
        bank.mount(nodes,backing,Bank::Access::ReadWrite,"deferred matrix rows");
        Serial serial(bank,which==DeferredCase::every?Serial::Visibility::EveryStore:Serial::Visibility::CallBoundary);
        Owner owner{bank,serial,which};
        detail::SourceRuntimeDirtyPages dirty(bank);
        const auto watch=[&](Word at,std::size_t bytes){
            result.events.push_back({at,Word(bytes)});
            if(which==DeferredCase::guard && result.events.size()==7)throw 13u;
        };
        if(which==DeferredCase::guard)source_runtime_register_write_guard(bank,&result,watch);
        if(which==DeferredCase::observer)source_runtime_register_write_observer(bank,&result,watch);
        const auto saved=_mm_getcsr();
        _mm_setcsr(0x1f91u|(((seed+1u)&3u)<<13));
        factory::NodeRebuildFp fp{0x27fu,std::uint16_t(seed),0x1f80u|((seed&3u)<<13)|(seed&4u?0x8040u:0u)};
        factory::Frame frame(bank,fp);
        const auto mask=frame.allocate(32u);
        for(Word i=0;i<selected.size();++i)frame.w32(mask+i*4u,selected[i]);
        std::optional<Fields> fields;
        using Journal=detail::SourceRuntimeExcludedWrites;
        const Word second=nodes+15*52u;
        const std::array permanent{Journal::Range{second,second+7*52u}};
        if(render) {
            fields.emplace(bank);
            if(which!=DeferredCase::cold)fields->claim(nodes,1);
            const auto excluded=which==DeferredCase::excluded?second:0x60000000u;
            Journal journal(excluded,excluded+7*52u,[&](Word at,std::size_t n) {
                if(which!=DeferredCase::persistent || at<second || at>=second+7*52u)fields->claim(at,n);
            });
            if(which==DeferredCase::persistent)journal.capture_into(*fields,permanent);
            else journal.capture_into(*fields,{});
            if(which==DeferredCase::wrapped)
                source_runtime_register_write_observer(bank,&fields,[journal](auto at,auto n){journal(at,n);});
            else source_runtime_register_write_observer(bank,&fields,std::move(journal));
            if(which==DeferredCase::extra)source_runtime_register_write_observer(bank,&result,watch);
        }
        bool direct=false;
        {
            Binding scope(owner,candidate);
            {Binding nested(owner,true);require(!Binding::take(bank),"Nested BF640 permit");}
            require(!Binding::take(other),"Wrong BF640 bank");
            const auto* grant=Binding::take(bank);
            require(bool(grant)==candidate && !Binding::take(bank),"Repeated BF640 permit");
            if(grant)direct=factory::deferred_children::build(frame,*grant,mask,model,count,nodes,rotations);
        }
        require(!Binding::take(bank),"Escaped BF640 permit");
        if(fields && !direct)
            require(!Fields::owns(bank,nodes+52,52),"Refused BF640 claimed the first run");
        if(!direct)try {
            for(Word i=1;i<count;++i) {
                if(!factory::node_bit(frame,mask,i))continue;
                const auto at=nodes+i*52u;
                factory::orientation(frame,at,rotations+i*32u);
                const auto parent=frame.r16(frame.r32(model+0x4cu)+i*96u+4u);
                factory::product(frame,nodes+parent*52u,at,at);
            }
        } catch(unsigned fault) {
            if(which!=DeferredCase::guard || fault!=13u)throw;
            result.failed=true;
        } catch(const std::exception&) {
            if(which!=DeferredCase::missing)throw;
            result.failed=true;
        }
        result.host=_mm_getcsr();_mm_setcsr(saved);
        result.mode=fp.mxcsr;result.status=fp.status;
        if(which==DeferredCase::guard)source_runtime_unregister_write_guard(bank,&result);
        if(which==DeferredCase::observer)source_runtime_unregister_write_observer(bank,&result);
        result.stores=serial.load();
        if(fields) {
            source_runtime_unregister_write_observer(bank,&fields);
            if(which==DeferredCase::extra)source_runtime_unregister_write_observer(bank,&result);
            bank.read(nodes,std::as_writable_bytes(std::span(result.rows)));
            // A later command writes a skipped row. The display must
            // publish that change and discard the two temporary groups.
            const unsigned gap=which==DeferredCase::one_run?20:10;
            const auto changed=~prior[gap][0];
            bank.write(nodes+gap*52,std::as_bytes(std::span(&changed,1)));
            const auto stats=fields->finish();
            if(which!=DeferredCase::excluded && which!=DeferredCase::persistent)
                require(stats.render_writes==20u*children+unsigned(which!=DeferredCase::cold),
                        "BF640 render write accounting changed");
            auto expected=prior;
            expected[gap][0]=changed;
            if(which==DeferredCase::excluded || which==DeferredCase::persistent)
                for(unsigned i=15;i<=21;++i)expected[i]=result.rows[i];
            require(*rows==expected,"BF640 lost skipped output or published a temporary pose");
        } else result.rows=*rows;
        result.flag=frame.r32(factory::epsilon_flag);result.epsilon=frame.r32(factory::epsilon_value);
        dirty.drain([&](Word p){result.pages.push_back(p);});
        const auto* math=std::getenv("HALO2_REFERENCE_NODE_ORIENTATION_MATH");
        const bool enabled=!factory::deferred_children::reference() && !(math && *math) &&
            !std::getenv("HALO2_REFERENCE_PLACEMENT_CHAIN_MATH");
        const bool field_path=(which==DeferredCase::render || which==DeferredCase::one_run) &&
            !std::getenv("HALO2_REFERENCE_DEFERRED_RENDER_ROWS");
        require(direct==(candidate && enabled && (which<=DeferredCase::rebound || field_path)),
            "Wrong BF640 field admission");
        require(result.failed==(which==DeferredCase::missing || which==DeferredCase::guard),"Lost BF640 failure");
        if(direct)require(result.stores==20u*children && result.stores==owner.writes.stores,
            "Wrong BF640 serial");
        return result;
    };
    const auto expected=run(false);
    require(expected==run(true),"BF640 matrices, observers, control, dirty pages or store count changed");
}

void test(unsigned seed,Scenario scenario) {
    std::mt19937 rng(seed);
    const Word count=seed%128==0 ? 256 : 2+rng()%49;
    const Word nodes=base+0xff7u+seed%13,rotations=base+0x4800u+seed%7;
    const auto bytes=count*sizeof(chain::Matrix);
    const auto mode=Word(0x1f80u | ((seed%4)<<13) | ((seed&4)?0x8040:0));
    chain::Chain input{count,nodes,rotations,model,factory::epsilon_flag,factory::epsilon_value,{}};
    std::vector<std::byte> source(65536);
    const auto put=[&](Word at,Word v) {std::memcpy(source.data()+at-base,&v,4);};
    for(Word i=0;i<source.size();i+=4)put(base+i,rng());
    put(model+0x48,count);
    put(model+0x4c,scenario==Scenario::record_end?base+0xffe0:records);
    put(input.initialized,scenario==Scenario::uninitialized?0:1);
    put(input.epsilon,factory::epsilon_f);
    for(Word i=1;i<count;++i) {
        put(records+0x60*i+4,rng()%i);
        if(i>1 && rng()%4==1)input.mask[i/32]|=1u<<(i%32);
        if((i+seed)%5==0) {
            constexpr std::array<Word,10> edges{0,0x80000000,1,0x80000001,0x7fc01234,0xff800042,
                                                0x7f800000,0xff800000,0x3f800000,0x7f7fffff};
            for(Word j=0;j<8;++j)put(rotations+32*i+4*j,edges[rng()%edges.size()]);
        }
        if((i+seed)%9==1)
            for(Word j=0;j<4;++j)put(rotations+32*i+4*j,0);
    }
    if(scenario==Scenario::parent)put(records+0x64,0xffff);
    if(scenario==Scenario::self)put(records+0x64,1);
    if(scenario==Scenario::output_alias)input.orientations=nodes+4;
    if(scenario==Scenario::count)++input.count;
    if(scenario==Scenario::unmapped)input.orientations=0xfffffff0u;

    Bank bank,control;
    const auto head=seed%5u?0u:127u;
    bank.mount(base+head,std::span(source).subspan(head),Bank::Access::ReadWrite,"presented");
    control.mount(base,source,Bank::Access::ReadWrite,"reference");
    Serial serial(bank,Serial::Visibility::CallBoundary);
    Serial original(control,Serial::Visibility::CallBoundary);
    detail::SourceRuntimeDirtyPages dirty(bank);
    auto saved=bank.checkpoint();
    Fields fields(bank);
    if((seed&1u) || !(seed%128u))fields.reserve_nodes(nodes,bytes-(scenario==Scenario::missing_byte));
    else fields.claim(nodes,bytes-(scenario==Scenario::missing_byte));
    const Word output=scenario==Scenario::output_alias?records:rotations;
    const auto orientation_bytes=count*sizeof(chain::Orientation);
    // Only a neighboring field has touched this output page. The default
    // orientation kernel must obtain ownership from the actual journal.
    fields.claim(output+orientation_bytes,1);
    int journal=0;
    bool clear=scenario!=Scenario::watched;
    detail::SourceRuntimeExcludedWrites capture(0x60000000u,0x60100000u,[&](auto,auto){++journal;});
    capture.capture_into(fields,{});
    source_runtime_register_write_observer(bank,&journal,std::move(capture));
    int other=0;
    if(scenario==Scenario::observer)
        source_runtime_register_write_observer(bank,&other,[&](auto,auto){++other;});
    if(scenario==Scenario::guard)
        source_runtime_register_write_guard(bank,&other,[&](auto,auto){++other;},base);
    const auto before=serial.load(),reference_start=original.load();
    {
        const std::array outer{SourceRuntimeNativeWriteRange{0x1000,4}};
        const std::array<const void*,2> allowed{&journal,&other};
        const auto lease=SourceRuntimeNativeWriteLease::for_call_boundary(bank,outer,serial,allowed);
        require(bool(lease),"Outer placement call refused");
        chain::Scope active({bank,serial,lease,&journal,&clear,[](const void *p,Word,std::size_t) {
            return *static_cast<const bool*>(p);
        }});
        factory::Frame frame(bank,mode);
        const auto *provider=chain::Provider::current;
        require(provider && provider->memory==&bank,"Missing render owner");
        const Word saved_csr=_mm_getcsr();
        const Word host=0x1f80u|((seed&3)<<13)|((seed&8)?0x40u:0)|((seed&16)?0x8000u:0)|(seed&63u);
        _mm_setcsr(host);
        MeasuredBuild probe{frame};
        const bool used=provider->build(provider->context,input,&probe,MeasuredBuild::emit);
        probe.verify(used);
        const auto status=_mm_getcsr();
        _mm_setcsr(host);
        if (used!=(scenario==Scenario::ordinary)) {
            std::cerr<<"seed="<<seed<<" scenario="<<unsigned(scenario)<<" count="<<count
                     <<" private="<<Fields::owns(bank,nodes,bytes)
                     <<" writable="<<bool(bank.try_write_extent(nodes,bytes))
                     <<" records="<<bool(bank.try_read_view(records,count*96u))<<'\n';
            throw std::runtime_error("Incorrect render range admission");
        }
        if(used) {
            factory::Frame observed(control,mode);
            for(Word i=1;i<count;++i) {
                if(input.driven(i))continue;
                const Word address=nodes+52*i;
                factory::orientation(observed,address,rotations+32*i);
                const Word parent=observed.r16(records+96*i+4);
                factory::product(observed,nodes+52*parent,address,address);
            }
        }
        require(_mm_getcsr()==status,"Changed caller arithmetic in a private chain");
        _mm_setcsr(saved_csr);
        require(serial.load()-before==original.load()-reference_start,"Incorrect store count");
        const auto actual=bank.view(nodes,bytes),expected=control.view(nodes,bytes);
        require(std::equal(actual.begin(),actual.end(),expected.begin()),"Presented node bytes differ");
        require(bank.view(nodes-1,1).front()==source[nodes-1-base] &&
                bank.view(nodes+bytes,1).front()==source[nodes+bytes-base],
                "Matrix writer escaped the admitted extent");
        // 1707A0 has no dependence on the matrix-parent indices or the
        // orientation epsilon, but must decline every overlapping input.
        const auto put=provider->defaults(provider->context,model,
            scenario==Scenario::unmapped?0xfffffff0u:output,input.count);
        const bool eligible=scenario==Scenario::ordinary || scenario==Scenario::parent || scenario==Scenario::missing_byte ||
            scenario==Scenario::self || scenario==Scenario::uninitialized;
        require(put==(eligible && count>=4 && count<256 && !std::getenv("HALO2_REFERENCE_FRAME_DEFAULT_ORIENTATIONS")),
            "Incorrect default orientation admission");
        require(Fields::owns(bank,output,orientation_bytes)==put,"Incorrect default orientation coverage");
        if(put)factory::model_default_orientations(control,model,output);
        require(serial.load()-before==original.load()-reference_start,"Incorrect default store count");
        const auto defaults=bank.view(output,orientation_bytes),source_defaults=control.view(output,orientation_bytes);
        require(std::equal(defaults.begin(),defaults.end(),source_defaults.begin()),"Default orientation bytes differ");
        require(!other && !journal,"Speculative node store reached a callback");
        require(!SourceRuntimeNativeWriteLease::for_call_boundary(bank,outer,serial,allowed),
                "Child lost the enclosing placement lease");
    }
    if(scenario==Scenario::observer)source_runtime_unregister_write_observer(bank,&other);
    if(scenario==Scenario::guard)source_runtime_unregister_write_guard(bank,&other);
    source_runtime_unregister_write_observer(bank,&journal);
    const auto stats=fields.finish();
    require(stats.output_bytes==0 && stats.render_writes==serial.load()-before+2,
            "Incorrect private output accounting");
    require(bank.checkpoint()==saved,"Child palette leaked into simulation");
    if(scenario==Scenario::ordinary) {
        const auto first=nodes>>12,last=Word((nodes+bytes-1)>>12);
        unsigned hints=0;
        dirty.drain([&](auto address){hints+=(address>>12)>=first && (address>>12)<=last;});
        require(hints==last-first+1u,"Direct placement lost a private page hint");
    }
}
enum class Demand {
    unread,first_byte,last_byte,read,borrow,mutable_view,native_address,cross_root,
    overwrite,guard_fault,reentrant_observer,retire,reuse,retained_sibling,
    exchange,counter,try_store,published_window,extent,
    prior_read,prior_mutable,prior_extent,prior_cross,earlier_claim,split,
    epsilon,zero_quaternion,nonfinite_quaternion,driven,shared,
    blocked,observed,end
};
void demand(unsigned seed,Demand scenario) {
    namespace detail=halo2::detail;
    std::mt19937 rng(seed);
    const Word mode=0x1f80u|((seed&3u)<<13)|((seed&4u)?0x40u:0)|((seed&8u)?0x8000u:0);
    const Word count=4u+rng()%32u;
    const Word nodes=base+(scenario==Demand::cross_root?4096u-52u:
        scenario==Demand::split?4096u-86u:0x590u+seed%13u);
    const Word rotations=base+0x4100u+seed%17u;
    const Word bytes=count*sizeof(chain::Matrix);
    constexpr Word stride=sizeof(chain::Matrix);
    const auto first=nodes+stride,last=nodes+bytes-1;
    const bool forbidden=scenario==Demand::blocked || scenario==Demand::observed;
    const bool delayed=scenario<Demand::prior_read;
    const bool unused=scenario==Demand::unread || scenario==Demand::retire ||
        scenario==Demand::reuse || scenario==Demand::retained_sibling;
    const bool prior=scenario>=Demand::prior_read && scenario<=Demand::prior_cross;
    chain::Chain input{count,nodes,rotations,model,factory::epsilon_flag,factory::epsilon_value,
        {},mode,factory::resolve_children};
    std::vector<std::byte> source(65536);
    const auto put=[&](Word at,Word v) {std::memcpy(source.data()+at-base,&v,4);};
    for(Word i=0;i<source.size();i+=4)put(base+i,rng());
    source[nodes-1-base]=std::byte{};
    put(model+0x48,count);
    put(model+0x4c,records);
    put(input.initialized,1);
    put(input.epsilon,scenario==Demand::epsilon?0u:factory::epsilon_f);
    if(scenario==Demand::driven)input.mask[0]=4u;
    for(Word i=1;i<count;++i) {
        put(records+0x60*i+4,rng()%i);
        const Word row=rotations+32*i;
        for(Word j=0;j<4;++j)
            put(row+4*j,(0x3e800000u+(rng()%0x1000000u))|((rng()%2u)<<31));
        if((seed+i)%5u==1u)put(row,0x80000001u);
        if((seed+i)%7u==1u)put(row+16u,0x7f801234u);
    }
    const Word tail=rotations+(count-1u)*32u;
    if(scenario==Demand::nonfinite_quaternion)put(tail,0xffc04321u);
    if(scenario==Demand::zero_quaternion)for(Word j=0;j<4;++j)put(tail+4*j,0u);

    Bank bank,control;
    if(scenario==Demand::shared) {
        auto shared=std::make_shared<std::vector<std::byte>>(source);
        bank.mount(base,std::make_shared<SourceRuntimeMemoryBacking>(shared,*shared),
            Bank::Access::ReadWrite,"shared");
    } else {
        bank.mount(base,source,Bank::Access::ReadWrite,"private");
        // The live local banks originate in restored checkpoints. Replay
        // every alias, policy and retirement case with that storage too.
        if(seed&16u)bank.restore(bank.checkpoint());
    }
    control.mount(base,source,Bank::Access::ReadWrite,"reference");
    Serial serial(bank,Serial::Visibility::CallBoundary),original(control,Serial::Visibility::CallBoundary);
    detail::SourceRuntimeDirtyPages dirty(bank);
    const auto saved=bank.checkpoint();
    const auto endpoint_address=bank.native_address(first,4);
    Fields fields(bank);
    if(scenario==Demand::earlier_claim)fields.claim(nodes,1);
    fields.claim_node_output(nodes,bytes);
    std::span<const std::byte> previous;
    if(scenario==Demand::prior_read)previous=bank.view(first,4);
    if(scenario==Demand::prior_mutable)previous=bank.mutable_view(last-3,4);
    if(scenario==Demand::prior_extent)previous=*bank.try_write_extent(first,4);
    if(scenario==Demand::prior_cross)previous=bank.view(first-1,5);
    const auto root=bank.view(nodes,stride);
    require(std::ranges::equal(root,control.view(nodes,stride)),"Root exposure changed placement");
    unsigned journal=0,other=0;
    bool clear=true;
    detail::SourceRuntimeExcludedWrites capture(0x60000000u,0x60100000u,[&](auto,auto){++journal;});
    capture.capture_into(fields,{});
    source_runtime_register_write_observer(bank,&journal,std::move(capture));
    if(scenario==Demand::observed)
        source_runtime_register_write_observer(bank,&other,[&](auto,auto){++other;});
    if(scenario==Demand::blocked)
        source_runtime_register_write_guard(bank,&other,[&](auto,auto){++other;},base);
    const auto before=serial.load();
    const Word saved_csr=_mm_getcsr();
    const Word host=0x1f80u|(((seed+1u)&3u)<<13)|((seed&4u)?0x8000u:0x40u)|(seed&63u);
    {
        const std::array outer{SourceRuntimeNativeWriteRange{0x1000,4}};
        const std::array<const void*,2> allowed{&journal,&other};
        const auto lease=SourceRuntimeNativeWriteLease::for_call_boundary(bank,outer,serial,allowed);
        require(bool(lease),"Demand parent lease refused");
        chain::Scope active({bank,serial,lease,&journal,&clear,[](const void*,Word,std::size_t){return true;}});
        factory::Frame frame(bank,mode);
        const auto *provider=chain::Provider::current;
        require(provider && provider->memory==&bank,"Demand provider lost its bank");
        _mm_setcsr(host);
        MeasuredBuild probe{frame};
        require(provider->build(provider->context,input,&probe,MeasuredBuild::emit)==!forbidden,
            "Demand policy admission changed");
        probe.verify(!forbidden && !delayed);
        if(!forbidden) {
            factory::Frame observed(control,mode);
            for(Word i=1;i<count;++i) {
                if(input.driven(i))continue;
                const Word address=nodes+stride*i;
                factory::orientation(observed,address,rotations+32*i);
                const Word parent=observed.r16(records+96*i+4);
                factory::product(observed,nodes+stride*parent,address,address);
            }
        }
        require(serial.load()-before==original.load(),"Demand lost a logical matrix store");
    }
    _mm_setcsr(saved_csr);
    if(scenario==Demand::observed)source_runtime_unregister_write_observer(bank,&other);
    if(scenario==Demand::blocked)source_runtime_unregister_write_guard(bank,&other);
    source_runtime_unregister_write_observer(bank,&journal);
    require(!journal && !other,"Demand bypassed a guard or observer");
    fields.end_node_claims();
    require(bool(bank.direct_page(first,4))!=delayed,"Demand page exposed an old direct pointer");
    if(!previous.empty()) {
        const Word at=scenario==Demand::prior_mutable?last-3:scenario==Demand::prior_cross?first-1:first;
        require(std::ranges::equal(previous,control.view(at,previous.size())),"Stale previously issued byte span");
    }
    const auto reference=control.view(first,bytes-stride);
    if(delayed) {
        // Change all the original inputs after the call. Descendants still
        // belong to the old root, hierarchy and channel sample.
        const std::array<std::byte,4> poison{std::byte{0xff},std::byte{0x7f}};
        for(Word address:{nodes,rotations+32u,records+100u,input.epsilon}) {
            fields.claim(address,4);
            bank.write(address,poison);
        }
        require(!bank.direct_page(first,4),"Disjoint store consumed a private matrix");
    }
    const auto current_serial=serial.load();
    bool changed=false;
    bool extra_store=false;
    const std::array replacement{std::byte{0x5a}};
    _mm_setcsr(host);
    switch(scenario) {
    case Demand::first_byte:
        require(bank.view(first,1)[0]==reference.front(),"First lazy matrix byte mismatch");
        break;
    case Demand::last_byte:
        require(bank.view(last,1)[0]==reference.back(),"Last lazy matrix byte mismatch");
        break;
    case Demand::read: {
        std::array<std::byte,16> read;
        bank.read_vector(first+19,read);
        require(std::ranges::equal(read,reference.subspan(19,16)),"Vector missed a matrix");
        break;
    }
    case Demand::borrow:
    case Demand::extent: {
        const auto saved_errno=errno;
        errno=EDOM;
        const auto result=scenario==Demand::borrow?bank.try_read_view(first+1,19):
            bank.try_write_extent(first+1,19);
        require(errno==EDOM && result && std::ranges::equal(*result,reference.subspan(1,19)),
            "Ordinary matrix view changed errno or exposed stale output");
        errno=saved_errno;
        break;
    }
    case Demand::native_address:
        require(std::ranges::equal(bank.view(endpoint_address,4),reference.first(4)),
            "Retained native address exposed stale private output");
        break;
    case Demand::mutable_view: {
        auto write=bank.mutable_view(last,1);
        require(write.front()==reference.back(),"Mutable view exposed a stale byte");
        write[0]=replacement[0];
        changed=true;
        break;
    }
    case Demand::cross_root:
        require(bank.view(first-1,2)[1]==reference.front(),"Cross-page parent borrow missed its child");
        break;
    case Demand::exchange: {
        std::array<std::byte,4> bytes;
        std::memcpy(bytes.data(),reference.data(),4);
        const auto exchange=bank.exchange_word(first,0x1234u,~native_tu15_retained_word(bytes));
        require(exchange.before==bytes && exchange.written==bytes,"Word exchange missed the matrix preimage");
        extra_store=true;
        break;
    }
    case Demand::counter: {
        const auto update=bank.adjust_counter(first+1,2,0);
        require(std::ranges::equal(std::span(update.before).first(2),reference.subspan(1,2)) &&
            update.written==update.before,"Counter update missed its unaligned matrix preimage");
        extra_store=true;
        break;
    }
    case Demand::try_store:
        require(!bank.try_callback_free_write(last,replacement) && !bank.direct_page(first,1),
            "Callback-free store escaped the pending range");
        bank.write(last,replacement);
        changed=true;
        break;
    case Demand::published_window: {
        SourceRuntimeNativeWriteWindow window(bank,SourceRuntimeNativeWriteRange{last,1},serial,{},
            SourceRuntimeNativeWriteWindow::PinPhysicalPages{});
        require(bool(window) && bank.view(last,1)[0]==reference.back() && window.store(last,replacement),
            "A subsequent window missed its real preimage");
        changed=true;
        break;
    }
    case Demand::guard_fault:
    case Demand::reentrant_observer: {
        const bool guard=scenario==Demand::guard_fault;
        const auto callback=[&](auto at,auto n){
            ++other;
            require(at==last && n==1 && bank.view(last,1)[0]==reference.back(),
                "A reentrant observer saw a stale preimage");
            if(guard)throw 1;
        };
        if(guard)source_runtime_register_write_guard(bank,&other,callback,base);
        else source_runtime_register_write_observer(bank,&other,callback);
        bool caught=false;
        try {bank.write(last,replacement);} catch(int){caught=true;}
        if(guard)source_runtime_unregister_write_guard(bank,&other);
        else source_runtime_unregister_write_observer(bank,&other);
        require(other==1 && caught==guard,"A reentrant policy was lost");
        changed=!guard;
        break;
    }
    case Demand::overwrite:
        bank.write(last,replacement);
        changed=true;
        break;
    default:break;
    }
    require(_mm_getcsr()==host,"Lazy matrix work escaped into caller arithmetic");
    _mm_setcsr(saved_csr);
    require(serial.load()==current_serial+changed+extra_store,"Late realization changed the write serial");
    if(!unused) {
        const auto actual=bank.view(first,bytes-stride);
        require(std::ranges::equal(actual.first(actual.size()-changed),reference.first(reference.size()-changed)) &&
            (!changed || actual.back()==replacement.front()),"Late matrix words changed");
    }
    if(scenario==Demand::retained_sibling)bank.write(nodes-1,replacement);
    const auto stats=fields.finish();
    require(stats.early_accesses==unsigned(prior),"Prior exposure was not recorded exactly once");
    require(stats.delayed_chains==unsigned(delayed) && stats.unused_chains==unsigned(unused) &&
        stats.delayed_matrices==unsigned(delayed)*(count-1) && stats.unused_matrices==unsigned(unused)*(count-1),
        "Incorrect matrix retirement accounting");
    require(bank.direct_page(first,4) && std::ranges::equal(bank.view(endpoint_address,4),
        std::span(source).subspan(first-base,4)),"Matrix output survived its private scope");
    if(scenario==Demand::retained_sibling) {
        require(stats.output_bytes==1 && bank.view(nodes-1,1)[0]==replacement.front(),
            "Retirement dropped a persistent sibling byte");
        bank.write(nodes-1,std::span(source).subspan(nodes-1-base,1));
    }
    require(bank.checkpoint()==saved,"Late placement wrote into a simulation owner");
    if(scenario==Demand::reuse) {
        Fields next(bank);
        next.claim_node_output(nodes,bytes);
        require(std::ranges::equal(bank.view(first,bytes-stride),std::span(source).subspan(first-base,bytes-stride)),
            "A new frame inherited a stale matrix recipe");
        next.finish();
    }
    unsigned records_seen=0;
    dirty.drain([&](auto address){records_seen+=address==(nodes&~4095u);});
    require(records_seen==unsigned(!forbidden),"Logical writes lost the original dirty-page hint");
}
// The active level stores both source and restored display palettes in
// 0x82dxxxxx host physical allocations. Neither the address nor a guard
// alone proves exclusive storage. Check both real owners and non-owners.
enum class PhysicalDemand {
    unread,read,late_lease,late_protection,late_store,other_page_protected,
    preflight,preflight_throw,preflight_read,preflight_alias,preflight_protection,
    retained,retained_reader,retained_diagnostic,retained_alias,retained_protection,
    retained_partial,retained_shifted,retained_empty,retained_negative,retained_fractional,
    retained_negative_start,retained_missing,retained_overrun,
    prior_read,prior_store,prior_lease,intervening_lease,previous_claim,split,
    split_root,protected_page,lost_permission,held_pin,observer,guard,end
};
using PaletteFixture=halo2::tests::FramePaletteFixture;
enum class NodeAdmission { fresh,shared,paired };
void physical_demand(unsigned seed,PhysicalDemand which,bool staged,PaletteFixture* palette=nullptr,
                     NodeAdmission admission=NodeAdmission::fresh) {
    using Host=SourceRuntimeHostPhysicalMemory;
    using Case=PhysicalDemand;
    constexpr Word page=0x82d89000u,stride=sizeof(chain::Matrix);
    std::mt19937 rng(seed);
    const Word mode=0x1f80u|((seed&3u)<<13)|((seed&4u)?0x40u:0)|((seed&8u)?0x8000u:0);
    const bool initial_claims=admission!=NodeAdmission::fresh,paired=admission==NodeAdmission::paired;
    const Word count=initial_claims?12u+rng()%21u:4u+rng()%32u;
    const Word nodes=page+(paired?4096u-56u-seed*5u:which==Case::split?4096u-86u:
        which==Case::split_root?4096u-stride:0x590u+seed);
    const Word first=nodes+stride,bytes=count*stride,last=nodes+bytes-1u;
    const Word orientations=base+0x4100u+seed;
    chain::Chain input{count,nodes,orientations,model,factory::epsilon_flag,factory::epsilon_value,
        {},mode,factory::resolve_children};
    std::vector<std::byte> data(65536),storage(8192);
    auto put=[](std::byte *p,Word value){std::memcpy(p,&value,4);};
    for(auto* b:{&data,&storage})for(unsigned i=0;i<b->size();i+=4)put(b->data()+i,rng());
    const bool main_input=which>=Case::retained && which<=Case::retained_overrun;
    if(main_input) {
        auto length=bytes,offset=nodes-page;
        if(which==Case::retained_partial)length-=stride;
        if(which==Case::retained_shifted)offset+=stride;
        if(which==Case::retained_empty)length=0;
        if(which==Case::retained_negative)length=0x8000u;
        if(which==Case::retained_fractional)++length;
        if(which==Case::retained_negative_start)offset=0xffffu;
        if(which==Case::retained_missing)offset=8192u;
        if(which==Case::retained_overrun)offset=8191u;
        put(storage.data()+0x114u,(offset<<16)|length);
    }
    const auto set=[&](Word address,Word value){put(data.data()+(address-base),value);};
    set(model+0x48,count);
    set(model+0x4c,records);
    set(input.initialized,1);
    set(input.epsilon,factory::epsilon_f);
    for(Word i=1;i<count;++i) {
        set(records+0x60*i+4,rng()%i);
        for(Word j=0;j<4;++j)
            set(orientations+32*i+4*j,(0x3e800000u+rng()%0x1000000u)|((rng()%2u)<<31));
    }
    Bank bank,control;
    for(auto* b:{&bank,&control})b->mount(base,data,Bank::Access::ReadWrite,"node inputs");
    control.mount(page,storage,Bank::Access::ReadWrite,"eager matrices");
    Host host(bank);
    require(host.allocate({8192,page&0x7fffffffu,(page&0x7fffffffu)+8191u,4096,4})==page,
        "Host palette allocation failed");
    bank.write(page,storage);
    if(palette)palette->mount(bank,control,nodes,count,seed);
    const auto saved=bank.checkpoint();
    const auto ownership=host.ownership_checkpoint();
    if(staged) {
        Bank replacement;
        replacement.restore(saved);
        auto prepared=host.prepare_ownership(ownership,saved,replacement);
        bank.swap_backing(replacement);
        require(host.commit_ownership(std::move(prepared)),"Palette ownership transfer failed");
    }
    const auto *slot=bank.direct_page(first,4);
    require(slot && slot->writable!=staged,"Wrong raw or staged physical slot access");
    const auto initial=*slot;
    const auto endpoint=bank.native_address(first,4);
    Serial serial(bank,Serial::Visibility::CallBoundary),original(control,Serial::Visibility::CallBoundary);
    detail::SourceRuntimeDirtyPages dirty(bank);
    std::optional<Host::RetainedRange> retained;
    if(which==Case::prior_lease)retained.emplace(host.retain_range(nodes,bytes));
    if(which==Case::protected_page)host.protect(first,1,2);
    if(which==Case::other_page_protected)host.protect(page+4096u,1,2);
    const auto* second=bank.direct_page(page+4096u,1);
    require(second,"Absent second physical page");
    const auto second_saved=*second;
    std::optional<Fields> holder;
    if(initial_claims) {
        // The smaller sibling banks own bytes on both pages before this
        // placement. Their order is independent of the frame row order.
        const std::array<Fields::NodeClaim,3> rows{{
            {page,nodes,bytes,Fields::NodeClaim::Mode::watch},
            {page,page+0x220u,stride},
            {page,page+4096u+3600u,2u*stride}}};
        const std::array<std::uint16_t,3> order{1,2,0};
        holder.emplace(bank,rows,order);
    } else {
        holder.emplace(bank);
        if(which==Case::previous_claim)holder->claim(nodes-1u,1);
        holder->claim_node_output(nodes,bytes);
    }
    auto& fields=*holder;
    const bool watched=which!=Case::prior_lease && which!=Case::previous_claim &&
        which!=Case::split && which!=Case::split_root && which!=Case::protected_page &&
        !(paired && which==Case::other_page_protected);
    if(paired)require((second->bytes==nullptr)==watched,"Second page exposed an active watch");
    require((slot->bytes==nullptr)==watched && slot->writable==initial.writable,
        "Physical watch exposed a direct slot or changed its permission");
    if(which==Case::lost_permission)host.protect(last,1,2);
    if(which==Case::intervening_lease)retained.emplace(host.retain_range(nodes,bytes));
    std::span<const std::byte> prior;
    const bool from_last=paired && (seed&1u);
    const auto early=from_last?last-3u:first;
    if(which==Case::prior_read)prior=bank.view(early,4);
    if(which==Case::prior_store)prior=bank.mutable_view(early,4);
    unsigned journal=0,other=0;
    bool clear=true;
    detail::SourceRuntimeExcludedWrites capture(0x60000000u,0x60100000u,[&](auto,auto){++journal;});
    capture.capture_into(fields,{});
    source_runtime_register_write_observer(bank,&journal,std::move(capture));
    if(which==Case::observer)source_runtime_register_write_observer(bank,&other,[&](auto,auto){++other;});
    if(which==Case::guard)source_runtime_register_write_guard(bank,&other,[&](auto,auto){++other;},page);
    const bool refuse=which>=Case::protected_page || (paired && which==Case::other_page_protected);
    const bool delayed=which<Case::prior_read && !refuse;
    const auto before=serial.load();
    const auto csr=_mm_getcsr();
    {
        const std::array outer{SourceRuntimeNativeWriteRange{0x1000,4}};
        const std::array<const void*,2> allowed{&journal,&other};
        const auto lease=SourceRuntimeNativeWriteLease::for_call_boundary(bank,outer,serial,allowed);
        require(bool(lease),"Physical parent lease refused");
        chain::Scope active({bank,serial,lease,&journal,&clear,[](const void*,Word,std::size_t){return true;}});
        factory::Frame frame(bank,mode);
        const auto* provider=chain::Provider::current;
        MeasuredBuild probe{frame};
        const auto submit=[&]{return provider->build(provider->context,input,&probe,MeasuredBuild::emit);};
        bool accepted=false;
        if(which==Case::held_pin) {
            // The publishing executor is different from the thread
            // temporarily owning the real physical protection mutex.
            std::promise<void> ready,done;
            auto worker=std::async(std::launch::async,[&]{
                Bank replacement;
                try {
                    replacement.restore(saved);
                    auto pending=host.prepare_ownership(ownership,saved,replacement);
                    ready.set_value();
                    done.get_future().wait();
                } catch(...) {ready.set_exception(std::current_exception());}
            });
            ready.get_future().get();
            try {accepted=submit();} catch(...) {done.set_value();throw;}
            done.set_value();
            worker.get();
        } else accepted=submit();
        require(accepted!=refuse,"Physical guard or observer admission changed");
        probe.verify(!refuse && !delayed);
        if(accepted) {
            factory::Frame eager(control,mode);
            for(Word i=1;i<count;++i) {
                const Word address=nodes+stride*i;
                factory::orientation(eager,address,orientations+32*i);
                const Word parent=eager.r16(records+96*i+4);
                factory::product(eager,nodes+stride*parent,address,address);
            }
        }
        require(serial.load()-before==original.load(),"Physical palette store count changed");
    }
    _mm_setcsr(csr);
    if(which==Case::observer)source_runtime_unregister_write_observer(bank,&other);
    if(which==Case::guard)source_runtime_unregister_write_guard(bank,&other);
    source_runtime_unregister_write_observer(bank,&journal);
    fields.end_node_claims();
    require(!journal && !other && (slot->bytes==nullptr)==delayed && slot->writable==initial.writable,
        "Physical publication leaked a borrow or consumed a callback");
    const auto reference=control.view(first,bytes-stride);
    if(paired)require((second->bytes==nullptr)==delayed,"Second page lost its publication");
    if(!prior.empty())require(std::ranges::equal(prior,from_last?reference.last(4):reference.first(4)),
        "Stale physical alias");
    const auto serial_at_read=serial.load();
    _mm_setcsr(0xffc1u);
    std::uint64_t notifications=0;
    const bool topology=which>=Case::preflight && which<=Case::preflight_protection;
    const bool reference_extent=std::getenv("HALO2_REFERENCE_PENDING_NODE_EXTENTS")!=nullptr;
    const auto* census=std::getenv("HALO2_LOCATE_CENSUS");
    const bool retained_hidden=!reference_extent && !(census && *census);
    const bool unused=palette?palette->hidden(reference_extent):
        main_input?which>=Case::retained_empty || (which==Case::retained && retained_hidden):
        which==Case::unread || (!reference_extent &&
        (which==Case::preflight || which==Case::preflight_throw));
    using Owner=detail::SourceRenderNodeOwner;
    using Extent=detail::SourceRenderNodeExtent;
    using Range=SourceRuntimeNativeWriteRange;
    const auto extent_service=[&]()->Owner::Service {
        return Owner{&bank,
            [](const void* context,const SourcePhysicsContactMemory& source,Range candidate,Extent* pending){
                const auto& owner=*static_cast<const Bank*>(context);
                if(&owner!=&source || !pending)return false;
                *pending=Fields::pending_node_extent(owner,candidate);
                return bool(*pending);
            }};
    };
    if(main_input) {
        if(which==Case::retained_alias)retained.emplace(host.retain_range(nodes,bytes));
        if(which==Case::retained_protection)host.protect(last,1,2);
        const auto check=[&](const Bank& memory,bool validate) {
            try {
                if(validate)multiplayer_detail::validate_world_node_bank(memory,page,
                    which!=Case::retained_diagnostic);
                else (void)multiplayer_detail::world_node_bank(memory,page);
            } catch(const FormatError& e){return std::string("format:")+e.what();}
            catch(const std::out_of_range& e){return std::string("range:")+e.what();}
            return std::string{};
        };
        const auto result=check(bank,true);
        require(result==check(control,false) && result.empty()==(which<Case::retained_empty),
            "Retained WORLD extent changed a descriptor or owner fault");
        if(which==Case::retained_reader) {
            require(bool(bank.direct_page(first,4))!=retained_hidden,
                "Extent validation returned a physical alias");
            const auto raw=multiplayer_detail::world_node_bank(bank,page);
            require(raw.first==nodes && std::ranges::equal(raw.bytes,control.view(nodes,bytes)),
                "Physical WORLD reader missed the complete rebuilt bank");
        }
    } else if(palette) {
        notifications=palette->compare(bank,control,host,fields,serial,original,extent_service(),reference_extent);
    } else if(topology) {
        const Range range{nodes,bytes};
        const auto typed=extent_service();
        const Owner::Service missing=Owner{};
        const Owner::Service ordinary=[&](const SourcePhysicsContactMemory&,Range){++other;return true;};
        require(!missing(bank,range) && !Owner::pending(missing,bank,range) &&
            !Owner::pending(ordinary,bank,range) && !other && !Owner::pending(typed,control,range) &&
            !Owner::pending(typed,bank,{nodes+1u,bytes-1u}) && !Owner::pending(typed,bank,{nodes,bytes-stride}) &&
            !Owner::pending(typed,bank,{nodes,4096}) && !Owner::pending(typed,bank,{nodes,0}) &&
            !Owner::pending(typed,bank,{0xfffffff0u,bytes}),"A foreign or partial palette acquired a pending input");
        const auto extent=Owner::pending(typed,bank,range);
        require(bool(extent)!=reference_extent && (!extent ||
            (!extent.disjoint(bank.view(nodes,stride)) && extent.disjoint(bank.view(nodes-1,1)) &&
             extent.disjoint(bank.view(last+1u,1)) && extent.disjoint(control.view(nodes,bytes)))),
            "Topology proof lost host alias qualification");
        require(!bank.direct_page(first,4),"Topology preflight exposed a pending child");
        const auto observe=[&](Word address,std::size_t size) {
            require(address==nodes && size==bytes,"Render input notification range changed");
            ++other;
        };
        source_runtime_register_write_observer(bank,&other,observe);
        unsigned fault=0,visited=0;
        {
            const auto ranges=std::span(&range,1);
            require(!SourceRuntimeNativeWriteLease::for_guarded_stores(bank,ranges,serial),
                "Render input bypassed an active observer");
            const std::array<const void*,1> allowed{&other};
            const auto lease=SourceRuntimeNativeWriteLease::for_guarded_stores(bank,ranges,serial,allowed);
            require(bool(lease),"Render input lease refused");
            try {
                Fields::with_node_input(bank,range,lease,[&]{
                    ++visited;
                    require(other==1 && serial.load()==serial_at_read+1 &&
                        bool(bank.direct_page(first,4))==reference_extent,"Wrong publication order or eager palette");
                    if(which==Case::preflight_throw)throw 44u;
                    if(which==Case::preflight_read)
                        require(bank.view(last,1)[0]==reference.back(),"Real reader missed the original placement");
                    if(which==Case::preflight_alias)retained.emplace(host.retain_range(nodes,bytes));
                    if(which==Case::preflight_protection)host.protect(last,1,2);
                });
            } catch(unsigned value){fault=value;}
            catch(const std::runtime_error&){fault=45u;}
        }
        source_runtime_unregister_write_observer(bank,&other);
        notifications=which==Case::preflight_protection?1u:2u;
        require(visited==1 && other==notifications &&
            fault==(which==Case::preflight_throw?44u:which==Case::preflight_protection?45u:0u) &&
            bool(bank.direct_page(first,4))!=unused,
            "Render cleanup changed the guard, alias or exception contract");
    }
    if(which==Case::late_lease)retained.emplace(host.retain_range(nodes,bytes));
    if(retained) {
        std::array<std::byte,4> value{};
        retained->read(retained->physical_address(first),value);
        require(std::ranges::equal(value,reference.first(4)),"Physical read bypassed a pending result");
    }
    if(which==Case::late_protection) {
        host.protect(last,1,2);
        bool blocked=false;
        try {bank.write(last,std::array{std::byte{1}});} catch(const std::runtime_error&){blocked=true;}
        require(blocked,"Lost physical write permission ignored");
    }
    if(which==Case::late_store) {
        auto borrow=bank.mutable_view(last,1);
        require(borrow.front()==reference.back(),"Physical mutable alias missed the private preimage");
        borrow.front()=std::byte{31};
        control.write(last,borrow);
    }
    if(!unused) {
        if(from_last)require(std::ranges::equal(bank.view(last-3u,4),reference.last(4)),
            "A late borrower on the second page received the wrong matrix");
        require(std::ranges::equal(bank.view(endpoint,4),reference.first(4)) &&
                std::ranges::equal(bank.view(first,bytes-stride),reference),
                "Physical matrix diverged from the eager TU1.5 result");
        require(slot->bytes && slot->bytes!=initial.bytes && slot->writable==initial.writable,
            "Resolving a physical page dropped its private direct slot");
    }
    require(_mm_getcsr()==0xffc1u && serial.load()==serial_at_read+notifications+(which==Case::late_store),
        "Realizing a physical program changed arithmetic or write accounting");
    _mm_setcsr(csr);
    const auto stats=fields.finish();
    require(stats.watched_chains==unsigned(watched) && stats.delayed_chains==unsigned(delayed) &&
        stats.early_accesses==unsigned(!prior.empty()) && stats.unused_chains==unsigned(unused) &&
        stats.delayed_matrices==unsigned(delayed)*(count-1u) && !stats.output_bytes,
        "Incorrect physical matrix accounting");
    if(paired)require(bank.direct_page(page+4096u,1)==second && second->bytes==second_saved.bytes &&
        second->writable==second_saved.writable,"Second slot survived retirement");
    require(bank.direct_page(first,4)==slot && slot->bytes==initial.bytes && slot->writable==initial.writable &&
        std::ranges::equal(bank.view(endpoint,4),std::span(storage).subspan(first-page,4)),
        "Physical slot ownership, bytes or permission survived retirement");
    host.protect(page,8192,4);
    require(bank.checkpoint()==saved && host.ownership_checkpoint()==ownership,
        "Physical placement escaped the private generation");
    unsigned hints=0;
    dirty.drain([&](auto address){hints+=address==page || address==page+4096u;});
    require(hints==(refuse?0u:(last>>12)-(nodes>>12)+1u),"Incorrect physical placement dirty hint");
}

void presented_node_claims(bool physical) {
    using Claims=detail::PresentedNodeClaims;
    Bank bank;
    SourceRuntimeHostPhysicalMemory host(bank);
    const Word page=physical?0x82d89000u:base;
    if(physical) {
        const auto start=page&0x7fffffffu;
        require(host.allocate({8192,start,start+8191u,4096,4})==page,"Physical claim allocation failed");
    } else bank.mount(page,std::vector<std::byte>(8192),Bank::Access::ReadWrite,"placement");
    const auto saved=bank.checkpoint();
    unsigned observer=0;
    source_runtime_register_write_observer(bank,&observer,[&](auto,auto){++observer;});
    require(!Fields::supported(bank),"Observed presentation admitted node claims");
    source_runtime_unregister_write_observer(bank,&observer);
    require(Fields::supported(bank),"Ordinary presentation refused node claims");

    enum Route { ordinary,watch,reserve };
    const auto check=[&](Claims claims,Word count,Route expected,bool deferred=true,
                         bool next_page=false,bool occupied=false,bool prior=false) {
        const Word at=page+0x200u+(next_page?4096u:0u);
        Claims::SpherePages pages;
        pages[(page>>12)%pages.size()]=true;
        if(occupied)pages[(at>>12)%pages.size()]=true;
        const auto* direct=bank.direct_page(at,4);
        require(direct && direct->writable,"Expected an ordinary placement page");
        const auto* original=direct->bytes;
        Fields fields(bank);
        if(prior)fields.claim(at-1u,1);
        claims.claim(fields,deferred,pages,page,at,count*sizeof(Transform));
        require(bool(bank.direct_page(at,4))==(expected==ordinary),"Wrong placement activation");
        fields.end_node_claims();
        require(bool(bank.direct_page(at,4))==(expected!=reserve),"Reserved page mistaken for a watch");
        const auto stats=fields.finish();
        require(stats.watched_chains==(expected==watch) && stats.reserved_pages==(expected==reserve) &&
            !stats.delayed_chains && !stats.output_bytes && direct->bytes==original,
            "Presentation claim changed page ownership");
    };
    const Claims defaults{nullptr,nullptr,nullptr},force{nullptr,nullptr,"1"};
    check(defaults,11,ordinary);
    check(defaults,12,watch);
    check(force,1,ordinary);
    check(force,2,watch);
    check({nullptr,"1","1"},12,ordinary);
    check({"1",nullptr,"1"},12,ordinary);
    check({nullptr,nullptr,"0"},12,ordinary);
    check({nullptr,nullptr,"10"},12,ordinary);
    check(force,12,ordinary,false);
    check(defaults,12,reserve,true,true);
    check({nullptr,"1","1"},12,reserve,true,true);
    check({"1",nullptr,"1"},12,ordinary,true,true);
    check(defaults,12,watch,true,true,true);
    check(defaults,12,ordinary,true,false,false,true);

    // A shared or paired range may use the initial claim list only when
    // the existing threshold and the one-word node mask both admit it.
    constexpr Word stride=sizeof(Transform);
    const auto initial=[&](Word count,bool shared,bool paired,bool expected) {
        Claims::SpherePages pages;
        pages.set();
        const auto at=page+(paired?4096u-80u:0x200u);
        const auto bytes=count*stride;
        const std::array<Fields::NodeClaim,3> rows{{
            {page,at,bytes,defaults.select(true,pages,page,at,bytes)},
            {page,page+16u,stride},{page,page+8192u-stride,stride}}};
        const std::array<std::uint16_t,3> order{1,2,0};
        const auto* first=bank.direct_page(at,4);
        const auto* second=bank.direct_page(page+4096u,4);
        const auto a=first->bytes,b=second->bytes;
        Fields fields(bank,rows,std::span(order).subspan(shared?0:2));
        require(bool(first->bytes)!=expected && bool(second->bytes)!=(paired && expected),
                "Wrong initial placement activation");
        fields.end_node_claims();
        const auto stats=fields.finish();
        require(stats.watched_chains==expected && first->bytes==a && second->bytes==b,
                "Incorrect initial placement retirement");
    };
    initial(11,true,false,false);
    initial(12,true,false,true);
    initial(32,true,false,true);
    initial(33,true,false,false);
    initial(33,false,false,true);
    initial(12,true,true,physical);
    initial(32,true,true,physical);
    initial(33,true,true,false);
    require(!observer && bank.checkpoint()==saved,"Claims escaped the presentation scope");
}

void initial_node_ownership(bool separate) {
    Bank bank;
    SourceRuntimeHostPhysicalMemory host(bank);
    constexpr Word page=0x82d89000u,next=page+4096u,nodes=next-96u;
    constexpr Word stride=sizeof(Transform),bytes=15u*stride;
    const auto mount=[&](Word at,Word n) {
        const auto start=at&0x7fffffffu;
        require(host.allocate({n,start,start+n-1u,4096,4})==at,"Initial node allocation failed");
    };
    if(separate) {
        mount(page,4096u);
        mount(next,4096u);
    } else mount(page,8192u);
    const auto saved=bank.checkpoint();
    const auto* first=bank.direct_page(page,4);
    const auto* second=bank.direct_page(next,4);
    const auto a=first->bytes,b=second->bytes;
    const auto watch=Fields::NodeClaim::Mode::watch;
    const std::array<Fields::NodeClaim,3> rows{{
        {page,nodes,bytes,watch},{page,next+1700u,bytes,watch},{page,page+128u,stride}}};
    // A constructor failure must release both slots even when the caller
    // never acquired its field owner.
    try {
        const std::array<std::uint16_t,3> order{2,0,3};
        Fields invalid(bank,rows,order);
        require(false,"Invalid node ordering was accepted");
    } catch(const std::out_of_range&) {}
    require(first->bytes==a && second->bytes==b,"Failed initialization leaked a slot");
    for(const auto order:std::array<std::array<std::uint16_t,3>,2>{{{2,0,1},{2,1,0}}}) {
        Fields fields(bank,rows,order);
        const bool paired=!separate && order[1]==0;
        require(bool(first->bytes)!=paired && !second->bytes,"Initial watch displaced an earlier owner");
        // Adjacent physical tokens must not let one interval span two
        // allocations. In either order the unrelated range remains readable.
        (void)bank.view(next+(paired?1800u:20u),1);
        require(!second->bytes,"Disjoint access canceled a watch");
        (void)bank.mutable_view(next+(paired?20u:1800u),1);
        require(first->bytes && second->bytes,"Second-page alias failed to cancel a watch");
        const auto stats=fields.finish();
        require(stats.watched_chains==1 && stats.early_accesses==1 && !stats.output_bytes &&
                first->bytes==a && second->bytes==b && bank.checkpoint()==saved,
                "Initial node range escaped its generation");
    }
}

void retained_descriptor_faults() {
    // Both halfwords are fetched before the signed size is rejected.
    // A truncated descriptor must keep the original first failing read.
    for(unsigned bytes=0;bytes<4;++bytes) {
        Bank bank;
        std::array<std::byte,4> descriptor{};
        if(bytes)bank.mount(base+0x114u,std::span(descriptor).first(bytes),
            Bank::Access::ReadWrite,"partial WORLD descriptor");
        const auto fault=[&](bool validate) {
            try {
                if(validate)multiplayer_detail::validate_world_node_bank(bank,base,true);
                else {
                    (void)bank.view(base+0x114u,2);
                    (void)bank.view(base+0x116u,2);
                }
            } catch(const std::out_of_range& e){return std::string(e.what());}
            return std::string{};
        };
        const auto expected=fault(false);
        require(!expected.empty() && fault(true)==expected,"Changed WORLD descriptor fault order");
    }
}

void nonphysical_owners() {
    constexpr Word page=0x82d89000u,bytes=7u*sizeof(chain::Matrix);
    for(unsigned kind=0;kind<4;++kind) {
        Bank bank;
        std::vector<std::byte> data(8192);
        auto shared=std::make_shared<std::vector<std::byte>>(data);
        if(kind==0) {
            bank.reserve(page,8192,4096,"sparse");
            bank.commit(page,std::span(data).first(4096));
        } else if(kind==1) {
            auto backing=std::make_shared<SourceRuntimeMemoryBacking>(shared,*shared);
            bank.mount(page,backing,Bank::Access::ReadWrite,"untyped pages");
        } else {
            bank.mount(page,data,Bank::Access::ReadWrite,"unowned");
            if(kind==3)bank.restore(bank.checkpoint());
        }
        const auto saved=bank.checkpoint();
        const auto *slot=bank.direct_page(page,4);
        const auto *initial=slot?slot->bytes:nullptr;
        Fields fields(bank);
        fields.claim_node_output(page+16u,bytes);
        const auto stats=fields.finish();
        require(!stats.watched_chains && !stats.delayed_chains && bank.direct_page(page,4)==slot &&
            (!slot || slot->bytes==initial) && bank.checkpoint()==saved,
            "High or sparse memory impersonated a live physical palette");
    }
}
// Grow both the private page index and the program arena after earlier
// owners are pending. Resolve in reverse, reusing one owner for another
// placement before ever asking for that owner's first result.
void multiple_placements() {
    constexpr unsigned owners=13,count=43,stride=sizeof(chain::Matrix),length=count*stride;
    constexpr Word mode=0x5fc0u;
    const auto nodes=[](unsigned k){return base+0x10000u+4096u*k+31u;};
    const auto orientations=[](unsigned k){return base+0x30000u+2048u*k+17u;};
    std::vector<std::byte> source(0x140000);
    const auto put=[&](Word at,Word value){std::memcpy(source.data()+at-base,&value,4);};
    put(model+0x48,count);
    put(model+0x4c,records);
    put(factory::epsilon_flag,1);
    put(factory::epsilon_value,factory::epsilon_f);
    std::mt19937 rng(421);
    for(unsigned i=1;i<count;++i)put(records+96*i+4,rng()%i);
    for(unsigned k=0;k<owners;++k) {
        for(unsigned i=0;i<13;++i)put(nodes(k)+4u*i,0x3f000000u+rng()%0x1000000u);
        for(unsigned i=0;i<8*count;++i)put(orientations(k)+4u*i,0x3f000000u+rng()%0x1000000u);
    }
    Bank bank,control;
    bank.mount(base,source,Bank::Access::ReadWrite,"placements");
    control.mount(base,source,Bank::Access::ReadWrite,"reference");
    Serial serial(bank,Serial::Visibility::CallBoundary);
    const auto saved=bank.checkpoint();
    Fields fields(bank);
    int journal=0,clear=0;
    detail::SourceRuntimeExcludedWrites capture(0x60000000u,0x60100000u,[&](auto,auto){++journal;});
    capture.capture_into(fields,{});
    source_runtime_register_write_observer(bank,&journal,std::move(capture));
    const auto build=[&](unsigned k,unsigned sample){
        const std::array outer{SourceRuntimeNativeWriteRange{0x1000,4}};
        const std::array<const void*,2> allowed{&journal,&clear};
        const auto lease=SourceRuntimeNativeWriteLease::for_call_boundary(bank,outer,serial,allowed);
        chain::Scope active({bank,serial,lease,&journal,&clear,[](const void*,Word,std::size_t){return true;}});
        factory::Frame frame(bank,mode),observed(control,mode);
        const chain::Chain input{count,nodes(k),orientations(sample),model,factory::epsilon_flag,
            factory::epsilon_value,{},mode,factory::resolve_children};
        const auto *provider=chain::Provider::current;
        require(lease && provider && provider->build(provider->context,input,&frame,factory::build_children),
            "Multiple matrix owners lost their direct window");
        for(Word i=1;i<count;++i) {
            const Word address=nodes(k)+stride*i;
            factory::orientation(observed,address,orientations(sample)+32*i);
            const Word parent=observed.r16(records+96*i+4);
            factory::product(observed,nodes(k)+stride*parent,address,address);
        }
    };
    for(unsigned k=0;k<owners;++k) {
        fields.claim_node_output(nodes(k),length);
        build(k,k);
        require(!bank.direct_page(nodes(k)+stride,1),"Pending owner unexpectedly materialized");
    }
    build(0,1);
    for(unsigned k=0;k<owners;++k)fields.claim(nodes(k)+256*4096u,1);
    fields.end_node_claims();
    source_runtime_unregister_write_observer(bank,&journal);
    require(!journal,"Private placement reached an observer");
    for(int k=owners-1;k>=0;--k) {
        if(k==5)continue;
        require(std::ranges::equal(bank.view(nodes(k),length),control.view(nodes(k),length)),
            "Another owner replaced a pending matrix source");
    }
    const auto stats=fields.finish();
    require(stats.unused_chains==1 && stats.delayed_chains==owners &&
        stats.delayed_matrices==owners*(count-1u) && serial.load()==20u*(owners+1u)*(count-1u),
        "Owner reuse changed the number of matrix transactions");
    require(bank.checkpoint()==saved,"Multiple placements escaped the display");
}
enum class Window {
    write, physical, protected_page, shared_guard, observer, wrapped, missing, rollback,
    persistent, stack, cold, split, retired, other_bank, foreign_executor, every_store, end
};
void retained_window(Window stage) {
    using Journal=detail::SourceRuntimeExcludedWrites;
    using Write=SourceRuntimeNativeWriteWindow;
    constexpr Word page=0x80001000u;
    const Word at=page+(stage==Window::split?4094u:61u);
    Bank bank,other;
    const auto storage=std::make_shared<std::vector<std::byte>>(8192);
    unsigned observed=0;
    SourceRuntimeMemoryBacking::WriteGuard guard;
    if(stage==Window::shared_guard)guard=[&](auto,auto){++observed;};
    auto backing=std::make_shared<SourceRuntimeMemoryBacking>(storage,*storage,std::move(guard));
    bank.mount(page,backing,Bank::Access::ReadWrite,"physical or shared");
    other.mount(page,std::vector<std::byte>(8192),Bank::Access::ReadWrite,"wrong owner");
    const auto original=bank.checkpoint();
    Serial serial(bank,Serial::Visibility::CallBoundary);
    detail::SourceRuntimeDirtyPages dirty(bank);
    Fields fields(bank),foreign(other);
    foreign.claim(page,1);
    if(stage!=Window::cold)fields.claim(page,1);
    if(stage==Window::split)fields.claim(page+4096,1);
    const std::array persistent{Journal::Range{at+6,at+7}};
    Journal journal(stage==Window::stack?at+7:0x60000000u,stage==Window::stack?at+8:0x60100000u,
        [&](auto,auto){++observed;});
    std::vector<Journal::Store> stores;
    std::vector<std::byte> arena;
    std::size_t bytes=0;
    if(stage==Window::rollback) {
        stores.reserve(8);
        arena.reserve(64);
        journal.capture_into({{},stores,arena,bytes,64});
    } else if(stage==Window::persistent)journal.capture_into(fields,persistent);
    else journal.capture_into(stage==Window::other_bank?foreign:fields,{});
    if(stage==Window::retired)fields.finish();
    if(stage==Window::wrapped)
        source_runtime_register_write_observer(bank,&journal,[&](auto p,auto n){journal(p,n);});
    else if(stage!=Window::missing)
        source_runtime_register_write_observer(bank,&journal,std::move(journal));
    if(stage==Window::observer)
        source_runtime_register_write_observer(bank,&observed,[&](auto,auto){++observed;});
    auto protection=std::make_shared<detail::PhysicalProtection>();
    const bool physical=stage==Window::physical || stage==Window::protected_page;
    if(physical) {
        protection->mark(page,stage==Window::protected_page);
        source_runtime_register_write_guard(bank,&protection,detail::PhysicalWriteGuard{protection,false},0x80000000ull);
    }
    std::optional<Serial> subscriber;
    if(stage==Window::every_store)subscriber.emplace(bank);
    const bool accept=stage==Window::write || stage==Window::physical;
    const auto try_block=[&] {
        const std::array outer{SourceRuntimeNativeWriteRange{0x1000,4}};
        const std::array<const void*,2> inert{&journal,&observed};
        const auto lease=SourceRuntimeNativeWriteLease::for_call_boundary(bank,outer,serial,inert);
        require(bool(lease)==(stage!=Window::every_store),"Unexpected parent lease admission");
        Write block(bank,{at,8},serial,std::span(inert).first(1),Write::WithinRenderFields{lease,&journal});
        require(bool(block)==accept,"Incorrect private fields window permission");
        if(block) {
            require(block.store_words(at,std::array{1u,2u}) && block.writes()==2 && !serial.load(),
                "Incorrect nested write serial");
            require(!block.store_words(at+2,std::array{3u,4u}),"Store escaped the private range");
        }
    };
    if(stage==Window::foreign_executor)std::async(std::launch::async,try_block).get();
    else try_block();
    require(!observed && !bytes && stores.empty() && arena.empty() && serial.load()==(accept?2u:0u),
            "Private admission touched a callback, rollback or serial");
    require(Fields::owns(bank,at,8)==accept && !Fields::owns(bank,at+8,1) && !Fields::owns(other,at,8),
            "Private admission crossed owner or range");
    require(bank.view(at,1)[0]==std::byte(accept) && bank.view(at+4,1)[0]==std::byte(accept?2:0) &&
        (*storage)[at-page]==std::byte{},"Private writes escaped to shared storage");
    unsigned marks=0;
    dirty.drain([&](auto where){require(where==page,"Wrong dirty page");++marks;});
    require(marks==unsigned(accept),"Incorrect dirty hints on private admission");
    if(physical)source_runtime_unregister_write_guard(bank,&protection);
    if(stage==Window::observer)source_runtime_unregister_write_observer(bank,&observed);
    if(stage!=Window::missing)source_runtime_unregister_write_observer(bank,&journal);
    fields.finish();
    require(bank.checkpoint()==original,"Temporary defaults modified the retained simulation");
}
enum class BoundsCase {
    ordinary, borrowed, connected, definition_alias, node_alias, unclaimed, partial_input, split_output,
    split_matrix, split_definition, unmapped_matrix, missing_secondary, guard, observer,
    wrapped, watched, persistent, delayed_node, unusual_scale, unusual_radius, physical, protected_page, end
};

void bounds_case(unsigned seed,BoundsCase which) {
    using Journal=detail::SourceRuntimeExcludedWrites;
    const bool physical=which==BoundsCase::physical || which==BoundsCase::protected_page;
    const Word base=physical?0x80001000u:0x560000u;
    constexpr Word globals=0x4ec000u,object=0x12340002u,def_tag=0x41390003u;
    const Word rows=base+0x3600u,tags=base+0x3100u,pool=base+0x3000u;
    const Word body=base+(which==BoundsCase::split_output?0xfc0u:0x200u+(seed&15u));
    const Word out=body+0x30u;
    constexpr Word capacity=0x5000;
    const Word nodes=which==BoundsCase::node_alias?out+4u:
        which==BoundsCase::split_matrix?base+0x1ffcu:
        which==BoundsCase::unmapped_matrix?base+capacity-16u:base+0x1400u+(seed%11);
    const Word definition=which==BoundsCase::definition_alias?out:
        which==BoundsCase::split_definition?base+0x2ff4u:
        which==BoundsCase::partial_input?base+capacity-0x50u:
        which==BoundsCase::missing_secondary?base+capacity-0x20u:base+0x2200u+(seed%7);
    std::mt19937 rng(seed);
    std::vector<std::byte> header(0x5000),data(capacity);
    const auto put=[&](Word address,Word value) {
        auto* to=address<base?header.data()+(address-globals):data.data()+(address-base);
        std::memcpy(to,&value,4);
    };
    for(Word i=0;i<data.size();i+=4)put(base+i,rng());
    put(factory::detail::object_pool,pool);
    put(factory::detail::tag_instances,tags);
    put(pool+0x44u,rows);
    put(rows+(object&0xffffu)*12u+8u,body);
    put(tags+(def_tag&0xffffu)*16u+8u,definition);
    put(body,def_tag);
    put(body+4u,which==BoundsCase::connected?0x100u:0);
    put(body+0xb4u,~0u);
    put(body+0x116u,nodes-body);
    constexpr std::array<Word,8> normal{0x3f800000u,0x3f7fffffu,0,0x80000000u,
        0x00800000u,0x7f7fffffu,0xbf800000u,0x40333333u};
    constexpr std::array<Word,8> unusual{1u,0x807fffffu,0x7f800000u,0xff800000u,
        0x7f801234u,0x7fc01234u,0xff801234u,0xffc00123u};
    put(definition,(seed&1u)<<28);
    if(which!=BoundsCase::missing_secondary)
        put(definition+0x20u,which==BoundsCase::unusual_radius?unusual[seed%8u]:normal[(seed/2)%8u]);
    put(nodes,which==BoundsCase::unusual_scale?unusual[seed%8u]:normal[(seed/16)%8u]);
    if(which==BoundsCase::ordinary && !(seed%3u)) {
        put(body+0xa0u,unusual[seed%8u]);
        put(nodes+0x20u,unusual[(seed+2)%8u]);
        put(definition+0x10u,unusual[(seed+3)%8u]);
    }
    if(which==BoundsCase::partial_input)data.resize(capacity-1u);
    const auto mode=0x1f80u|((seed&3u)<<13)|((seed&4u)?0x40u:0)|((seed&8u)?0x8000u:0);
    const auto host=0x1f80u|(((seed+1)&3u)<<13)|((seed&16)?0x40u:0)|((seed&32)?0x8000u:0)|(seed&63u);
    struct Outcome {
        unsigned threw{},status{},callbacks{};
        std::string exception;
        std::uint64_t stores{};
        std::array<std::byte,56> spheres;
        bool result{};
        bool operator==(const Outcome&) const=default;
    };
    const auto run=[&](bool native) {
        Outcome outcome;
        Bank bank;
        bank.mount(globals,header,Bank::Access::ReadOnly,"indices");
        bank.mount(base,data,Bank::Access::ReadWrite,"bounds");
        const auto saved=bank.checkpoint();
        Serial serial(bank,Serial::Visibility::CallBoundary);
        detail::SourceRuntimeDirtyPages dirty(bank);
        Fields fields(bank);
        if(which!=BoundsCase::unclaimed)fields.claim(body+4u,4);
        if(which==BoundsCase::delayed_node)fields.claim_node_output(nodes,3*sizeof(chain::Matrix));
        const auto prior=which==BoundsCase::borrowed?bank.view(out,48):chain::Bytes{};
        Journal capture(0x60000000u,0x60100000u,[&](auto at,auto n){fields.claim(at,n);});
        const std::array persistent{Journal::Range{out+46,out+47}};
        if(which==BoundsCase::persistent)capture.capture_into(fields,persistent);
        else capture.capture_into(fields,{});
        if(which==BoundsCase::wrapped)
            source_runtime_register_write_observer(bank,&capture,[&](auto at,auto n){capture(at,n);});
        else source_runtime_register_write_observer(bank,&capture,std::move(capture));
        const auto watch=[&](Word at,std::size_t n) {
            const auto k=outcome.callbacks++;
            const auto offset=(k<4u?k:k<8u?k+4u:k-4u)*4u;
            require(k<12 && n==4u && at==out+offset,"Incorrect sphere observer order");
            require(std::ranges::equal(bank.view(at,4),std::span(data).subspan(at-base,4)),
                "Observer missed an unwritten sphere word");
            if(seed%13u==k+1u)throw k+1u;
        };
        if(which==BoundsCase::observer)source_runtime_register_write_observer(bank,&outcome,watch);
        if(which==BoundsCase::guard)source_runtime_register_write_guard(bank,&outcome,watch,base);
        std::shared_ptr<detail::PhysicalProtection> protection;
        if(physical) {
            protection=std::make_shared<detail::PhysicalProtection>();
            protection->mark(base,which==BoundsCase::protected_page);
            source_runtime_register_write_guard(bank,&protection,detail::PhysicalWriteGuard{protection,false},0x80000000ull);
        }
        static bool attempted,used;
        attempted=used=false;
        {
            const std::array outer{SourceRuntimeNativeWriteRange{0x1000,4}};
            const std::array<const void*,2> permitted{&capture,&outcome};
            const auto lease=SourceRuntimeNativeWriteLease::for_call_boundary(bank,outer,serial,permitted);
            require(bool(lease),"Missing bounds parent lease");
            chain::Scope scope({bank,serial,lease,&capture,&which,[](const void* p,Word,std::size_t) {
                return *static_cast<const BoundsCase*>(p)!=BoundsCase::watched;
            }});
            require(chain::Provider::current && chain::Provider::current->bounds==chain::bounds,
                "Missing production bounds owner");
            auto observed=*chain::Provider::current;
            observed.bounds=[](const void* context,Word body,Word definition,Word nodes,Word fp,chain::ComposeBounds emit) {
                attempted=true;
                return used=chain::bounds(context,body,definition,nodes,fp,emit);
            };
            chain::Provider::current=native?&observed:nullptr;
            factory::Frame frame(bank,mode);
            const auto old=_mm_getcsr();
            _mm_setcsr(host);
            try {outcome.result=factory::update_bounds(frame,object);}
            catch(unsigned fault) {outcome.threw=fault;}
            catch(const std::exception& ex) {outcome.exception=ex.what();}
            outcome.status=_mm_getcsr();
            _mm_setcsr(old);
            require(frame.mxcsr()==mode,"BFF20 modified emulated SSE state");
        }
        const bool expected=native && (which==BoundsCase::ordinary || which==BoundsCase::borrowed ||
            which==BoundsCase::physical)
            && !std::getenv("HALO2_REFERENCE_FRAME_BOUNDS");
        if(attempted!=(native && which!=BoundsCase::connected) || used!=expected) {
            std::cerr<<"BFF20 seed="<<seed<<" case="<<unsigned(which)<<" attempted="<<attempted
                <<" used="<<used<<" expected="<<expected<<" exception="<<outcome.exception<<'\n';
            throw std::runtime_error("Incorrect detached bounds admission");
        }
        const bool invalid=which==BoundsCase::unmapped_matrix || which==BoundsCase::missing_secondary ||
            which==BoundsCase::protected_page;
        require(invalid==!outcome.exception.empty(),"Missing or unexpected sphere fault");
        if(which==BoundsCase::observer || which==BoundsCase::guard)
            require(outcome.threw==seed%13u && outcome.callbacks==(outcome.threw?outcome.threw:12u),
                "Lost ordered sphere callback or exception");
        if(which==BoundsCase::missing_secondary)require(serial.load()==4,"Missing primary sphere before fault");
        if(which==BoundsCase::unmapped_matrix)require(serial.load()==0,"Matrix fault changed sphere output");
        if(expected) {
            require(outcome.result && serial.load()==12 && outcome.exception.empty(),"Missing direct sphere stores");
            unsigned marks=0;
            dirty.drain([&](auto at){require(at==(out&~4095u),"Wrong sphere dirty page");++marks;});
            require(marks==1u,"Lost sphere dirty page");
        }
        outcome.stores=serial.load();
        bank.read(out-4u,outcome.spheres);
        if(!prior.empty())require(std::ranges::equal(prior,bank.view(out,48)),"Stale sphere borrower");
        if(which==BoundsCase::observer)source_runtime_unregister_write_observer(bank,&outcome);
        if(which==BoundsCase::guard)source_runtime_unregister_write_guard(bank,&outcome);
        if(physical)source_runtime_unregister_write_guard(bank,&protection);
        source_runtime_unregister_write_observer(bank,&capture);
        const auto stats=fields.finish();
        if(expected)require(stats.render_writes==13u && stats.output_bytes==0,"Wrong sphere accounting");
        require(bank.checkpoint()==saved,"Private sphere write reached simulation");
        return outcome;
    };
    const auto source=run(false);
    require(run(true)==source,"BFF20 published different words, serial, flags, fault or callback");
}

enum class RotationCase {
    separate, same, left, right, partial, crossing, frame_local, invalid_first,
    invalid_second, invalid_output, guard, observer, end
};

void codec_rotations(unsigned seed,RotationCase which) {
    std::mt19937 rng(seed);
    constexpr std::array<Word,16> edges{0u,0x80000000u,1u,0x807fffffu,0x00800000u,0x7f7fffffu,
        0x7f800000u,0xff800000u,0x7f80cafeu,0xff80beefu,0x7fc01234u,0xffc05678u,0x3f800000u,
        0xbf800000u,0x3f000000u,0x3f7fffffu};
    const auto value=[&]() -> Word {
        return seed%3u==0 ? edges[rng()%edges.size()] :
               seed%3u==1 ? Word(rng()) : 0x3e000000u+(rng()%0x3000000u)+(rng()&0x80000000u);
    };
    const factory::V4 first{value(),value(),value(),value()},second{value(),value(),value(),value()};
    const Word weight=value();
    const Word method=0x1f80u|((seed&3u)<<13)|((seed&4u)?0x40u:0)|((seed&8u)?0x8000u:0);
    const Word host=0x1f80u|(((seed+1u)&3u)<<13)|((seed&16u)?0x40u:0)|((seed&32u)?0x8000u:0)|(seed&63u);
    struct Result {
        std::array<std::byte,8192> data;
        factory::V4 norm{},local{};
        unsigned flags{},callbacks{},threw{};
        std::uint64_t stores{};
        std::string error;
        bool operator==(const Result&) const=default;
    };
    const auto execute=[&](bool native,bool blend) {
        Result answer;
        answer.data.fill(std::byte{0x73});
        Word a=base+0x211u+(seed&15u),b=base+0x870u+(seed&7u),out=base+0x1800u+(seed%5u);
        if(which==RotationCase::same)b=a;
        if(which==RotationCase::left)out=a;
        if(which==RotationCase::right)out=b;
        if(which==RotationCase::partial)out=b-5u;
        if(which==RotationCase::crossing)a=base+0xff8u;
        std::memcpy(answer.data.data()+(a-base),first.data(),16);
        std::memcpy(answer.data.data()+(b-base),second.data(),16);
        if(which==RotationCase::invalid_first)a=base+8192u-8u;
        if(which==RotationCase::invalid_second)b=base+8192u-8u;
        if(which==RotationCase::invalid_output)out=base+8192u-8u;
        Bank bank;
        bank.mount(base,answer.data,Bank::Access::ReadWrite,"rotation");
        Serial serial(bank,Serial::Visibility::CallBoundary);
        const auto watch=[&](Word at,std::size_t bytes) {
            require(at==out && bytes==16u && _mm_getcsr()==host,"Wrong rotation callback");
            require(std::ranges::equal(bank.view(out,16),std::span(answer.data).subspan(out-base,16)),
                "Rotation callback lost its preimage");
            ++answer.callbacks;
            if(seed&1u)throw 13u;
        };
        if(which==RotationCase::guard)source_runtime_register_write_guard(bank,&answer,watch,base);
        if(which==RotationCase::observer)source_runtime_register_write_observer(bank,&answer,watch);
        chain::RotationCounts counts;
        {
            const std::array outer{SourceRuntimeNativeWriteRange{0x1000,4}};
            const std::array<const void*,1> permitted{&answer};
            const auto lease=SourceRuntimeNativeWriteLease::for_call_boundary(bank,outer,serial,permitted);
            require(bool(lease),"Missing rotation parent lease");
            chain::Scope scope({bank,serial,lease,&answer,nullptr,nullptr});
            auto current=*chain::Provider::current;
            current.rotations=&counts;
            chain::Provider::current=native?&current:nullptr;
            factory::Frame frame(bank,method);
            if(which==RotationCase::frame_local) {
                a=frame.allocate(16);b=frame.allocate(16);out=a;
                frame.w128(a,first);frame.w128(b,second);
            }
            const auto prior=_mm_getcsr();
            _mm_setcsr(host);
            try {
                answer.norm=factory::normalized(frame,first);
                if(blend)factory::nlerp(frame,out,a,b,weight);
                else factory::quaternion_compose(frame,out,a,b);
                if(which==RotationCase::frame_local)answer.local=factory::load128(frame,out);
            } catch(unsigned reason) {answer.threw=reason;}
            catch(const std::exception& failure) {answer.error=failure.what();}
            answer.flags=_mm_getcsr();
            _mm_setcsr(prior);
            require(frame.mxcsr()==method && answer.flags==host,"Rotation FP state escaped");
        }
        const bool callback=which==RotationCase::guard || which==RotationCase::observer;
        if(which==RotationCase::guard)source_runtime_unregister_write_guard(bank,&answer);
        if(which==RotationCase::observer)source_runtime_unregister_write_observer(bank,&answer);
        const bool invalid=which==RotationCase::invalid_first || which==RotationCase::invalid_second;
        require((invalid || which==RotationCase::invalid_output)==!answer.error.empty() &&
                answer.callbacks==unsigned(callback) && answer.threw==((callback && (seed&1u))?13u:0u),
                "Rotation observer or fault lost");
        const bool enabled=native && !std::getenv("HALO2_REFERENCE_FRAME_CODEC_ROTATIONS");
        require(counts.normalized==enabled && counts.interpolated==(enabled && !invalid && blend) &&
                counts.products==(enabled && !invalid && !blend),"Incorrect rotation admission");
        answer.stores=serial.load();
        bank.read(base,answer.data);
        return answer;
    };
    for(bool blend:{false,true}) {
        const auto observed=execute(false,blend);
        require(execute(true,blend)==observed,"Codec rotation words, status or store differed");
    }
}

enum class Codec { normal, cold, watched, permanent, observed };

void codec(Codec mode,unsigned fault=0) {
    using Journal=detail::SourceRuntimeExcludedWrites;
    constexpr Word tracks=0x56e000u,state=0x510f30u;
    constexpr Word entry=0x12567b80u,mask=0xd3a41720u,count=0x800117ffu,flag=0xabad15efu;
    constexpr Word animation=0xcda22110u,rotations=0x5678f012u;
    std::vector<std::pair<Word,Word>> order;
    for(Word i=0;i<22;++i)order.emplace_back(tracks+i*4u,0);
    order.insert(order.end(),{{state+12,count},{state+16,count},{tracks+88,0},{tracks+92,0},
        {state+40,entry},{state+44,mask},{state+52,0},{state+56,0},{state+60,0},
        {state+32,0x3f800000u},{state+20,7},{state+24,7},{state+28,0},{state+36,animation},
        {state+48,0},{state+64,0},{state+68,0},{state+72,0},{state+76,rotations},{state+80,flag}});
    Bank bank;
    std::vector<std::byte> bitmap(4096,std::byte{0x78}),channel(4096,std::byte{0x6a});
    bank.mount(tracks,bitmap,Bank::Access::ReadWrite,"animation bitmaps");
    bank.mount(state&~4095u,channel,Bank::Access::ReadWrite,"codec state");
    const auto original=bank.checkpoint();
    Serial serial(bank,Serial::Visibility::CallBoundary);
    Fields fields(bank);
    if(mode!=Codec::cold) {
        fields.claim(tracks+96,1);
        fields.claim(state+81,1);
    }
    unsigned callbacks=0;
    Journal journal(0x60000000u,0x60100000u,[&](Word at,std::size_t size) {
        fields.claim(at,size);
    });
    const std::array permanent{Journal::Range{state+80,state+81},Journal::Range{tracks+55,tracks+56}};
    if(mode==Codec::permanent)journal.capture_into(fields,permanent);
    else journal.capture_into(fields,{});
    source_runtime_register_write_observer(bank,&journal,std::move(journal));
    if(mode==Codec::observed)
        source_runtime_register_write_observer(bank,&callbacks,[&](Word at,std::size_t n) {
            require(at==order.at(callbacks).first && n==(at==state+80?1:4),"Incorrect codec observer order");
            if(++callbacks==fault)throw fault;
        });
    auto *stats=chain::counts();
    auto old_tracks=stats?stats->tracks:0,old_channels=stats?stats->channels:0;
    bool threw=false;
    {
        const std::array outer{SourceRuntimeNativeWriteRange{0x1000,4}};
        const std::array<const void *,2> allowed{&journal,&callbacks};
        const auto lease=SourceRuntimeNativeWriteLease::for_call_boundary(bank,outer,serial,allowed);
        require(bool(lease),"Missing codec outer lease");
        chain::Scope scope({bank,serial,lease,&journal,&mode,[](const void *p,Word,std::size_t) {
            return *static_cast<const Codec *>(p)!=Codec::watched;
        }});
        factory::Frame frame(bank,0x1f80);
        try {
            require(factory::initialize_codec_channel(frame,41,7,animation,count,entry,mask,rotations,flag)==7,
                    "Incorrect initial frame clamp");
        } catch(unsigned n) {
            require(n==fault,"Wrong codec exception");
            threw=true;
        }
    }
    const auto completed=fault?fault-1:order.size();
    require(threw==(fault!=0) && callbacks==(mode==Codec::observed?completed+threw:0),"Missing codec callback");
    if(stats) {
        const bool enabled=!std::getenv("HALO2_REFERENCE_FRAME_CODEC_SETUP");
        require(stats->tracks-old_tracks==(enabled && mode==Codec::normal) &&
            stats->channels-old_channels==(enabled && (mode==Codec::normal || mode==Codec::cold)),
            "Incorrect codec field admission");
    }
    for(unsigned i=0;i<completed;++i) {
        const auto [address,value]=order[i];
        auto &page=address>=tracks?bitmap:channel;
        std::memcpy(page.data()+(address&4095u),&value,address==state+80?1:4);
    }
    // The guard has already accepted the attempted write before an
    // observer throws. Its serial advances even though its bytes do not.
    require(serial.load()==completed+threw,"Incorrect animation write serial");
    require(std::ranges::equal(bitmap,bank.view(tracks,4096)) &&
        std::ranges::equal(channel,bank.view(state&~4095u,4096)),"Incorrect animation bytes or partial write");
    if(mode==Codec::observed)source_runtime_unregister_write_observer(bank,&callbacks);
    source_runtime_unregister_write_observer(bank,&journal);
    const auto recorded=fields.finish();
    if(!fault)require(recorded.render_writes==completed+2*(mode!=Codec::cold),"Incorrect animation write count");
    require(bank.checkpoint()==original,"Animation setup modified retained simulation bytes");
}
} // namespace

int main(int argc,char** argv) try {
    for(unsigned seed=0;seed<8;++seed)
        for(unsigned k=0;k<unsigned(DeferredCase::end);++k)deferred_chain(DeferredCase(k),seed);
    std::cout<<8u*unsigned(DeferredCase::end)<<" BF640 child comparisons passed\n";
    if(argc==2 && std::string_view(argv[1])=="--deferred-children")return 0;
    chain_math_cases();
    if(argc==2 && std::string_view(argv[1])=="--chain-math")return 0;
    for(unsigned seed=0;seed<1024;++seed)codec_rotations(seed,RotationCase::separate);
    for(unsigned k=1;k<unsigned(RotationCase::end);++k)
        for(unsigned seed=0;seed<32;++seed)codec_rotations(seed,RotationCase(k));
    for(unsigned seed=0;seed<512;++seed)bounds_case(seed,BoundsCase::ordinary);
    for(unsigned k=1;k<unsigned(BoundsCase::end);++k)
        for(unsigned seed=0;seed<16;++seed)bounds_case(seed,BoundsCase(k));
    multiple_placements();
    presented_node_claims(false);
    retained_descriptor_faults();
    nonphysical_owners();
#if defined(__linux__) || defined(_WIN32)
    presented_node_claims(true);
    initial_node_ownership(false);
    initial_node_ownership(true);
    unsigned initial_cases=0;
    for(unsigned k=0;k<unsigned(PhysicalDemand::end);++k)
        for(unsigned seed=0;seed<16;++seed)for(bool staged:{false,true}) {
            const auto which=PhysicalDemand(k);
            physical_demand(seed,which,staged);
            if(which==PhysicalDemand::previous_claim || which==PhysicalDemand::split ||
               which==PhysicalDemand::split_root)continue;
            for(auto route:{NodeAdmission::shared,NodeAdmission::paired}) {
                physical_demand(seed,which,staged,nullptr,route);
                ++initial_cases;
            }
        }
    for(unsigned k=0;k<unsigned(PaletteFixture::Route::end);++k)
        for(unsigned seed=0;seed<16;++seed)
            for(bool staged:{false,true})for(bool compact:{false,true}) {
                for(auto route:{NodeAdmission::fresh,NodeAdmission::paired}) {
                    PaletteFixture palette{PaletteFixture::Route(k),compact};
                    physical_demand(seed,PhysicalDemand::preflight,staged,&palette,route);
                }
            }
    std::cout<<32u*unsigned(PhysicalDemand::end)<<" live and staged physical placement cases, "
        <<initial_cases<<" shared and paired initial claims, "
        <<128u*unsigned(PaletteFixture::Route::end)<<" model palette comparisons, ";
#endif
    for(unsigned k=0;k<unsigned(Demand::end);++k)
        for(unsigned seed=0;seed<32;++seed)demand(seed,Demand(k));
    for(unsigned i=0;i<1024;++i)test(i,Scenario::ordinary);
    for(unsigned k=1;k<unsigned(Scenario::end);++k)
        for(unsigned n=0;n<32;++n)test(n,Scenario(k));
    for(unsigned i=0;i<unsigned(Window::end);++i)retained_window(Window(i));
    for(auto mode:{Codec::normal,Codec::cold,Codec::watched,Codec::permanent})codec(mode);
    for(unsigned fail=0;fail<=42;++fail)codec(Codec::observed,fail);
    std::cout<<1024u+32u*(unsigned(RotationCase::end)-1u)<<" codec rotation pairs, "
        <<512u+16u*(unsigned(BoundsCase::end)-1u)<<" detached bounds cases, "
        <<32u*unsigned(Demand::end)<<" private placement cases, repeated placement, "
        "1024 node chains, 352 matrix refusals, 16 retained window and 47 codec checks passed\n";
    return 0;
} catch(const std::exception &ex) {
    std::cerr<<ex.what()<<'\n';
    return 1;
}
