// Generated aliases are prepared in private test storage by test_native_matrix_inputs.py.
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include <algorithm>
#include <chrono>
#include <iostream>
#include <string>
#ifdef MATRIX_RUNTIME_TIMING
#include "halo2/source_runtime_memory.hpp"
#endif
#ifdef MATRIX_ORIGINAL_CHECK
#include <fstream>
#include <nlohmann/json.hpp>
#endif
using namespace halo2;
using namespace halo2::physics_world_runtime_detail;
#include "matrix_inputs.inc"

namespace {
using Word=std::uint32_t;
using Byte=std::byte;
using Abi=SourcePhysicsContactRuntimeAbi;
using Services=SourcePhysicsWorldRuntimeServices;
using Observer=SourcePhysicsContactRecordObserver;
using Store=SourcePhysicsContactRecordStore;
constexpr std::array service_sites{0x38846eu,0x21f590u,0x33b595u};
constexpr Word base=0x61000000u,a=base+0x1100u,b=base+0x2300u,out=base+0x3400u,sp=base+0x5100u;
void require(bool ok,const char *message) {
    if(!ok)throw std::runtime_error(message);
}
void attach(Services &service,Word *pc,unsigned &callbacks) {
    service.instruction=[pc,&callbacks](Word site){++callbacks;*pc=site;};
    service.instruction_cursor={pc,nullptr,nullptr,service_sites,std::this_thread::get_id(),
                                &service.instruction.target_type(),true,true};
}
bool same_state(const Abi &l,const Abi &r) {
    if(l.gp!=r.gp || l.eflags!=r.eflags || l.fs_base!=r.fs_base || l.xmm!=r.xmm ||
       l.floating_point->mxcsr!=r.floating_point->mxcsr ||
       l.floating_point->x87_control_word!=r.floating_point->x87_control_word ||
       l.x87_status!=r.x87_status || l.x87_depth!=r.x87_depth)return false;
    for(unsigned i=0;i<l.x87_depth;++i)if(std::memcmp(&l.x87[i],&r.x87[i],10))return false;
    return true;
}

enum class Mode {
    page,view,short_a,long_b,deny_a,deny_b,no_views,stack_rebind,store_rebind,
    callback_rebind,cursor,trace,no_cursor
};
struct Case {
    Mode mode;
    Word left=a,right=b,dest=out;
    bool eligible=true;
    Word cursor_at{};
};
struct Event {
    char kind;
    Word pc,address;
    std::size_t bytes;
    bool operator==(const Event &)const=default;
};
struct Stop {};

// Mirrored ordinary pages permit physical overlap at unrelated source addresses.
// Switching backing deliberately poisons the previous mapping without freeing it.
struct Bank final:SourcePhysicsContactMemory {
    using Storage=std::array<Word,8192>;
    Storage main{},replacement{};
    Storage *active=&main;
    SourceDirectPageIndex index{};
    Word location{};
    Word *pc=&location;
    Case c;
    bool stopped{},rebound{},omit_prefix{};
    std::size_t fail{},skipped{};
    std::vector<Event> events;
    std::vector<Store> stores;
    explicit Bank(Case variant):c(variant) {
        for(Word n=0;n<13;++n) {
            put(c.left+n*4u,0x3f000000u+(n+1u)*0x54321u);
            put(c.right+n*4u,0xbf000000u+(n+1u)*0x32123u);
        }
        put(sp,0x63000000u);put(sp+4u,c.dest);
        if(c.cursor_at)pc=&main[(c.cursor_at&32767u)/4u];
        publish();
    }
    Byte *raw(){return reinterpret_cast<Byte*>(active->data());}
    const Byte *raw()const{return reinterpret_cast<const Byte*>(active->data());}
    void put(Word address,Word value) {
        for(unsigned i=0;i<4;++i)raw()[(address+i)&32767u]=Byte(value>>(i*8));
    }
    void publish() {
        const auto map=[&](Word address) {
            auto &block=index.blocks[address>>22u];
            if(!block)block=std::make_unique<SourceDirectPageIndex::Block>();
            (*block)[(address>>12u)&1023u]={raw()+(address&0x7000u),false};
        };
        if(c.mode==Mode::page || c.mode==Mode::store_rebind || c.mode==Mode::stack_rebind ||
           c.mode==Mode::callback_rebind) {map(c.left);map(c.right);}
        if(c.mode==Mode::deny_a)map(c.right);
        if(c.mode==Mode::deny_b)map(c.left);
        direct_pages_=&index;
    }
    void rebind() {
        require(!rebound,"Duplicate remap");
        replacement=main;
        main.fill(0x7fc00123u);
        active=&replacement;
        put(c.left+0x10u,0x41000001u);
        put(c.right+0x20u,0x41801111u);
        publish();
        rebound=true;
    }
    std::optional<std::span<const Byte>> try_read_view(Word address,std::size_t n)const noexcept override {
        if(n!=0x34u || (address!=c.left && address!=c.right) || c.mode==Mode::no_views ||
           (address==c.left && c.mode==Mode::deny_a) || (address==c.right && c.mode==Mode::deny_b))
            return {};
        if(address==c.left && c.mode==Mode::short_a)--n;
        if(address==c.right && c.mode==Mode::long_b)++n;
        if((address&32767u)+n>32768u)return {};
        return std::span<const Byte>(raw()+(address&32767u),n);
    }
    void event(char kind,Word address,std::size_t bytes) {
        if(omit_prefix && kind=='r' && *pc>=0x145564u && *pc<=0x1455c8u) {
            ++skipped;
            return;
        }
        events.push_back({kind,*pc,address,bytes});
        if(events.size()==fail)throw Stop{};
    }
    void read(Word address,std::span<Byte> data)const override {
        auto &bank=*const_cast<Bank*>(this);
        bank.event('r',address,data.size());
        for(std::size_t i=0;i<data.size();++i)data[i]=raw()[(address+i)&32767u];
        if((c.mode==Mode::stack_rebind && address==sp+4u) ||
           (c.mode==Mode::deny_a && address==c.left) ||
           (c.mode==Mode::deny_b && address==c.right))bank.rebind();
    }
    void write(Word address,std::span<const Byte> data)override {
        event('w',address,data.size());
        for(std::size_t i=0;i<data.size();++i)raw()[(address+i)&32767u]=data[i];
        if(c.mode==Mode::store_rebind && address==c.dest+0x28u)rebind();
    }
};

struct Counts {
    unsigned grouped{},scalar{},cases{},faults{},remaps{},callbacks{},physical{};
    void print()const {
        std::cout<<"{\"grouped\":"<<grouped<<",\"scalar\":"<<scalar<<",\"cases\":"<<cases
            <<",\"faults\":"<<faults<<",\"remaps\":"<<remaps<<",\"physical\":"<<physical
            <<",\"callback_routes\":"<<callbacks<<"}\n";
    }
};
Abi execute(Bank &bank,bool original,unsigned variant) {
    const auto &c=bank.c;
    Abi input{};
    input.gp={0xabcdef10u,c.left,c.right,0x1234u,sp,124u,55u,22u};
    input.eflags=0xad7u;
    input.x87_depth=2;input.x87_status=4u<<11u;
    input.x87[0]=1.25L;input.x87[1]=-2.5L;
    input.floating_point=SourcePhysicsFactoryFloatingPoint{0x27fu,0x1f80u|((variant%4u)<<13u)|(variant&63u)};
    for(unsigned i=0;i<8;++i)input.xmm[i]={i,~i,i+1u,i<<16u};
    Services services{};
    unsigned callbacks{};
    bool trace=true;
    const bool silent=c.mode==Mode::callback_rebind;
    if(!silent) {
        attach(services,bank.pc,callbacks);
        if(c.mode==Mode::trace)services.instruction_cursor.first_trace=&trace;
        if(c.mode==Mode::no_cursor)services.instruction_cursor={};
    }
    Observer observer=[&](const Store &value) {
        bank.event('o',value.address,value.written.size());
        bank.stores.push_back(value);
        if(c.mode==Mode::callback_rebind && value.instruction==0x1455cdu)bank.rebind();
    };
    WorldState state{bank,observer,services,SourcePhysicsContactImage::TitleUpdate15};
    state.load(input);
    try {
        if(original)reference::run_145560(state);
        else production::run_145560(state);
    } catch(const Stop&){bank.stopped=true;}
    const auto result=state.save();
    _mm_setcsr(0x1f80u);
    if(!bank.stopped)
        require(callbacks==(!silent && (original || c.mode==Mode::trace || c.mode==Mode::no_cursor)?69u:0u),
                "Instruction delivery changed");
    return result;
}

void compare(Case c,Counts &totals,bool forced) {
    const auto id=totals.cases++;
    const bool denied=c.mode==Mode::trace || c.mode==Mode::no_cursor;
    const bool grouped=c.eligible && !forced && !denied;
    std::size_t limit=0;
    for(std::size_t fail=0;fail<=limit;++fail) {
        Bank original(c),native(c);
        original.fail=native.fail=fail;
        original.omit_prefix=grouped;
        const auto expected=execute(original,true,id);
        const auto actual=execute(native,false,id);
        const bool silent=c.mode==Mode::callback_rebind;
        if(original.stopped!=native.stopped || original.stopped!=(fail!=0) ||
           !same_state(expected,actual) || *original.pc!=*native.pc ||
           *original.active!=*native.active || original.stores!=native.stores ||
           original.rebound!=native.rebound || (!silent && original.events!=native.events)) {
            std::cerr<<"matrix case "<<id<<" fail "<<fail<<" pc "<<std::hex<<*original.pc<<'/'<<*native.pc
                     <<" mxcsr "<<expected.floating_point->mxcsr<<'/'<<actual.floating_point->mxcsr<<'\n';
            throw std::runtime_error("145560 state or ordering mismatch");
        }
        if(!fail) {
            if(!silent)limit=original.events.size();
            require(original.stores.size()==9,"Unexpected matrix store count");
            if(grouped && !silent)require(original.skipped>=4,"Missing original input reads");
            if(c.mode==Mode::deny_a || c.mode==Mode::deny_b || c.mode==Mode::stack_rebind ||
               c.mode==Mode::store_rebind || silent) {
                require(native.rebound,"Missing remap");
                ++totals.remaps;
            }
        } else ++totals.faults;
        if(denied)++totals.callbacks;
        else if(fail!=1)++(grouped?totals.grouped:totals.scalar); // ESP+4 can fail before admission.
    }
}
void compare_inputs(Counts &totals,bool forced) {
    for(auto mode:{Mode::page,Mode::view,Mode::stack_rebind,Mode::store_rebind,Mode::callback_rebind,
                   Mode::trace,Mode::no_cursor})compare({mode},totals,forced);
    for(auto mode:{Mode::short_a,Mode::long_b,Mode::deny_a,Mode::deny_b,Mode::no_views})
        compare({mode,a,b,out,false},totals,forced);
    for(auto mode:{Mode::page,Mode::view}) {
        for(Word shift=0;shift<4;++shift) {
            for(Word dest:{a,a+4,a-8,a+28,b,b-4,b-12,b-28,b-48,b+0x100000u-12u,sp,sp+4u})
                compare({mode,a+shift,b+shift,dest+shift},totals,forced);
            compare({mode,a+shift,a+shift,a+shift},totals,forced);
            compare({mode,b+shift,b+shift+12u,b+shift-8u},totals,forced);
            compare({mode,base+0x1fe0u+shift,base+0x2ff0u+shift},totals,forced);
        }
    }
    compare({Mode::page,0xffffffccu,b},totals,forced);
    compare({Mode::page,0xffffffcdu,b,out,false},totals,forced);
    compare({Mode::view,a,0xfffffff8u,out,false},totals,forced);
    for(Word cursor:{a,a+48u,b,b+48u})compare({Mode::cursor,a,b,out,false,cursor},totals,forced);
    compare({Mode::page,a+3u,b,out,false,a},totals,forced);
    compare({Mode::view,a,b+1u,out,false,b+52u},totals,forced);
    compare({Mode::page,a,b,out,true,b+52u},totals,forced);
}

#ifdef MATRIX_ORIGINAL_CHECK
using Json=nlohmann::json;
std::vector<Byte> decode(const std::string &hex) {
    std::vector<Byte> data;
    const auto digit=[](char c){return c>='a'?c-'a'+10:c-'0';};
    for(std::size_t i=0;i<hex.size();i+=2)data.push_back(Byte((digit(hex[i])<<4)|digit(hex[i+1])));
    return data;
}
struct OriginalBanks final:SourcePhysicsContactMemory {
    std::map<Word,std::vector<Byte>> regions;
    explicit OriginalBanks(const Json &row) {
        for(const auto &bank:row.at("banks"))regions.emplace(bank.at("address").get<Word>(),decode(bank.at("before")));
    }
    std::optional<std::span<const Byte>> try_read_view(Word address,std::size_t bytes)const noexcept override {
        auto pos=regions.upper_bound(address);
        if(pos==regions.begin())return {};
        --pos;
        const auto offset=address-pos->first;
        if(offset+bytes>pos->second.size())return {};
        return std::span(pos->second).subspan(offset,bytes);
    }
    void read(Word address,std::span<Byte> dst)const override {
        const auto bytes=try_read_view(address,dst.size()).value();
        std::memcpy(dst.data(),bytes.data(),dst.size());
    }
    void write(Word address,std::span<const Byte> src)override {
        require(try_read_view(address,src.size()).has_value(),"Physical output outside fixture");
        auto pos=std::prev(regions.upper_bound(address));
        std::memcpy(pos->second.data()+(address-pos->first),src.data(),src.size());
    }
};
void replay(const char *fixture,Counts &totals,bool forced) {
    std::ifstream file(fixture);
    const auto rows=Json::parse(file);
    require(rows.size()==192,"Incomplete i386 product corpus");
    for(const auto &row:rows) {
        OriginalBanks memory(row);
        Abi input{};
        input.gp=row.at("gp");input.eflags=row.at("eflags");input.xmm=row.at("xmm");
        input.x87_depth=row.at("live_x87").size();
        for(unsigned i=0;i<input.x87_depth;++i) {
            const auto bytes=decode(row.at("live_x87")[i]);
            std::memcpy(&input.x87[i],bytes.data(),10);
        }
        const auto set_fp=[](Abi &state,const Json &words) {
            state.floating_point=SourcePhysicsFactoryFloatingPoint{words[0].get<std::uint16_t>(),words[2].get<Word>()};
            state.x87_status=words[1];
        };
        set_fp(input,row.at("before_fp"));
        Abi expected=input;
        expected.gp=row.at("final_gp");expected.eflags=row.at("final_eflags");
        expected.xmm=row.at("final_xmm");set_fp(expected,row.at("final_fp"));
        std::vector<Store> stores,observed;
        for(const auto &entry:row.at("writes"))
            stores.push_back({entry.at("instruction"),entry.at("address"),decode(entry.at("before")),decode(entry.at("written"))});
        Services services{};
        Word pc{};
        unsigned callbacks{};
        attach(services,&pc,callbacks);
        Observer observer=[&](const Store &event) {
            require(event.instruction==pc,"Wrong original store PC");
            observed.push_back(event);
        };
        WorldState state{memory,observer,services,SourcePhysicsContactImage::TitleUpdate15};
        state.load(input);
        production::run_145560(state);
        const auto result=state.save();
        _mm_setcsr(0x1f80u);
        if(!same_state(expected,result) || observed!=stores || callbacks || pc!=0x14566eu) {
            std::cerr<<"Original matrix "<<row.at("id")<<" GP "<<(expected.gp==result.gp)
                <<" XMM "<<(expected.xmm==result.xmm)<<" flags "<<expected.eflags<<'/'<<result.eflags
                <<" x87 "<<expected.x87_status<<'/'<<result.x87_status<<" stores "<<(observed==stores)
                <<" MXCSR "<<expected.floating_point->mxcsr<<'/'<<result.floating_point->mxcsr<<'\n';
            throw std::runtime_error("Physical matrix replay mismatch");
        }
        for(const auto &bank:row.at("banks"))
            require(memory.regions.at(bank.at("address").get<Word>())==decode(bank.at("after")),
                    "Physical matrix final bytes differ");
        ++totals.physical;
        ++(forced?totals.scalar:totals.grouped);
    }
}
#endif

#ifdef MATRIX_RUNTIME_TIMING
// Time the same live bank, native ABI and store owner in both modes. Advance
// through 32 disjoint input pairs without a test event log or observer.
void benchmark() {
    SourceRuntimeMemory memory;
    std::array<Byte,24576> bytes{};
    for(unsigned i=0;i<bytes.size();i+=4) {
        const Word value=0x3f000000u+i*13u;
        std::memcpy(bytes.data()+i,&value,4);
    }
    std::memcpy(bytes.data()+(sp-base)+4,&out,4);
    memory.mount(base,bytes,SourceRuntimeMemory::Access::ReadWrite,"matrix benchmark");
    require(memory.direct_page(a,52) && memory.direct_page(b,52),"Direct input pages unavailable");
    Observer observer;
    Services services{};
    Word pc{};
    unsigned callbacks{};
    attach(services,&pc,callbacks);
    WorldState state{memory,observer,services,SourcePhysicsContactImage::TitleUpdate15};
    state.load(Abi{});
    constexpr unsigned count=200000;
    const auto batch=[&](unsigned iterations) {
        for(unsigned n=0;n<iterations;++n) {
            state.gp[1]=a+(n&31u)*64u;
            state.gp[2]=b+((n*7u)&31u)*64u;
            state.gp[4]=sp;
            production::run_145560(state);
        }
    };
    batch(1024);
    const auto start=std::chrono::steady_clock::now();
    batch(count);
    const auto elapsed=std::chrono::steady_clock::now()-start;
    require(!callbacks && pc==0x14566eu,"Benchmark did not stay native");
    Word checksum{};
    for(const auto byte:memory.view(out,52))checksum=checksum*31u+Word(byte);
    std::cout<<"{\"count\":"<<count<<",\"checksum\":"<<checksum<<",\"ns_per_call\":"
             <<std::chrono::duration<double,std::nano>(elapsed).count()/count<<"}\n";
}
#endif
}
int main(int argc,char **argv)try {
#ifdef MATRIX_RUNTIME_TIMING
    if(argc==2 && std::string(argv[1])=="--benchmark") {benchmark();return 0;}
#endif
    const auto *flag=std::getenv("HALO2_REFERENCE_MATRIX_INPUTS");
    const bool forced=flag && *flag;
    Counts totals{};
    compare_inputs(totals,forced);
#ifdef MATRIX_ORIGINAL_CHECK
    require(argc==2,"Missing physical fixture");
    replay(argv[1],totals,forced);
#endif
    totals.print();
    return 0;
} catch(const std::exception &error) {
    std::cerr<<error.what()<<'\n';
    return 1;
}
