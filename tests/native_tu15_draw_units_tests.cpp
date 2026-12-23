#include "halo2/native_tu15_draw_units.hpp"
#include "halo2/detail/native_tu15_model_unit_read.hpp"
#include "halo2/native_tu15_sphere_rectangle.hpp"
#include "halo2/native_tu15_light_parent_biped.hpp"
#include "halo2/native_tu15_render_prepare.hpp"
#include "halo2/source_geometry_resource_request.hpp"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <iostream>
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
#include <xmmintrin.h>
#endif
using namespace halo2;
using J=nlohmann::json;
namespace {
struct Memory:SourcePhysicsContactMemory {
    struct Bank {std::uint32_t address;std::vector<std::byte> bytes;};
    std::vector<Bank> banks;mutable J reads=J::array();J writes=J::array();
    std::span<const std::byte> view(std::uint32_t at,std::size_t size)const {
        for(const auto& b:banks)if(at>=b.address&&std::uint64_t(at-b.address)+size<=b.bytes.size())
            return std::span(b.bytes).subspan(at-b.address,size);
        throw std::runtime_error("Unmapped NativeRenderLighting read at "+std::to_string(at));
    }
    std::span<std::byte> view(std::uint32_t at,std::size_t size) {
        for(auto& b:banks)if(at>=b.address&&std::uint64_t(at-b.address)+size<=b.bytes.size())
            return std::span(b.bytes).subspan(at-b.address,size);
        throw std::runtime_error("Unmapped NativeRenderLighting write at "+std::to_string(at));
    }
    void read(std::uint32_t at,std::span<std::byte> bytes)const override {
        const auto from=view(at,bytes.size());std::copy(from.begin(),from.end(),bytes.begin());
        reads.push_back(J::array({at,bytes.size()}));
    }
    void write(std::uint32_t at,std::span<const std::byte> bytes)override {
        auto into=view(at,bytes.size());std::copy(bytes.begin(),bytes.end(),into.begin());
        writes.push_back(J::array({at,bytes.size()}));
    }
    void put(std::uint32_t at,std::uint32_t value,unsigned size=4) {
        std::array<std::byte,4> bytes{};for(unsigned i=0;i<4;++i)bytes[i]=std::byte(value>>(8*i));
        write(at,std::span(bytes).first(size));
    }
};
std::uint32_t get(const Memory& m,std::uint32_t at) {
    std::array<std::byte,4> bytes{};m.read(at,bytes);std::uint32_t value{};
    for(unsigned i=0;i<4;++i)value|=std::to_integer<unsigned>(bytes[i])<<(8*i);return value;
}
void check(bool v,const char* s){if(!v)throw std::runtime_error(s);}
struct Boundary {std::uint32_t entry;};
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
std::uint16_t control_word() {
    std::uint16_t value;
    asm volatile("fnstcw %0":"=m"(value));
    return value;
}
struct PageMemory:Memory {
    SourceDirectPageIndex index;
    void publish(std::uint32_t page) {
        auto& block=index.blocks[page>>22];
        if(!block)block=std::make_unique<SourceDirectPageIndex::Block>();
        (*block)[(page>>12)&1023u].bytes=view(page,4096).data();
        direct_pages_=&index;
    }
};

void draw_field_reads() {
    const auto* reference=std::getenv("HALO2_REFERENCE_DRAW_FIELD_READS");
    const bool direct=!(reference && *reference);
    constexpr auto page=0x4cd000u,ordinal=0x4cd398u;
    for(const bool publish:{false,true}) {
        PageMemory m;
        m.banks.push_back({page,std::vector<std::byte>(8192)});
        if(publish){m.publish(page);m.publish(page+4096);}
        for(const auto offset:{0x100u,0x101u,0xfffu}) {
            const auto used=page+offset,context=used-0xa5cu;
            m.put(used,0x0102,2);
            m.reads.clear();
            const auto mask=native_tu15_mask_arena_135dc0(m,33,context);
            check(mask.words==2 && mask.address==context+0x25cu+4*0x102u &&
                  m.view(used,2)[0]==std::byte{4} && m.view(used,2)[1]==std::byte{1},
                  "135DC0 lost a mask counter byte");
            const bool ordinary=direct && publish && offset!=0xfff;
            check(ordinary?m.reads.empty():m.reads==J::array({J::array({used,2})}),
                  "135DC0 split or ordinary field route differs");
        }

        // The observer can replace the page after the increment. The early
        // refusal must decrement the new counter, preserving both preimages.
        NativeTu15DrawUnitCall call;
        call.geometry=0xffffffffu;
        NativeTu15PhysicsFrameFp fp{0x027f,0,0x1f80};
        std::vector<std::byte> old;
        std::vector<SourcePhysicsContactRecordStore> events;
        m.put(ordinal,7);
        m.reads.clear();
        const auto result=native_tu15_draw_unit_2cbd0(m,call,fp,{},[&](const auto& event) {
            events.push_back(event);
            if(event.instruction==0x2cbe7u) {
                old.swap(m.banks.front().bytes);
                m.banks.front().bytes=old;
                m.put(ordinal,42);
                if(publish){m.publish(page);m.publish(page+4096);}
            }
        });
        const auto word=[](unsigned v){return std::vector<std::byte>{std::byte(v),{},{},{}};};
        check(result==-1 && events==std::vector<SourcePhysicsContactRecordStore>{
              {0x2cbe7u,ordinal,word(7),word(8)},{0x2cfc5u,ordinal,word(42),word(41)}},
              "2CBD0 retained an ordinal or lost an observer preimage");
        check(m.reads.size()==(direct && publish?2u:4u) && get(m,ordinal)==41,
              "2CBD0 observer or field route differs");
    }
    PageMemory short_bank;
    short_bank.banks.push_back({page,std::vector<std::byte>(4096)});
    short_bank.publish(page);
    bool refused{};
    try {native_tu15_mask_arena_135dc0(short_bank,33,page+0xfffu-0xa5cu);}
    catch(const std::runtime_error&) {refused=true;}
    check(refused && short_bank.writes.empty(),"135DC0 accepted a partially mapped operand");
}

struct FloorMemory final:PageMemory {
    static constexpr unsigned zero=0x46a0e8u;
    enum Route { Provider,Partial,View,Page };
    std::span<std::byte> bytes;
    Route route;
    mutable unsigned views{},provider_reads{},guest_mxcsr{},guest_control{};
    bool fault{};
    explicit FloorMemory(Route path):route(path) {
        // Published pages and provider reads must expose the same bytes.
        banks.push_back({zero&~4095u,std::vector<std::byte>(4096)});
        bytes=banks.front().bytes;
        if(path==Page)publish(zero&~4095u);
    }
    void operand(std::uint32_t value) {std::memcpy(bytes.data()+(zero&4095u),&value,4);}
    std::optional<std::span<const std::byte>> try_read_view(
        std::uint32_t at,std::size_t size)const noexcept override {
        if(at!=zero || size!=4 || route==Provider)return std::nullopt;
        ++views;
        return std::span(bytes).subspan(zero&4095u,route==Partial?3u:4u);
    }
    void read(std::uint32_t at,std::span<std::byte> out)const override {
        if(at!=zero)return Memory::read(at,out);
        check(out.size()==4,"16AC0 read width differs");
        ++provider_reads;guest_control=control_word();guest_mxcsr=_mm_getcsr();
        if(fault)throw Boundary{zero};
        std::memcpy(out.data(),bytes.data()+(zero&4095u),4);
    }
};

void draw_arithmetic() {
    const auto* reference=std::getenv("HALO2_REFERENCE_DRAW_UNIT_ARITHMETIC");
    const bool optimized=!(reference && *reference);
    const auto prior=_mm_getcsr();
    const auto host_control=control_word();
    _mm_setcsr(0x5f81);
    const auto host=[&] {
        check(_mm_getcsr()==0x5f81 && control_word()==host_control,"Draw arithmetic leaked guest FP");
    };
    // Exercise all MXCSR rounding modes, sticky exceptions, NaNs, negative
    // fractions and subnormals against the ordered provider path.
    constexpr unsigned values[]{0,0x80000000,1,0x80000001,0x40600000,0xbf400000,
        0x437fc000,0x4f000000,0x7fc01234,0x7f800001,0x7f800000,0xff800000};
    for(auto path:{FloorMemory::Page,FloorMemory::View,FloorMemory::Partial}) {
        FloorMemory m(path),ordered(FloorMemory::Provider);
        for(auto csr:{0x1f80u,0x3f82u,0x5f80u,0x7f80u,0x9fc0u})for(auto value:values) {
            NativeTu15PhysicsFrameFp a{0x27f,0x4500,csr},b=a;
            const auto actual=native_tu15_floor_16ac0(m,value,a);
            host();
            const auto expected=native_tu15_floor_16ac0(ordered,value,b);
            host();
            check(actual==expected && a.control_word==b.control_word && a.status==b.status &&
                  a.mxcsr==b.mxcsr,"16AC0 result or FP state differs");
        }
        check(m.provider_reads==((optimized && path!=FloorMemory::Partial)?0u:60u) &&
              m.views==((optimized && path!=FloorMemory::Page)?60u:0u),"16AC0 operand route differs");
    }
    FloorMemory device(FloorMemory::Provider);
    device.fault=true;
    NativeTu15PhysicsFrameFp interrupted{0x27f,0,0x3f80};
    try {native_tu15_floor_16ac0(device,0x40600000,interrupted);check(false,"16AC0 missed a fault");}
    catch(const Boundary& e) {
        host();
        check(e.entry==FloorMemory::zero && device.guest_control==0x27f &&
              device.guest_mxcsr==0x3fa0 && interrupted.mxcsr==0x3fa0,"16AC0 provider FP prefix differs");
    }
    FloorMemory unusual(FloorMemory::View);
    NativeTu15PhysicsFrameFp legacy{0x23f,0x800,0x1f80};
    native_tu15_floor_16ac0(unusual,0,legacy);
    check(!unusual.views && unusual.provider_reads==1 && legacy.control_word==0x27f &&
          legacy.status==0x800,"16AC0 skipped original x87 normalization");
    for(auto bad:{NativeTu15PhysicsFrameFp{0x27e,0,0x1f80},{0x27f,0x80,0x1f80},
                  {0x27f,0,0x1f00},{0x27f,0,0x11f80}}) {
        try {native_tu15_floor_16ac0(unusual,0,bad);check(false,"16AC0 accepted bad FP controls");}
        catch(const std::invalid_argument&) {host();}
    }
    check(!unusual.views && unusual.provider_reads==1,"16AC0 touched memory before FP rejection");

    // Stop after the actual coverage and fade stores, before geometry.
    // A callback changes the comparison word between the lower and upper
    // clamp tests. The accepted value is then 4 instead of 5.
    for(auto path:{FloorMemory::Provider,FloorMemory::View,FloorMemory::Page}) {
        FloorMemory m(path);
        m.banks.push_back({0x4c6000,std::vector<std::byte>(0x9000)});
        m.put(0x46a130,0x3e800000);m.put(0x46a26c,0x43800000);
        NativeTu15DrawUnitCall input;
        input.stack[4]=0x4c9000;input.stack[8]=1;input.stack[9]=0x41b80000;
        input.stack[10]=31;input.stack[16]=0x3f000000;
        NativeTu15DrawUnitServices services;
        NativeTu15PhysicsFrameFp fp{0x27f,0x4500,0x1f80};
        unsigned writes{};
        services.argument_write=[&](auto pc,auto slot,auto value) {
            host();
            constexpr unsigned pcs[]{0x2cddb,0x2cde1,0x2ce13};
            check(writes<3 && pc==pcs[writes] && slot==(writes?6u:12u) &&
                  value==0x40b80000,"Coverage writeback differs");
            if(++writes==3)m.operand(0x41000000);
        };
        try {
            native_tu15_draw_unit_2cbd0(m,input,fp,services,[&](const auto& event) {
                host();
                if(event.instruction==0x2cec3)throw Boundary{event.address};
            });
            check(false,"Draw missed the fade observer");
        } catch(const Boundary& e) {
            host();
            check(e.entry==0x4c9077 && writes==3 && (get(m,0x4cd3a4)&255u)==4 &&
                  (get(m,e.entry)&255u)==128 && fp.status==0x4500 && fp.mxcsr==0x1fa0,
                  "Draw arithmetic or aliased threshold differs");
            check(m.provider_reads==((optimized && path!=FloorMemory::Provider)?0u:3u) &&
                  m.views==((optimized && path==FloorMemory::View)?3u:0u),"Coverage retained an old operand");
        }
    }
    _mm_setcsr(prior);
}
#endif
void model_unit_arguments() {
    struct Stack final:Memory {
        std::uint32_t first=0x600effa1u;
        std::span<const std::byte> source;
        bool ordinary=true;
        mutable unsigned views{},words{};
        std::optional<std::span<const std::byte>> try_read_view(
            std::uint32_t at,std::size_t size)const noexcept override {
            ++views;
            if(!ordinary || at!=first || size!=84u || source.size()<size)return std::nullopt;
            return source.first(size);
        }
        void read(std::uint32_t at,std::span<std::byte> out)const override {
            check(at==first+4u*words && out.size()==4u,"Model argument read order differs");
            const auto offset=4u*words++;
            if(offset+4u>source.size())throw Boundary{at};
            std::memcpy(out.data(),source.data()+offset,4u);
        }
    } memory;
    NativeTu15DrawUnitCall call{13u,14u,15u,{}};
    std::array<std::byte,85> bytes{};
    decltype(call.stack) expected{};
    for(unsigned n=0;n<expected.size();++n) {
        expected[n]=0x80000000u+0x05123456u*n;
        for(unsigned i=0;i<4;++i)bytes[1+4*n+i]=std::byte(expected[n]>>(8*i));
    }
    memory.source=std::span(bytes).subspan(1);
    const auto fetch=[&](bool ordered) {
        memory.views=memory.words=0;
        detail::read_model_unit_arguments_tu15(memory,memory.first-4u,call,ordered,
            [&](std::uint32_t at){return get(memory,at);});
    };
    const auto* reference=std::getenv("HALO2_REFERENCE_MODEL_UNIT_READ");
    const bool fast=std::endian::native==std::endian::little && !(reference && *reference);
    fetch(false);
    check(call.stack==expected && memory.views==unsigned(fast) && memory.words==(fast?0u:21u),
          "Model argument snapshot did not use the expected read path");
    bytes[1]^=std::byte{1};
    check(call.stack==expected,"Model argument writeback changed the captured values");
    bytes[1]^=std::byte{1};
    call.stack.fill(0u);
    fetch(true);
    check(!memory.views && memory.words==21u && call.stack==expected,"Observed model arguments were grouped");
    memory.ordinary=false;fetch(false);
    check(memory.words==21u && call.stack==expected,"Device model arguments were grouped");
    memory.ordinary=true;memory.first=0xffffffd0u;fetch(false);
    check(!memory.views && memory.words==21u && call.stack==expected,"Model argument wrap differs");
    memory.first=0x600effa1u;memory.source=memory.source.first(30);
    call.stack.fill(0u);
    try {fetch(false);check(false,"Partial model argument bank did not fault");}
    catch(const Boundary& fault) {
        check(fault.entry==memory.first+28u && memory.words==8u &&
              std::equal(expected.begin(),expected.begin()+7,call.stack.begin()) && !call.stack[7],
              "Model argument fault prefix differs");
    }
    // A store to stack[i] aliases the next source word, so ordered reads
    // must propagate the initial value all the way through this frame.
    memory.source=std::as_bytes(std::span(&call,1)).subspan(offsetof(NativeTu15DrawUnitCall,distance_byte),84u);
    fetch(false);
    check(memory.words==21u && std::all_of(call.stack.begin(),call.stack.end(),
        [&](auto value){return value==call.distance_byte;}),"Aliased model arguments were snapshotted");
}
J run(const J& row) {
    Memory m;for(const auto& bank:row.at("banks")) {
        const auto h=bank.at("before").get<std::string>();std::vector<std::byte> bytes;
        for(std::size_t i=0;i<h.size();i+=2)bytes.push_back(std::byte(std::stoul(h.substr(i,2),nullptr,16)));
        m.banks.push_back({bank.at("address"),std::move(bytes)});
    }
    const auto before=row.at("before_fp").get<std::array<std::uint32_t,3>>();
    NativeTu15PhysicsFrameFp fp{std::uint16_t(before[0]),std::uint16_t(before[1]),before[2]};
    J calls=J::array(),stores=J::array();std::uint32_t result{},ecx{},edx{},return_flags{},triples{},return_word{};bool stopped{};
    SourcePhysicsContactRecordObserver draw_observer;
    const auto call=[&](auto entry,J arguments){calls.push_back(J{{"entry",entry},{"arguments",std::move(arguments)}});};
    SourceGeometryResourceMemory io;
    io.read=[&](auto at,auto size)->std::span<const std::byte>{m.reads.push_back(J::array({at,size}));return m.view(at,size);};
    io.write=[&](auto at,auto size){m.writes.push_back(J::array({at,size}));return m.view(at,size);};
    SourceGeometryResourceRequestServices resources;
    resources.acquire=[&](auto header,bool blocking,bool selective,std::int32_t priority) {
        call(0x130eb0,J::array({header,std::uint32_t(blocking),std::uint32_t(selective),std::bit_cast<std::uint32_t>(priority)}));
        throw Boundary{0x130eb0};
    };
    resources.promote=[&](auto job,auto priority){call(0x1236a0,J::array({job,priority}));throw Boundary{0x1236a0};};
    resources.yield=[&]{call(0x2dbf74,J::array());throw Boundary{0x2dbf74};};
    resources.pump=[&]{call(0x128870,J::array());throw Boundary{0x128870};};
    NativeTu15DrawUnitServices services;
    services.rectangle=[&](auto center,auto output,auto radius,auto& arithmetic) {
        call(0x30270,J::array({center,output,radius}));
        native_tu15_sphere_rectangle_30270(m,center,0x4c6634u,0x4c65c0u,output,radius,arithmetic,draw_observer);
    };
    if(row.value("native_rectangle_default",false))services.rectangle={};
    const auto append_queue=[&](auto queue,auto object,auto flags,auto value,auto association,auto entry_eax) {
        call(0x166b60,J::array({queue,object,flags,value,association,entry_eax}));
        return native_tu15_object_queue_append_166b60(m,queue,object,flags,value,association,entry_eax);
    };
    services.lighting.request=[&](auto header,auto&) {
        call(0x130980,J::array({3,header}));
        return source_geometry_resource_request(header,3,SourceGeometryResourceGlobals::title_update_1_5(),io,resources);
    };
    services.lighting.object=[&](auto owner,auto&) {
        call(0xbcdf0,J::array({owner,0xffffffffu}));return native_tu15_object_body_bcdf0(m,owner,0xffffffffu);
    };
    const auto gp=row.at("gp").get<std::array<std::uint32_t,8>>();
    if(row.value("argument_stack",false)) {
        m.put(gp[4],row.value("return_pc",0x63000000u));m.put(gp[4]+4u,row.at("matrix"));m.put(gp[4]+8u,row.at("source"));
        m.writes=J::array();
    }
    try {
        const auto entry=row.at("entry").get<std::uint32_t>();
        if(entry==0x2cb10)native_tu15_draw_units_begin_2cb10(m);
        else if(entry==0x166b60) {
            const auto args=row.at("queue_arguments").get<std::array<std::uint32_t,4>>();
            const auto appended=append_queue(gp[1],args[0],args[1],args[2],args[3],gp[0]);
            result=appended.eax;ecx=appended.ecx;edx=appended.edx;
        }
        else if(entry==0x31ec2) {
            NativeTu15LightParentServices parent;parent.append=append_queue;
            native_tu15_light_parent_biped_31ec2(m,row.at("definition_data"),row.at("shadow_input"),gp[3],gp[6],parent);
        }
        else if(entry==0x30270) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
            call(0x30270,J::array({gp[0],gp[6],row.at("matrix")}));
            const auto host_mxcsr=_mm_getcsr();std::uint16_t host_control;
            asm volatile("fnstcw %0":"=m"(host_control));_mm_setcsr(0x5f80);
            SourcePhysicsContactRecordObserver observer;
            if(row.value("observe",false))observer=[&](const auto& event) {
                std::uint16_t actual_control;asm volatile("fnstcw %0":"=m"(actual_control));
                check(_mm_getcsr()==0x5f80&&actual_control==host_control,"30270 kept its guest FP environment across an observer service");
                const auto hex=[](const auto& bytes){std::string h;const char* d="0123456789abcdef";
                    for(auto b:bytes){const auto v=std::to_integer<unsigned>(b);h+=d[v>>4];h+=d[v&15];}return h;};
                stores.push_back(J{{"instruction",event.instruction},{"address",event.address},{"before",hex(event.before)},{"written",hex(event.written)}});
                NativeTu15PhysicsFrameFp callback_fp{0x27f,0,0x1f80};
                check(native_tu15_floor_16ac0(m,0x40600000,callback_fp)==3,"30270 observer source service failed");
            };
            const auto residue=native_tu15_sphere_rectangle_30270(m,gp[0],gp[1],gp[2],gp[6],row.at("matrix"),fp,observer);
            result=residue.eax;ecx=residue.ecx;triples=residue.x87_triples;
            return_flags=native_tu15_sphere_rectangle_return_flags(gp[4],row.value("eflags",0x202u));
            check(_mm_getcsr()==0x5f80,"30270 did not restore the host arithmetic environment");_mm_setcsr(host_mxcsr);
#else
            throw std::runtime_error("Native30270 fixture needs its exact x86 arithmetic backend");
#endif
        }
        else if(entry==0x135e00)result=native_tu15_draw_flags_135e00(m,std::uint16_t(gp[2]),row.at("matrix"),fp);
        else if(entry==0x135ea0)native_tu15_draw_clusters_135ea0(m,gp[3],fp,services);
        else if(entry==0x136030)native_tu15_draw_instances_136030(m,row.at("matrix"),fp,services);
        else if(entry==0x16ac0)result=std::bit_cast<std::uint32_t>(native_tu15_floor_16ac0(m,row.at("matrix"),fp));
        else if(entry==0x135dc0)result=native_tu15_mask_arena_135dc0(m,gp[1],gp[2]).address;
        else {
            NativeTu15DrawUnitCall input{gp[0],gp[1],gp[2],row.at("arguments").get<std::array<std::uint32_t,21>>()};
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
            const auto host_mxcsr=_mm_getcsr();std::uint16_t host_control;
            asm volatile("fnstcw %0":"=m"(host_control));_mm_setcsr(0x5f80);
            const auto hex=[](const auto& bytes){std::string h;const char* d="0123456789abcdef";
                for(auto b:bytes){const auto v=std::to_integer<unsigned>(b);h+=d[v>>4];h+=d[v&15];}return h;};
            if(row.value("observe",false))draw_observer=[&](const auto& event) {
                std::uint16_t actual_control;asm volatile("fnstcw %0":"=m"(actual_control));
                check(_mm_getcsr()==0x5f80&&actual_control==host_control,"2CBD0 kept guest FP across a store callback");
                stores.push_back(J{{"instruction",event.instruction},{"address",event.address},{"before",hex(event.before)},{"written",hex(event.written)}});
                NativeTu15PhysicsFrameFp callback_fp{0x27f,0,0x1f80};
                check(native_tu15_floor_16ac0(m,0x40600000,callback_fp)==3,"2CBD0 observer source service failed");
            };
            const auto write=[&](auto pc,auto at,std::span<const std::byte> bytes) {
                if(!draw_observer){m.write(at,bytes);return;}
                SourcePhysicsContactRecordStore event{pc,at,std::vector<std::byte>(bytes.size()),std::vector<std::byte>(bytes.begin(),bytes.end())};
                m.read(at,event.before);m.write(at,bytes);draw_observer(event);
            };
            if(row.value("argument_stack",false)) {
                services.argument_write=[&](auto pc,unsigned index,auto value) {
                    std::array<std::byte,4> bytes;for(unsigned n=0;n<4;++n)bytes[n]=std::byte(value>>(8u*n));
                    write(pc,gp[4]+4u+4u*index,bytes);
                };
                io.store_tu15=write;
            }
            NativeTu15DrawUnitDetails details;
            try{result=std::uint16_t(native_tu15_draw_unit_2cbd0(m,input,fp,services,draw_observer,&details));}
            catch(...){check(_mm_getcsr()==0x5f80,"2CBD0 prefix did not restore host FP");_mm_setcsr(host_mxcsr);throw;}
            return_word=details.return_word;
            check(_mm_getcsr()==0x5f80,"2CBD0 did not restore host arithmetic environment");_mm_setcsr(host_mxcsr);
#else
            result=std::uint16_t(native_tu15_draw_unit_2cbd0(m,input,fp,services));
#endif
        }
    }catch(const Boundary& b) {
        const auto entries=row.at("stop_before_entries").get<std::vector<std::uint32_t>>();
        check(std::find(entries.begin(),entries.end(),b.entry)!=entries.end(),"2CFE0 reached an undeclared resource service");stopped=true;
    }
    J banks=J::array();const char* digits="0123456789abcdef";
    for(const auto& b:m.banks)if(b.address!=0x62000000u) {
        std::string h;for(auto byte:b.bytes){const auto v=std::to_integer<unsigned>(byte);h+=digits[v>>4];h+=digits[v&15];}
        banks.push_back(J{{"address",b.address},{"after",h}});
    }
    std::string stack_above;
    if(row.value("argument_stack",false)) {
        const char* d="0123456789abcdef";for(auto b:m.view(gp[4],0x62020000u-gp[4])) {
            const auto v=std::to_integer<unsigned>(b);stack_above+=d[v>>4];stack_above+=d[v&15];
        }
    }
    return {{"result",result},{"return_word",return_word},{"stack_above",stack_above},{"stopped",stopped},{"calls",calls},{"reads",m.reads},{"writes",m.writes},
        {"banks",banks},{"fp",J::array({fp.control_word,fp.status,fp.mxcsr})},{"ecx",ecx},{"edx",edx},{"eflags",return_flags},{"x87_triples",triples},{"stores",stores}};
}
}
int main()try {
    model_unit_arguments();
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    draw_field_reads();
    draw_arithmetic();
#endif
    for(std::string line;std::getline(std::cin,line);)if(!line.empty())std::cout<<run(J::parse(line)).dump()<<'\n'<<std::flush;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
