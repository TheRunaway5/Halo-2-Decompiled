// Compare the frame's exact 2835B0 sample with the ordered TU1.5
// implementation. Keep fallback callbacks, policy checks and faults live.
#include "gameplay/objects/native_object_factory_nodebuild_tu15.cpp"
#include "physics/runtime/native_tu15_frame_codec_kernel.hpp"
#include "halo2/detail/source_runtime_excluded_writes.hpp"
#include "halo2/detail/source_runtime_physical_guard.hpp"
#include <future>
#include <iostream>
#include <random>
#include <stdexcept>

namespace {
using namespace halo2;
namespace codec=native_frame_codec;
namespace chain=native_frame_nodes;
namespace factory=native_object_factory_tu15;
using Word=std::uint32_t;
using Bytes=std::vector<std::byte>;
using Bank=SourceRuntimeMemory;
using Serial=SourceRuntimeWriteSerial;
using Lease=SourceRuntimeNativeWriteLease;
using Range=SourceRuntimeNativeWriteRange;
using Fields=detail::SourceRuntimeRenderFields;
using Journal=detail::SourceRuntimeExcludedWrites;
constexpr Word state=0x510f30u,tracks=0x56e000u,orientation=0x4e8bc0u;
constexpr Word animation=0x100100u,header=0x100200u,data=0x110000u,table=0x48c33cu;
constexpr Word format=2u;
constexpr std::array fields{Range{state+0x64u,16},Range{0x510f10u,16},Range{orientation,16}};
constexpr std::array outer{Range{0x60001000u,4}};

void require(bool value,const char* why) {
    if(!value)throw std::runtime_error(why);
}
enum class Case { ordinary,cold,repeat,partial_tracks,partial_state,watched_state,
                  watched,observer,guard,every_store,permanent,rebind,double_pass,bad_data,
                  short_keys,short_table,alias_header,alias_output,alias_flags,alias_keys };
struct Result {
    Bytes live,retired;
    std::vector<std::pair<Word,std::size_t>> order;
    std::uint64_t serial{},recorded{};
    std::string failure;
    Word mxcsr{},host{};
    bool operator==(const Result&) const=default;
};
struct Captures {
    codec::Counts old;
    bool placement;
    explicit Captures(bool priv):old(*codec::counts(priv)),placement(priv){}
    codec::Counts delta() const {
        const auto row=*codec::counts(placement);
        return {row.setups-old.setups,row.selections-old.selections,row.rotations-old.rotations,
                row.declined-old.declined,row.stores-old.stores};
    }
};

Result sample(unsigned seed,Case mode,bool placement,bool direct,unsigned stop,codec::Counts& measured) {
    Bank bank;
    std::vector<std::pair<Word,std::size_t>> pages;
    std::mt19937 random(seed+1);
    const auto mount=[&](Word address,std::size_t bytes) {
        Bytes row(bytes);
        for(auto& b:row)b=std::byte(random());
        bank.mount(address,row,Bank::Access::ReadWrite,"codec");
        pages.emplace_back(address,bytes);
    };
    mount(state&~4095u,4096);
    mount(orientation&~4095u,4096);
    mount(tracks,4096);
    mount(animation&~4095u,4096);
    mount(table&~4095u,mode==Case::short_table?(table&4095u)+format*40u+6u:4096);
    mount(data,4096);
    auto write=[&](Word at,auto value) {
        std::memcpy(bank.mutable_view(at,sizeof(value)).data(),&value,sizeof(value));
    };
    const bool first=mode==Case::double_pass;
    const Word start=first?0x100u:0;
    const Word out=mode==Case::alias_output?state+0x20u:orientation;
    const Word base=mode==Case::bad_data?0x200000u:mode==Case::short_keys?data+0xfd8u:
                    mode==Case::alias_keys?state+0x64u-0x28u:data;
    const Word desc=mode==Case::alias_header?state+0x30u:header;
    const Word stream=mode==Case::alias_flags?state+0x64u:data+0x220u;
    write(animation+0x10u,std::uint8_t(!first));
    write(animation+0x13u,std::uint8_t(1));
    write(animation+0x14u,std::uint16_t(4));
    write(animation+0x64u,0u);
    write(desc,std::uint8_t(0));
    write(desc+6u,std::uint16_t(start));
    write(desc+12u,stream-base-start);
    if(mode!=Case::bad_data)write(base,std::uint8_t(format));
    write(data+start,std::uint8_t(format));
    write(stream,std::uint8_t(!first));
    write(stream+4u,std::uint8_t(0));write(stream+8u,std::uint8_t(0));
    if(mode!=Case::short_table) {
        write(table+format*40u,std::array{0x296680u,0x296410u,0x2cec60u,0x296450u,0x296540u,0x296620u});
    }
    if(seed%5u==1u)write(orientation,std::array{0u,0x80000000u,0x7f800000u,0x7fc12123u});
    if(seed%5u==2u)write(orientation,std::array{0x7f812345u,0x00800000u,0x00000001u,0xff800000u});
    if(seed%5u==3u)write(data+0x28u,std::array<Word,4>{});
    const auto snapshot=[&] {
        Bytes bytes;
        for(auto [at,n]:pages) {
            const auto part=bank.view(at,n);
            bytes.insert(bytes.end(),part.begin(),part.end());
        }
        return bytes;
    };
    Result result;
    const bool observe=mode==Case::observer || mode==Case::guard;
    Serial serial(bank,mode==Case::every_store?Serial::Visibility::EveryStore:Serial::Visibility::CallBoundary);
    std::optional<Fields> output;
    Journal journal(0x60000000u,0x60100000u,[&](Word at,std::size_t width) {output->claim(at,width);});
    const std::array persistent{Journal::Range{orientation,orientation+16u},Journal::Range{state+0x38u,state+0x39u}};
    if(placement) {
        output.emplace(bank);
        if(mode!=Case::cold && mode!=Case::repeat) {
            output->claim(tracks,mode==Case::partial_tracks?0x5fu:0x60u);
            output->claim(state+0x0cu,mode==Case::partial_state?0x44u:0x45u);
            for(auto field:fields)output->claim(field.address,field.bytes);
        }
        if(mode==Case::permanent)journal.capture_into(*output,persistent);
        else journal.capture_into(*output,{});
        source_runtime_register_write_observer(bank,&journal,std::move(journal));
    }
    const auto capture=[&](Word at,std::size_t width) {
        result.order.emplace_back(at,width);
        if(stop==result.order.size())throw stop;
    };
    if(mode==Case::observer)source_runtime_register_write_observer(bank,&result,capture);
    if(mode==Case::guard)source_runtime_register_write_guard(bank,&result,capture);
    auto clear=[](const void* p,Word at,std::size_t size) {
        const auto test=*static_cast<const Case*>(p);
        return test!=Case::watched && !(test==Case::watched_state && at<=state+0x50u && at+size>state+0x50u);
    };
    Captures counts(placement);
    const auto run=[&](const Lease* lease) {
        std::optional<codec::Scope> scope;
        if(direct)scope.emplace(codec::Owner{bank,serial,&mode,clear,lease,placement?&journal:nullptr});
        const auto control=0x1f80u|((seed&3u)<<13)|((seed&4u)?0x40u:0u)|((seed&8u)?0x8000u:0u);
        factory::Frame f(bank,control);
        const auto block=f.allocate(12);
        f.w32(block,base);f.w32(block+4,desc);f.w32(block+8,1u);
        if(mode==Case::rebind) {
            Bytes fresh(4096);
            std::ranges::copy(bank.view(data,4096),fresh.begin());
            fresh[0x29]^=std::byte{0x73};
            bank.release(data);
            bank.mount(data,fresh,Bank::Access::ReadWrite,"replacement keys");
        }
        const auto saved=_mm_getcsr();
        _mm_setcsr(0x1f81u);
        try {
            if(mode==Case::repeat)
                factory::codec_setup(f,block,0u,0x3f800000u,0,animation,2,0,0,out,0,0,0,0);
            factory::codec_setup(f,block,0x3fc00000u,0x3f800000u,0,animation,1,0,0,out,seed&1u,0,0,0);
        } catch(unsigned n) {
            require(n==stop && observe,"Unexpected callback stop");
            result.failure="callback";
        } catch(const std::exception& e) {
            result.failure=e.what();
        }
        result.host=_mm_getcsr();
        _mm_setcsr(saved);
        result.mxcsr=f.mxcsr();
    };
    if(placement) {
        const std::array<const void*,2> allowed{&journal,&result};
        const auto lease=Lease::for_call_boundary(bank,outer,serial,allowed);
        require(bool(lease),"Missing placement lease");
        chain::Scope held({bank,serial,lease,&journal,&mode,clear});
        run(&lease);
    } else run(nullptr);
    measured=counts.delta();
    result.serial=serial.load();
    result.live=snapshot();
    if(mode==Case::observer)source_runtime_unregister_write_observer(bank,&result);
    if(mode==Case::guard)source_runtime_unregister_write_guard(bank,&result);
    if(placement) {
        source_runtime_unregister_write_observer(bank,&journal);
        const auto stats=output->finish();
        result.recorded=stats.render_writes;
        result.retired=snapshot();
    }
    require(!codec::Provider::current && !chain::Provider::current,"Escaped sampling context");
    return result;
}

unsigned comparisons{},faults{},writes{},observations{},placement_setups{},windows{};
unsigned compare(unsigned seed,Case mode,bool placement,unsigned stop=0) {
    codec::Counts empty,counts;
    const auto expected=sample(seed,mode,placement,false,stop,empty);
    const auto actual=sample(seed,mode,placement,true,stop,counts);
    if(expected!=actual) {
        std::cerr<<"seed="<<seed<<" mode="<<unsigned(mode)<<" placement="<<placement<<" stop="<<stop
                 <<" serial "<<expected.serial<<"/"<<actual.serial<<" render "<<expected.recorded<<"/"<<actual.recorded
                 <<" fault "<<expected.failure<<"/"<<actual.failure<<"\n";
        throw std::runtime_error("Sampler differs from ordered codec");
    }
    ++comparisons;
    faults+=!actual.failure.empty();
    writes+=counts.stores;
    if(placement)placement_setups+=counts.setups;
    observations+=actual.order.size();
    if(stop)require(actual.failure=="callback" && actual.order.size()==stop,"Incorrect interruption");
    const bool enabled=!codec::reference();
    if(mode==Case::ordinary || mode==Case::rebind) {
        require(actual.failure.empty() && actual.serial>=60u,"Expected a complete rotation");
        const bool layer=enabled && !std::getenv("HALO2_REFERENCE_FRAME_CODEC_ROTATIONS");
        require(counts.setups==enabled && counts.selections==enabled && counts.rotations==layer &&
                counts.stores==42u*counts.setups+7u*counts.selections+9u*counts.rotations,
                "Missing checked codec operation");
    }
    if(mode==Case::repeat)
        require(actual.failure.empty() && actual.serial>=120u && counts.setups==enabled,
                "Only the second sample may reuse both complete placement fields");
    if(mode==Case::cold || mode==Case::permanent || mode==Case::partial_tracks ||
       mode==Case::partial_state || mode==Case::watched_state)
        require(!counts.setups,"Incomplete or watched channel was reset directly");
    if(mode==Case::observer || mode==Case::guard || mode==Case::watched || mode==Case::every_store)
        require(!counts.stores,"Bypassed observation or receipt");
    if(mode==Case::cold || mode==Case::permanent || mode==Case::alias_output || mode==Case::alias_flags ||
       mode==Case::alias_keys || mode==Case::short_keys)require(!counts.rotations,"Stale rotation admission");
    if(mode==Case::permanent || mode==Case::alias_header || mode==Case::short_table || mode==Case::bad_data)
        require(!counts.selections,"Stale descriptor admission");
    if(mode==Case::short_keys || mode==Case::short_table || mode==Case::bad_data)
        require(!actual.failure.empty(),"Missing input fault");
    return unsigned(actual.order.size());
}

// A channel can see different backing, observers and write policies
// between resource loading, decoder selection and rotation delivery.
void sampling_boundaries() {
    Bank bank,other;
    for(auto at:{state&~4095u,orientation&~4095u,tracks,header&~4095u,data})
        bank.mount(at,Bytes(4096),Bank::Access::ReadWrite,"sampling fields");
    auto decoder_table=[&](Word rotation) {
        Bytes rows(4096);
        const std::array decoders{rotation,0x296410u,0x2cec60u};
        std::memcpy(rows.data()+(table&4095u),decoders.data(),sizeof(decoders));
        bank.mount(table&~4095u,rows,Bank::Access::ReadOnly,"decoder table");
    };
    decoder_table(0x296680u);
    factory::Frame f(bank,0x1f80);
    f.w32(header+12u,0x200u);
    f.w8(data+0x200u,1);
    Serial serial(bank,Serial::Visibility::CallBoundary);
    bool clear=true;
    const codec::Owner owner{bank,serial,&clear,[](const void* p,Word,std::size_t) {
        return *static_cast<const bool*>(p);
    }};
    codec::Scope scope(owner);
    const auto* p=codec::Provider::for_memory(bank);
    require(!codec::Provider::for_memory(other),"Foreign codec scope");
    if(codec::reference()) {
        require(!p,"Reference unexpectedly admitted codec");
        return;
    }
    require(p && p->initialize,"Missing live codec scope");
    {
        codec::Scope nested(owner);
        require(!codec::Provider::for_memory(bank),"Nested sample retained outer provider");
    }
    require(p==codec::Provider::for_memory(bank),"Outer provider not restored");
    const codec::Block block{data,header,1};
    const auto select=[&] {return p->select(p->context,block,false,false);};
    require(p->initialize(p->context,{0,0,1,animation,orientation,0},1) && select() &&
            f.r32(state+0x34u)==0x296680u && serial.load()==49,"First decoder selection");
    bank.release(table&~4095u);
    require(!select() && serial.load()==49,"Read stale decoder bytes");
    decoder_table(0x296450u);
    unsigned calls=0;
    source_runtime_register_write_observer(bank,&calls,[&](Word,std::size_t){++calls;});
    require(!select() && !calls && serial.load()==49,"Reused expired write permission");
    source_runtime_unregister_write_observer(bank,&calls);
    clear=false;
    require(!select() && serial.load()==49,"Reused expired receipt");
    clear=true;
    require(select() && f.r32(state+0x34u)==0x296450u && serial.load()==56,"Missing replacement decoder");
    require(!p->select(p->context,{data,state+0x30u,1},false,false) &&
            !p->select(p->context,{state+0x3cu,header,1},true,false) &&
            !p->select(p->context,{data,0xfffffffcu,1},true,false) && serial.load()==56,
            "Aliased or overflowing descriptor");
    if(std::getenv("HALO2_REFERENCE_FRAME_CODEC_ROTATIONS"))return;
    const auto layer=[&] {return p->layer(p->context,f.mxcsr(),factory::sample_rotation);};
    f.w32(state+0x30u,orientation-0x28u);
    require(!layer() && serial.load()==57,"Aliased rotation keys");
    f.w32(state+0x30u,data);
    f.w32(state+0x44u,state+0x64u);
    require(!layer() && serial.load()==59,"Aliased rotation mask");
    f.w32(state+0x44u,data+0x204u);
    source_runtime_register_write_guard(bank,&calls,[&](Word,std::size_t){++calls;});
    require(!layer() && !calls && serial.load()==60,"Intervening guard ignored");
    source_runtime_unregister_write_guard(bank,&calls);
    require(layer() && serial.load()==69,"Current rotation was not admitted");
}

enum class WindowCase {
    accepted, unwinding, width, partial, crossing, alias, stack, persistent, observer, wrapper,
    retired, wrong_bank, wrong_key, wrong_thread, stale, physical, read_only, every_store, end
};

// Exercise admission independently of codec input validation. A refusal
// on any one field must preserve the other fields and the journal.
template<std::size_t N>
void window(WindowCase test,unsigned index) {
    using Window=SourceRuntimeNativeWriteWindow;
    constexpr Word begin=0x80002000u;
    Bank bank,other;
    const Bytes initial(8192,std::byte{0xca});
    bank.mount(begin,initial,Bank::Access::ReadWrite,"codec outputs");
    other.mount(begin,initial,Bank::Access::ReadWrite,"foreign fields");
    std::array<Range,N> ranges;
    if constexpr(N==2)ranges={Range{begin+31,0x60u},Range{begin+4333,0x45u}};
    else ranges={Range{begin+31,16},Range{begin+1101,16},Range{begin+4333,16}};
    if(test==WindowCase::crossing)ranges[index].address=begin+4092;
    if(test==WindowCase::alias) {
        const auto& peer=ranges[(index+1)%N];
        ranges[index].address=peer.address+Word(peer.bytes)-1u;
    }
    if(test==WindowCase::width)--ranges[index].bytes;
    const Word at=ranges[index].address;
    const Word last=at+Word(ranges[index].bytes)-1u;
    Serial serial(bank,Serial::Visibility::CallBoundary);
    Fields fields(bank),foreign(other);
    for(unsigned i=0;i<N;++i) {
        fields.claim(ranges[i].address,ranges[i].bytes-(test==WindowCase::partial && i==index));
        foreign.claim(ranges[i].address,ranges[i].bytes);
    }
    unsigned observed{};
    const Word stack=test==WindowCase::stack?at+13:0x60001000u;
    Journal journal(stack,stack+1,[&](Word,std::size_t){++observed;});
    const std::array permanent{Journal::Range{at+14,at+15}};
    if(test==WindowCase::persistent)journal.capture_into(fields,permanent);
    else journal.capture_into(test==WindowCase::wrong_bank?foreign:fields,{});
    if(test==WindowCase::retired)fields.finish();
    if(test==WindowCase::wrapper)
        source_runtime_register_write_observer(bank,&journal,[&](Word p,std::size_t n){journal(p,n);});
    else source_runtime_register_write_observer(bank,&journal,std::move(journal));
    if(test==WindowCase::observer)
        source_runtime_register_write_observer(bank,&observed,[&](Word,std::size_t){++observed;});
    if(test==WindowCase::stale) {
        source_runtime_unregister_write_observer(bank,&journal);
        source_runtime_register_write_observer(bank,&journal,[&](Word,std::size_t){++observed;});
    }
    const bool physical=test==WindowCase::physical || test==WindowCase::read_only;
    auto protection=std::make_shared<detail::PhysicalProtection>();
    if(physical) {
        protection->mark(at&~4095u,test==WindowCase::read_only);
        source_runtime_register_write_guard(bank,&protection,detail::PhysicalWriteGuard{protection,false},0x80000000ull);
    }
    std::optional<Serial> subscriber;
    if(test==WindowCase::every_store)subscriber.emplace(bank);
    const bool accept=test==WindowCase::accepted || test==WindowCase::physical || test==WindowCase::unwinding;
    const std::array<const void*,2> allowed{&journal,&observed};
    {
        const auto parent=Lease::for_call_boundary(bank,outer,serial,allowed);
        require(bool(parent)==(test!=WindowCase::every_store),"Incorrect parent observer policy");
        const auto attempt=[&] {
            Window block(bank,ranges,serial,std::span(allowed).first(1),Window::WithinCall{parent},
                         allowed[test==WindowCase::wrong_key?1:0]);
            require(bool(block)==accept,"Incorrect placement field admission");
            if(!block)return;
            require(!block.store_words(last-14u,std::array<Word,4>{}),"Subspan escaped field");
            for(const auto& range:ranges) {
                require(block.store_words(range.address,std::array{1u,2u,3u,4u}) && !serial.load(),
                        "Incorrect call-boundary counter");
                if(test==WindowCase::unwinding)throw 1u;
            }
        };
        try {
            if(test==WindowCase::wrong_thread)std::async(std::launch::async,attempt).get();
            else attempt();
            require(test!=WindowCase::unwinding,"Missing exception");
        } catch(unsigned n) {require(test==WindowCase::unwinding && n==1,"Unexpected interruption");}
    }
    const auto published=!accept?0u:test==WindowCase::unwinding?1u:N;
    require(!observed && serial.load()==4u*published,"Incorrect placement callback count or serial");
    auto expected=initial;
    constexpr std::array values{1u,2u,3u,4u};
    for(unsigned i=0;i<published;++i)std::memcpy(expected.data()+(ranges[i].address-begin),values.data(),16);
    require(std::ranges::equal(bank.view(begin,8192),expected),"Incorrect interrupted prefix");
    if(test==WindowCase::partial)require(!Fields::owns(bank,last,1),"Refusal claimed private bytes");
    if(physical)source_runtime_unregister_write_guard(bank,&protection);
    if(test==WindowCase::observer)source_runtime_unregister_write_observer(bank,&observed);
    source_runtime_unregister_write_observer(bank,&journal);
    fields.finish();
    require(std::ranges::equal(bank.view(begin,8192),initial),"Temporary sample escaped the frame");
    ++windows;
}
} // namespace

