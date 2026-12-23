#include "halo2/native_tu15_command_emit.hpp"
#include "halo2/native_tu15_command_part_prepare.hpp"
#include "halo2/native_tu15_command_walk.hpp"
#include "halo2/native_tu15_material_selection.hpp"
#include "halo2/source_opaque_sort.hpp"
#include "../src/rendering/world/native_tu15_command_arithmetic.hpp"
#include "../src/rendering/world/native_tu15_command_publication.hpp"
#include "../src/rendering/world/native_tu15_command_selection.hpp"
#include <algorithm>
#include <cstring>
#include <iostream>
#include <nlohmann/json.hpp>

namespace {
using namespace halo2;
using Json=nlohmann::json;
struct Memory:SourcePhysicsContactMemory {
    struct Bank {std::uint32_t address;std::vector<std::byte> bytes;};
    std::vector<Bank> banks;
    bool writable{};
    Json* observed_writes{};
    void publish_retained_pages(SourceDirectPageIndex& pages) {
        for(auto& bank:banks) {
            for(std::size_t offset=(-bank.address)&4095u;offset+4096u<=bank.bytes.size();offset+=4096u) {
                const auto page=bank.address+std::uint32_t(offset);
                auto& block=pages.blocks[page>>22];
                if(!block)block=std::make_unique<SourceDirectPageIndex::Block>();
                (*block)[(page>>12)&1023u]={bank.bytes.data()+offset,false};
            }
        }
        direct_pages_=&pages;
    }
    void read(std::uint32_t at,std::span<std::byte> out) const override {
        for(const auto& b:banks)if(at>=b.address&&std::uint64_t(at-b.address)+out.size()<=b.bytes.size()) {
            std::copy_n(b.bytes.begin()+(at-b.address),out.size(),out.begin());return;
        }
        throw std::out_of_range("Unmapped Native41030 input: "+std::to_string(at));
    }
    void write(std::uint32_t at,std::span<const std::byte> in) override {
        if(!writable)throw std::logic_error("Native41030 planning wrote its input banks");
        for(auto& b:banks)if(at>=b.address&&std::uint64_t(at-b.address)+in.size()<=b.bytes.size()) {
            std::copy(in.begin(),in.end(),b.bytes.begin()+(at-b.address));
            if(observed_writes) {
                std::uint32_t value=0;
                for(std::size_t i=0;i<in.size();++i)value|=std::to_integer<std::uint32_t>(in[i])<<(8u*i);
                observed_writes->push_back({at,value,in.size()});
            }
            return;
        }
        throw std::out_of_range("Unmapped native command group output: "+std::to_string(at));
    }
};
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
void check_material_prefix() {
    constexpr unsigned origin=0x460000u,stack=0x490100u,output=stack+0x1cu,tags=0x470000u;
    constexpr unsigned shader=tags+0x1000u,post=tags+0x2000u,model=tags+0x3000u,units=0x4c6958u;
    constexpr unsigned section=model+0x100u,implementation=model+0x1000u;
    struct Trace:Memory {
        std::array<bool,512> touched{};
        void write(std::uint32_t at,std::span<const std::byte> in)override {
            if(at<stack-0x40u || at-(stack-0x40u)+in.size()>touched.size())
                throw std::runtime_error("Selector escaped its caller storage");
            std::fill_n(touched.begin()+(at-(stack-0x40u)),in.size(),true);
            Memory::write(at,in);
        }
    } seed;
    seed.writable=true;
    seed.banks.push_back({origin,std::vector<std::byte>(0x500000-origin)});
    auto* const bytes=seed.banks.front().bytes.data();
    const auto put=[&](unsigned at,unsigned value,unsigned size=4) {
        std::memcpy(bytes+(at-origin),&value,size);
    };
    std::fill_n(bytes+(stack-0x40u-origin),512,std::byte{0xce});
    put(0x4f0414,tags);put(tags+8,model);put(model+0x28,section);
    put(section+0x34,model+0x200);put(model+0x204,model+0x300);
    for(auto index:{1u,9u}) {
        put(tags+16*index,0x73686164);put(tags+16*index+8,shader);
    }
    put(shader+0x24,shader+0x60);put(shader+0x60,2);put(tags+40,shader+0x100);
    put(shader+0x15c,post);put(post+4,post+0x100);put(post+0xc,post+0x200);
    put(post+0x10a,32,2); // LOD one has no eligible layer.
    for(unsigned layer:{1u,5u,10u,11u,16u})put(post+0x200+2*layer,0x200,2);
    put(post+0x14,post+0x300);put(post+0x304,3);put(post+0x30e,5);
    put(tags+56,post+0x400);put(post+0x420,post+0x500);put(post+0x504,implementation);
    put(tags+88,post+0x600);put(post+0x620,post+0x700);put(post+0x704,implementation+0x1000);
    put(tags+72,post+0x800);put(post+0x804,4);put(post+0x808,post+0x900);put(post+0x90c,16);
    for(unsigned n=0;n<7;++n) {
        put(implementation+0x132*n+0x100,4);put(implementation+0x132*n+0x1100,~0u);
    }
    put(0x4c6834,0x14);put(0x4920e4,post+0xa00);
    for(unsigned n=0;n<4;++n) {
        put(units+32*n,(n&1?0x2000u:0u)|(n==2?0x400u:0u)|(n?0x80u:0u));
        put(units+32*n+12,n<<29u);put(units+32*n+16,0xcc3300u+n);
    }
    using Command=std::array<std::uint32_t,6>;
    std::array<Command,12> records{};
    for(unsigned n=0;n<records.size();++n)
        records[n]={0x4cbe0u,0x4d0a0u,n==5?9u:n==9?0x12340001u:1u,
            ((n%4)<<8u)|n,n==4||n==11?0u:~0x40u,n==3||n==10?256u:n==7?1u:0u};
    const auto verify=[&](unsigned layer,unsigned stop) {
        Trace literal=seed,fast=seed;
        constexpr unsigned category=1,first=1;
        unsigned count=0;
        const auto write=[&](unsigned at,unsigned value,unsigned width=4) {
            literal.write(at,std::as_bytes(std::span(&value,1)).first(width));
        };
        for(unsigned i=first;i<stop;++i) {
            const auto& c=records[i];
            if(c[4]&(1u<<layer)) {
                const auto slot=output+24u*count,pass=c[5]&255u,lod=c[5]>>8;
                write(slot,i,2);write(slot+2,c[2],2);write(stack-12,++count);
                const std::array args{0x3bb1eu,c[2],category,lod,layer,pass,c[3],slot};
                literal.write(stack-0x3cu,std::as_bytes(std::span(args)));
                const auto plan=native_tu15_material_selection_4cbe0(literal,{c[2],lod,layer,pass,c[3],slot,stack-0x3cu});
                for(const auto& s:plan.rows())write(s.address,s.value,s.width);
                if(!plan.accepted)--count;
            }
            write(stack-8,24u*(i+1));
        }
        const auto result=detail::select_material_prefix(fast,std::as_bytes(std::span(records)),first,stack,category,layer);
        if(result.next!=stop || result.accepted!=count || literal.touched!=fast.touched ||
           literal.banks.front().bytes!=fast.banks.front().bytes)
            throw std::runtime_error("Material prefix changed count, cursor, descriptor residue or touched caller bytes");
        if(stop==records.size() && layer==1 &&
           (result.shader_hits!=3 || result.class_rejected!=2 || result.post_rejected!=1))
            throw std::runtime_error("Material prefix lost shader, LOD, pass or collision identity");
    };
    for(unsigned layer:{1u,5u,6u,10u,11u,16u})verify(layer,records.size());
    records[8][2]=0x8001u;verify(1,8);records[8][2]=1; // Fall back before the unsupported row.
    put(shader+0x24,output+24u);put(output+24u,2);verify(1,1); // Shader chain aliases a later slot.
    put(shader+0x24,stack-0x14u);put(stack-0x14u,2);verify(1,1); // Or a saved register.
}
void check_retained_selection() {
    using Policy=detail::CommandArithmeticPolicy;
    constexpr std::uint32_t tags=0x470000,model=tags+0x100,geometry=tags+0x300,part=tags+0x400;
    constexpr std::uint32_t shader=tags+0x500,packet=tags+0x680,layers=tags+0x702,record=tags+0x800;
    struct CountingMemory:Memory {
        mutable unsigned bias_reads{},block_reads{},row_reads{},parts_reads{};
        mutable unsigned tag_reads{},definition_reads{},count_reads{};
        mutable unsigned record_reads{};
        unsigned headers_size{},record_size{};
        SourceDirectPageIndex pages;
        std::optional<std::span<const std::byte>> try_write_extent(
            std::uint32_t at,std::size_t size) const noexcept override {
            if((at==0x4ce268u && size<=headers_size) || (at==record && size<=record_size))
                return std::span(banks.front().bytes).subspan(at-banks.front().address,size);
            return std::nullopt;
        }
        void publish() {
            auto& block=pages.blocks[tags>>22];
            block=std::make_unique<SourceDirectPageIndex::Block>();
            for(unsigned offset=0;offset<banks.front().bytes.size();offset+=4096u) {
                const auto page=banks.front().address+offset;
                (*block)[(page>>12)&1023u]={banks.front().bytes.data()+offset,false};
            }
            direct_pages_=&pages;
        }
        void read(std::uint32_t at,std::span<std::byte> out)const override {
            if(at==0x4f0414u)++tag_reads;
            if(at==tags+24u)++definition_reads;
            if(at==shader+0x100u)++count_reads;
            if(at==shader+0x3c)++bias_reads;
            if(at==shader+0x90+0x5c)++block_reads;
            if(at==shader+0x104)++row_reads;
            if(at==geometry+4)++parts_reads;
            if(at>=record && at<record+22u)++record_reads;
            Memory::read(at,out);
        }
    } memory;
    constexpr auto origin=0x460000u;
    memory.banks.push_back({origin,std::vector<std::byte>(0x500000-origin)});
    const auto put=[&](std::uint32_t address,std::uint32_t value) {
        std::memcpy(memory.banks.front().bytes.data()+(address-origin),&value,sizeof(value));
    };
    put(0x4f0414,tags);put(tags+8,model);put(model+0x28,model+0x80);
    put(model+0x80+0x34,geometry);put(geometry+4,part);put(part,1);
    put(0x4c6958,6);put(packet,1);put(tags+16,0x73686164);put(tags+24,shader);
    put(shader+0x24,shader+0x80);put(shader+0x80,2);put(tags+40,shader+0x90);
    put(shader+0x3c,5);put(shader+0x90+0x5c,shader+0x100);
    put(shader+0x100,1);put(shader+0x104,layers-2);put(layers,4);
    for(unsigned category=0;category<3;++category) {
        const auto header=0x4ce268+24*category;
        put(header,1);
        // In secondary mode bank 2 writes over the layer word read by bank 1.
        put(header+0x14,category==2?layers:record);
    }
    // Resolve the model through 45CD0. Only its leased packet can carry the
    // array into the read-only prefix of 41030. Later commands still have
    // to observe changed row fields, backing and the bank-2 layer alias.
    put(model+0x64,tags+0x900);put(tags+0x90c,1);
    std::optional<std::uint32_t> parts;
    NativeTu15PhysicsFrameFp packet_fp;
    const auto prepare=[&](std::uint32_t address,Policy policy=Policy::RetainedSse) {
        return detail::command_part_prepare(memory,0,0,0,{},packet_fp,policy,address,&parts).accepted;
    };
    if(!prepare(packet,Policy::Full) || parts)
        throw std::runtime_error("Observed part preparation retained geometry");
    if(!prepare(packet) || parts!=part)
        throw std::runtime_error("Retained part preparation lost the resolved array");
    bool alias=false;
    try {(void)prepare(geometry+4);}catch(const std::invalid_argument&){alias=true;}
    if(!alias || parts)throw std::runtime_error("Packet alias retained stale geometry");
    put(geometry+4,part+72);put(part+72,1);
    if(!prepare(packet) || parts!=part+72)
        throw std::runtime_error("Next packet retained its predecessor's geometry");
    put(geometry+4,part);
    if(!prepare(packet) || parts!=part)throw std::runtime_error("Changed part array was not resolved");
    put(part,5);
    NativeTu15PhysicsFrameFp skipped_fp;
    if(!detail::command_emit(memory,{0,0,0,255,packet,1,0,~0u,0},skipped_fp,Policy::RetainedSse,parts).rows().empty())
        throw std::runtime_error("Reused array skipped the live part type");
    put(part,1);
    const unsigned lookups=detail::reference_resolved_command_lod()?2u:1u;
    for(unsigned mode:{0u,1u}) {
        const NativeTu15CommandEmitArgs args{0,0,mode,255,packet,1,0,~0u,0};
        NativeTu15PhysicsFrameFp fp,reference_fp;
        memory.bias_reads=memory.parts_reads=memory.count_reads=memory.row_reads=0;
        memory.tag_reads=memory.definition_reads=0;
        const auto plan=detail::command_emit(memory,args,fp,Policy::RetainedSse,parts);
        if(memory.parts_reads || memory.bias_reads!=1+mode || memory.row_reads!=1+mode ||
           memory.tag_reads!=lookups+mode || memory.definition_reads!=lookups+mode ||
           memory.count_reads!=lookups+2*mode || plan.rows().size()!=9*(1+mode) ||
           plan.rows()[7+9*mode].value!=(mode?0x4cbe0u:4u))
            throw std::runtime_error("Retained LOD selection repeated before writes or missed an aliased layer");
        memory.bias_reads=0;
        const auto reference=detail::command_emit(memory,args,reference_fp,Policy::Full,parts);
        if(memory.parts_reads!=1 || memory.bias_reads!=2+mode || reference.rows().size()!=plan.rows().size() ||
           reference_fp.control_word!=fp.control_word || reference_fp.status!=fp.status || reference_fp.mxcsr!=fp.mxcsr ||
           std::memcmp(reference.rows().data(),plan.rows().data(),plan.rows().size_bytes()))
            throw std::runtime_error("Retained command stores differ from the full shader walk");
    }
    // Scan three thresholds. All fail for a zero metric and the signed
    // clamp chooses the last layer. Keep the first append's alias over
    // the first layer, which the second selection must read through.
    put(shader+0x3c,2);put(shader+0x100,3);
    for(unsigned index=0;index<3;++index) {
        put(layers+10*index,4u<<index);put(layers+10*index+4,0x40000000);
    }
    const NativeTu15CommandEmitArgs args{0,0,0,255,packet,1,0,~0u,0};
    NativeTu15PhysicsFrameFp fp;
    memory.block_reads=memory.row_reads=memory.count_reads=0;
    memory.tag_reads=memory.definition_reads=0;
    auto plan=detail::command_emit(memory,args,fp,Policy::RetainedSse);
    if(memory.block_reads!=1 || memory.row_reads!=lookups || memory.count_reads!=lookups ||
       memory.tag_reads!=lookups || memory.definition_reads!=lookups ||
       plan.rows().size()!=9 || plan.rows()[7].value!=16u)
        throw std::runtime_error("Retained LOD scan repeated its template walk or lost its final row");
    const NativeTu15CommandEmitArgs secondary{0,0,1,255,packet,1,0,~0u,0};
    // The first projected append writes 4CBE0 over an address needed by
    // the next bank. Each second lookup must fault through the overlay.
    constexpr auto destination=0x4ce268u+2u*24u+20u;
    for(auto policy:{Policy::Full,Policy::RetainedSse}) {
        const NativeTu15PhysicsFrameFp initial{0x027f,0x20,0x1f82};
        const auto host=_mm_getcsr();
        const auto unchanged=[&](const NativeTu15PhysicsFrameFp& state) {
            return state.control_word==initial.control_word && state.status==initial.status &&
                state.mxcsr==initial.mxcsr && host==_mm_getcsr();
        };
        for(auto at:{0x4f0414u,tags+24u,shader+0x104u}) {
            put(destination,at);
            auto state=initial;bool fault=false;
            try {(void)detail::command_emit(memory,secondary,state,policy);}
            catch(const std::out_of_range&){fault=true;}
            if(!fault || !unchanged(state))
                throw std::runtime_error("Projected bank reused a staged shader address or leaked FP state");
        }
        put(destination,layers);
        // A rejected row count must never read the row pointer, even when
        // the signed clamp in 1BF30 wraps or the bias skips the scan.
        for(auto bias:{2u,5u})for(auto count:{0u,0x80000000u,~0u}) {
            put(shader+0x3c,bias);put(shader+0x100,count);
            memory.row_reads=0;
            auto state=initial;bool refused=false;
            try {(void)detail::command_emit(memory,args,state,policy);}
            catch(const std::invalid_argument&){refused=true;}
            if(!refused || memory.row_reads || !unchanged(state))
                throw std::runtime_error("Empty shader LOD accessed rows or published rejected arithmetic");
        }
        put(shader+0x3c,2);put(shader+0x100,3);
    }
    // A high-bit override uses the signed group slot but the unsigned
    // definition slot. Its bias five selects row zero instead of row two.
    constexpr auto high=0x8001u,other=shader+0x1000u;
    memory.banks.push_back({tags-16u*0x7fffu,std::vector<std::byte>(4)});
    put(tags+16u*high,0x73686164u);put(tags+16u*high+8u,other);
    put(other+0x24u,shader+0x80u);put(other+0x3cu,5u);
    auto overridden=args;overridden.shader=high;
    for(auto group:{0x70727433u,0x73686164u}) {
        std::memcpy(memory.banks.back().bytes.data(),&group,4);
        for(auto policy:{Policy::Full,Policy::RetainedSse}) {
            NativeTu15PhysicsFrameFp state;bool refused=false;
            try {
                const auto result=detail::command_emit(memory,overridden,state,policy);
                if(result.rows().size()!=9 || result.rows()[4].value!=high || result.rows()[7].value!=4u)
                    throw std::runtime_error("Shader override borrowed the base selection");
            }catch(const std::invalid_argument&){refused=true;}
            if(refused!=(group==0x70727433u))
                throw std::runtime_error("Shader override lost signed group admission");
        }
    }
    NativeTu15PhysicsFrameFp reference;
    const auto expected=detail::command_emit(memory,secondary,reference,Policy::Full);
    memory.publish();
    memory.bias_reads=memory.block_reads=memory.row_reads=0;
    fp={};plan=detail::command_emit(memory,secondary,fp,Policy::RetainedSse);
    if(memory.bias_reads || memory.block_reads || memory.row_reads || plan.rows().size()!=18 ||
       expected.rows().size()!=plan.rows().size() || std::memcmp(expected.rows().data(),plan.rows().data(),plan.rows().size_bytes()) ||
       reference.control_word!=fp.control_word || reference.status!=fp.status || reference.mxcsr!=fp.mxcsr)
        throw std::runtime_error("Direct-page shader selection lost the staged overlay or arithmetic state");
    bool rejected=false;
    try { (void)detail::command_part_prepare(memory,0,0,0,{},fp,Policy::RetainedSse,part+0x2cu); }
    catch(const std::invalid_argument&){rejected=true;}
    if(!rejected)throw std::runtime_error("Direct-page part accepted a packet alias");
    // The record can replace the layer mask before 3BA73 reads it, or
    // overwrite the record pointer after its one use. A crossing record
    // must also retain the complete ordered overlay.
    constexpr std::uint32_t header=0x4ce268u;
    const NativeTu15CommandEmitArgs primary{0,0,0,255,packet,1,0,~0u,0};
    for(const auto at:{record,header+1u,header+8u,header+11u,header+12u,header+20u,
                       tags+4096u-22u,tags+4096u-21u,packet}) {
        put(header+20u,at);
        NativeTu15PhysicsFrameFp full,direct;
        const auto original=detail::command_emit(memory,primary,full,Policy::Full);
        const auto fast=detail::command_emit(memory,primary,direct,Policy::RetainedSse);
        if(original.rows().size()!=9 || fast.rows().size()!=9 ||
           std::memcmp(original.rows().data(),fast.rows().data(),fast.rows().size_bytes()) ||
           full.control_word!=direct.control_word || full.status!=direct.status || full.mxcsr!=direct.mxcsr)
            throw std::runtime_error("First command record lost staged alias or page-boundary stores");
    }
    for(const auto at:{0xfffffff8u,0x500000u-21u})for(auto policy:{Policy::Full,Policy::RetainedSse}) {
        put(header+20u,at);
        NativeTu15PhysicsFrameFp state,initial=state;
        bool fault=false;
        try{(void)detail::command_emit(memory,primary,state,policy);}
        catch(const std::out_of_range&){fault=true;}
        if(!fault || state.control_word!=initial.control_word || state.status!=initial.status || state.mxcsr!=initial.mxcsr)
            throw std::runtime_error("Invalid command destination accepted or leaked FP state");
    }
    // The native loader mounts the complete three-bank owner without
    // publishing a full page. Omit either final byte to force scalar checks.
    put(header+20u,record);
    auto& block=*memory.pages.blocks[header>>22];
    block[(header>>12)&1023u]={};
    block[(record>>12)&1023u]={};
    for(unsigned headers:{72u,71u,0u})for(unsigned bytes:{22u,21u,0u}) {
        memory.headers_size=headers;memory.record_size=bytes;
        NativeTu15PhysicsFrameFp full,direct;
        const auto original=detail::command_emit(memory,primary,full,Policy::Full);
        memory.record_reads=0;
        const auto fast=detail::command_emit(memory,primary,direct,Policy::RetainedSse);
        const bool admitted=headers==72u && bytes==22u && !detail::reference_command_fields();
        if(memory.record_reads!=(admitted?0u:7u) || original.rows().size()!=9 || fast.rows().size()!=9 ||
           std::memcmp(original.rows().data(),fast.rows().data(),fast.rows().size_bytes()) ||
           full.control_word!=direct.control_word || full.status!=direct.status || full.mxcsr!=direct.mxcsr)
            throw std::runtime_error("Partial command header or record lost its checked read prefix");
    }
}
#endif
unsigned nibble(char c){return c<='9'?unsigned(c-'0'):unsigned(c-'a'+10);}
std::string hex(std::span<const std::byte> bytes) {
    constexpr auto digits="0123456789abcdef";
    std::string out;
    for(auto byte:bytes) {
        const auto value=std::to_integer<unsigned>(byte);
        out.push_back(digits[value>>4]);out.push_back(digits[value&15u]);
    }
    return out;
}
Json run_group(Memory& memory,const Json& row,NativeTu15PhysicsFrameFp& fp) {
    memory.writable=true;
    const auto gp=row.at("gp").get<std::array<std::uint32_t,8>>();
    const auto stack=gp[4],packet=stack-44u;
    const auto& a=row.at("args");
    NativeTu15CommandGroup44c80 args{a[0],a[1],a[2],a[3],a[4],a[5],a[6],a[7]};
    auto stores=Json::array();
    const auto store=[&](auto instruction,auto address,auto value,unsigned width) {
        std::array<std::byte,4> bytes{};
        for(unsigned i=0;i<width;++i)bytes[i]=std::byte(value>>(8*i));
        memory.write(address,std::span(bytes).first(width));
        if(address<0x62000000u||address>=0x62020000u)stores.push_back({instruction,address,value,width});
    };
    NativeTu15CommandPartServices services;
    services.packet=packet;
    services.prepare_45cd0=[&](auto unit,auto part,auto matrix,auto& arithmetic) {
        std::array<std::byte,44> initial{};
        memory.read(packet,initial);
        const auto result=native_tu15_command_part_prepare_45cd0(memory,unit,part,matrix,initial,arithmetic);
        for(const auto& s:result.stores())store(s.instruction,packet+s.offset,s.value,s.bytes);
        return result.accepted;
    };
    services.emit_41030=[&](const auto& emit,auto& arithmetic) {
        const auto result=native_tu15_command_emit_41030(memory,emit,arithmetic);
        for(const auto& s:result.rows())store(s.instruction,s.address,s.value,s.width);
    };
    const auto end=native_tu15_command_group_44c80(memory,args,stack,fp,services);
    std::array<std::byte,44> final_packet{};
    std::array<std::byte,8> controls{};
    memory.read(packet,final_packet);memory.read(stack+0x10u,controls);
    return Json{{"stores",stores},{"rejected",false},{"fp",{fp.control_word,fp.status,fp.mxcsr}},
        {"eax",end},{"esp",stack+36u},{"packet",hex(final_packet)},{"controls",hex(controls)}};
}
Json run(const Json& row,detail::CommandArithmeticPolicy policy) {
    Memory memory;
    for(const auto& bank:row.at("banks")) {
        const auto& hex=bank.at("before").get_ref<const std::string&>();
        std::vector<std::byte> data(hex.size()/2);
        for(std::size_t i=0;i<data.size();++i)data[i]=std::byte(16*nibble(hex[2*i])+nibble(hex[2*i+1]));
        memory.banks.push_back({bank.at("address"),std::move(data)});
    }
    const auto& f=row.at("before_fp");NativeTu15PhysicsFrameFp fp{f[0],f[1],f[2]};
    if(row.at("entry")==0x44c80)return run_group(memory,row,fp);
    if(row.at("entry")==0x4cbe0) {
        const auto& a=row.at("args");
        try {
            const auto result=native_tu15_material_selection_4cbe0(memory,{a[0],a[1],a[2],a[3],a[4],a[5],row.at("gp")[4]});
            auto stores=Json::array();
            for(const auto& s:result.rows())stores.push_back({s.instruction,s.address,s.value,s.width});
            return Json{{"residual",false},{"accepted",result.accepted},{"stores",stores}};
        } catch(const std::invalid_argument&) {return Json{{"residual",true}};}
    }
    if(row.at("entry")==0x42750 || row.at("entry")==0x42090) {
        auto stores=Json::array();
        memory.writable=true;memory.observed_writes=&stores;
        const auto appends=row.at("entry")==0x42090?native_tu15_queue_camouflage_42090(memory,fp):
            native_tu15_queue_sections_42750(memory,row.at("matrix"),fp);
        return Json{{"stores",stores},{"fp",{fp.control_word,fp.status,fp.mxcsr}},{"appends",appends}};
    }
    if(row.at("entry")==0x140550) {
        std::vector<SourceOpaqueSortRecord> records(row.at("gp")[1].get<unsigned>());
        memory.read(row.at("gp")[0],std::as_writable_bytes(std::span(records)));
        const auto order=row.at("source")==0x3bbc0?SourceOpaqueSortOrder::layer5:SourceOpaqueSortOrder::material;
        source_opaque_sort(records,order);
        return Json{{"records",hex(std::as_bytes(std::span(records)))},
                    {"fp",{fp.control_word,fp.status,fp.mxcsr}}};
    }
    SourceDirectPageIndex pages;
    if(policy==detail::CommandArithmeticPolicy::RetainedSse)memory.publish_retained_pages(pages);
    const auto& a=row.at("args");auto stores=Json::array();bool rejected=false;
    try {
        const auto plan=detail::command_emit(memory,{a[0],a[1],a[2],a[3],a[4],a[5],a[6],a[7],a[8]},fp,policy);
        for(const auto& s:plan.rows())stores.push_back({s.instruction,s.address,s.value,s.width});
    } catch(const std::invalid_argument&) {rejected=true;}
    return Json{{"stores",stores},{"rejected",rejected},{"fp",{fp.control_word,fp.status,fp.mxcsr}}};
}
}

int main() try {
    using Policy=detail::CommandArithmeticPolicy;
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    check_material_prefix();
    check_retained_selection();
#endif
    std::string line;
    while(std::getline(std::cin,line)) {
        const auto row=Json::parse(line);
        const auto expected=run(row,Policy::Full);
        const auto actual=row.at("entry")==0x41030 && !detail::reference_command_x87_scope()?
            run(row,Policy::RetainedSse):expected;
        if(actual!=expected)throw std::runtime_error("SSE-only 41030 differs from its full x87 scope");
        std::cout<<actual.dump()<<'\n'<<std::flush;
    }
    return 0;
} catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