int main() {
    try {
        if(setenv("HALO2_NATIVE_FRAME_TICK_STATS","1",1))return 2;
        sampling_boundaries();
        for(unsigned i=0;i<unsigned(WindowCase::end);++i) {
            for(unsigned field=0;field<2u;++field)window<2>(WindowCase(i),field);
            for(unsigned field=0;field<3u;++field)window<3>(WindowCase(i),field);
        }
        for(bool priv:{false,true}) {
            for(unsigned i=0;i<128u;++i)compare(i,Case::ordinary,priv);
            for(auto mode:{Case::watched,Case::double_pass,Case::short_table,Case::short_keys,Case::bad_data,
                           Case::alias_header,Case::alias_flags,Case::alias_output,Case::alias_keys})
                compare(1,mode,priv);
            if(priv) {
                for(auto mode:{Case::cold,Case::permanent,Case::partial_tracks,Case::partial_state,
                               Case::watched_state,Case::repeat})compare(1,mode,true);
            } else {
                compare(1,Case::rebind,false);
                compare(1,Case::every_store,false);
            }
            for(auto mode:{Case::observer,Case::guard}) {
                if(priv && mode==Case::guard)continue;
                const auto n=compare(1,mode,priv);
                require(n>=60,"No interrupted codec stores");
                for(unsigned i=1;i<=n;++i)compare(1,mode,priv,i);
            }
        }
        std::cout<<"PASS TU1.5 sampled codec comparisons="<<comparisons<<" faults="<<faults
                 <<" direct stores="<<writes<<" observed stores="<<observations
                 <<" placement setups="<<placement_setups<<" windows="<<windows<<"\n";
        return 0;
    } catch(const std::exception& e) {
        std::cerr<<"FAIL "<<e.what()<<"\n";
        return 1;
    }
}
