#include "halo2/native_tu15_object_lighting_3daf0.hpp"
#include "../src/rendering/models/retained_lighting_conversion.hpp"
#include <algorithm>
#include <bit>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <nlohmann/json.hpp>
// Native side of tools/validate_native_tu15_object_lighting_3daf0.py: one
// JSON row per line in; the final banks, EAX and FP words out. The D3D90
// owner is the original's unavailable-bank prefix (D3D90..D3DDC); a case
// whose banks pass those gates belongs to the live query owner instead.
namespace {
using namespace halo2;using J=nlohmann::json;
struct Memory:SourcePhysicsContactMemory {
    struct Bank {std::uint32_t address;std::vector<std::byte> bytes;};std::vector<Bank> banks;
    bool ordinary{};
    std::optional<std::span<const std::byte>> try_read_view(std::uint32_t at,std::size_t n)const noexcept override {
        if(ordinary)for(const auto& b:banks)
            if(at>=b.address && std::uint64_t(at-b.address)+n<=b.bytes.size())
                return std::span(b.bytes).subspan(at-b.address,n);
        return std::nullopt;
    }
    Bank& find(std::uint32_t at,std::size_t n) {
        for(auto& b:banks)if(at>=b.address&&std::uint64_t(at-b.address)+n<=b.bytes.size())return b;
        throw std::runtime_error("Unmapped native 3DAF0 access at "+std::to_string(at));
    }
    void read(std::uint32_t at,std::span<std::byte> out)const override {
        auto& b=const_cast<Memory*>(this)->find(at,out.size());std::copy_n(b.bytes.begin()+(at-b.address),out.size(),out.begin());
    }
    void write(std::uint32_t at,std::span<const std::byte> in)override {
        auto& b=find(at,in.size());std::copy(in.begin(),in.end(),b.bytes.begin()+(at-b.address));
    }
    std::uint32_t word(std::uint32_t at)const {std::array<std::byte,4> b{};read(at,b);std::uint32_t v{};
        for(unsigned i=0;i<4;++i)v|=std::to_integer<std::uint32_t>(b[i])<<(8*i);return v;}
};
void conversion_checks() {
    using Word=std::uint32_t;
    using Conversion=model_lighting::Conversion;
    const auto check=[](bool ok){if(!ok)throw std::runtime_error("Retained D65C0 input or store changed");};
    constexpr Word out=256;
    std::array<std::byte,2048> memory{};
    const auto view=[&](Word at,unsigned n) {
        return std::uint64_t(at)+n<=memory.size()?memory.data()+at:nullptr;
    };
    Conversion plan;
    plan.input={0xe0000001,0x80000001,out,1,{1,2,3,4,5},{0x27f,0x4200,0x1f80}};
    for(Word at:{0u,4u,0u,64u,72u})plan.read(at,view(at,4),4);
    for(Word i=0;i<20;++i) {
        const auto at=out+4*i;
        plan.store(at,i);
        plan.read(at,&i,4);
        plan.store(at,i+1);
        plan.store(at,i+1);
    }
    const auto input=plan.input;
    check(plan.matches(input,view));
    unsigned ordinal{};
    plan.replay([&](Word at,Word value){
        check(at==out+4*(ordinal/3) && value==ordinal/3+(ordinal%3!=0));
        ++ordinal;
    });
    check(ordinal==60);
    for(auto address:{0u,7u,64u,75u}) {
        memory[address]=std::byte{1};
        check(!plan.matches(input,view));
        memory[address]={};
    }
    memory[68]=std::byte{1}; // A field skipped by the authored evaluator.
    check(plan.matches(input,view));
    check(!plan.matches(input,[&](Word at,unsigned n){return at==64?nullptr:view(at,n);}));
    check(!plan.matches(input,[&](Word at,unsigned n){return at==64?view(out,n):view(at,n);}));
    for(auto field:{&Conversion::Input::object,&Conversion::Input::token,&Conversion::Input::output}) {
        auto changed=input;changed.*field^=0x10000u;check(!plan.matches(changed,view));
    }
    auto changed=input;changed.type=-1;check(!plan.matches(changed,view));
    for(unsigned i=0;i<input.sample.size();++i) {
        changed=input;changed.sample[i]^=0x80000000u;check(!plan.matches(changed,view));
    }
    changed=input;changed.fp.mxcsr^=0x4000;check(!plan.matches(changed,view));
    changed=input;changed.fp.status^=0x200;check(!plan.matches(changed,view));
    changed=input;changed.fp.control_word^=0x100;check(!plan.matches(changed,view));
    auto unsafe=plan;
    unsafe.store(out+0x50,0);
    check(!unsafe.matches(input,view) && unsafe.refusal()==Conversion::Refusal::Unsafe);
    unsafe=plan;
    for(unsigned i=0;i<5;++i)unsafe.store(out,0);
    check(!unsafe.matches(input,view) && unsafe.refusal()==Conversion::Refusal::Stores);
    unsafe=plan;
    for(Word i=0;i<80;++i)unsafe.read(80+2*i,view(80+2*i,1),1);
    check(!unsafe.matches(input,view) && unsafe.refusal()==Conversion::Refusal::Ranges);
    unsafe=plan;
    for(Word i=1024;i<1800;i+=8)unsafe.read(i,view(i,8),8);
    check(!unsafe.matches(input,view) && unsafe.refusal()==Conversion::Refusal::Bytes);

    // Interleave four independent curves in descending order. Multiple
    // passes must preserve every sampled byte and none of the gaps.
    auto packed=plan;
    for(Word i=0;i<48;++i)for(Word curve:{2u,0u,3u,1u}) {
        const auto at=512+64*curve+47-i;
        memory[at]=std::byte(at*31+7);
        packed.read(at,view(at,1),1);
    }
    check(packed.matches(input,view));
    for(Word at=512;at<768;++at) {
        memory[at]^=std::byte{0x40};
        check(packed.matches(input,view)==(at%64>=48));
        memory[at]^=std::byte{0x40};
    }
    check(!packed.matches(input,[&](Word at,unsigned n){return at>=512 && n>1?nullptr:view(at,n);}));
    memory[552]^=std::byte{1};
    packed.read(552,view(552,1),1);
    memory[552]^=std::byte{1};
    check(!packed.matches(input,view) && packed.refusal()==Conversion::Refusal::Unsafe);
    Conversion prior;
    prior.input=input;
    prior.read(out,view(out,4),4);
    prior.read(0,view(0,4),4);
    for(Word i=0;i<20;++i)prior.store(out+4*i,i);
    check(!prior.matches(input,view));
}
void reuse_checks() {
    using Word=std::uint32_t;
    constexpr Word object=0xe0010001,body=0x501000,record=0x502000,row=0x503000,blob=0x504000;
    Memory m;
    m.banks.push_back({0x460000,std::vector<std::byte>(0x100000)});
    const auto put=[&](Word p,Word v,unsigned n=4){m.write(p,std::as_bytes(std::span(&v,1)).first(n));};
    const auto check=[](bool test){if(!test)throw std::runtime_error("3DAF0 lighting reuse check failed");};
    put(0x4ecbd0,0x500000);put(0x500044,0x500100);put(0x500114,body);
    put(body+0x14,~0u);put(body+0xd0,0xffff,2);put(body+0xcc,0x80000000);
    put(0x515f14,0x500200);put(0x500244,record);
    put(record+2,0x101,2);put(record+4,object);put(record+8,99);put(record+12,99);
    put(record+0x30,0x3f000000);put(record+0x3c,0x718233);put(record+0x40,0x819344);
    put(0x4f0414,0x500300);put(0x500308,0x500400);put(0x500318,0x500500);
    put(0x4ecc20,0x500600);put(0x50093c,1);put(0x500500,1);put(0x500504,row);put(row,1);
    put(0x474d10,0x500a00);put(0x500a08,0x3f800000);put(0x46a0d0,0x3f800000);
    // Kind 4 with zero slope and a mutable intercept. All four references
    // point at the same blob, including the +88 scale published at +1C.
    for(Word offset:{0x24u,0x60u,0x80u,0x88u}){put(row+offset,1);put(row+offset+4,blob);}
    put(blob,4);put(blob+8,0x3f800000);put(blob+0x28,0x3f000000);
    const auto run=[&](Word frame,Word expected,Word mxcsr=0x1f80u){
        put(0x4c6854,frame);
        auto reference=m;
        reference.ordinary=false;
        NativeTu15PhysicsFrameFp a{0x27f,0,mxcsr},b=a;
        NativeTu15ObjectLightingStats stats;
        const auto x=native_tu15_object_lighting_3daf0(reference,object,0,a,{});
        const auto y=native_tu15_object_lighting_3daf0(m,object,0,b,{},&stats);
        check(x==y && y==record+0x54 && m.word(y+0x1c)==expected);
        check(a.control_word==b.control_word && a.status==b.status && a.mxcsr==b.mxcsr);
        check(m.banks[0].bytes==reference.banks[0].bytes);
        return stats;
    };
    const auto enabled=[](const char* name){const char* p=std::getenv(name);return !(p && *p && *p!='0');};
    const auto reuse=enabled("HALO2_REFERENCE_LIGHTING_REUSE") && enabled("HALO2_REFERENCE_MODEL_PAGE_READS");
    m.ordinary=true;
    run(100,0x3f000000);
    const auto warm=run(101,0x3f000000);
    check((warm.resident!=0)==reuse && (warm.reused!=0)==reuse);
    put(blob+0x28,0x3e800000);
    check(!run(102,0x3e800000).reused);
    check(!run(103,0x3e800000,0x5f80u).reused);
    put(blob+8,0x3f000000);
    run(104,0x3e000000,0x5f80u);
    m.ordinary=false;
    const auto device=run(105,0x3e000000,0x5f80u);
    check(!device.resident && !device.reused);
    m.ordinary=true;
    put(body+0xc1,1,1);put(blob+0x28,0);
    check(run(106,0x3e000000).frozen==1);
    put(record+8,107);put(body+0xc1,0,1);
    check(run(107,0x3e000000).unchanged==1);
    check(run(108,0).conversions==1);

    // Kind 10 resolves four control points per layer. They share a
    // reference, kind and stride, but have separate curve coefficients.
    m.banks.push_back({0x440000,std::vector<std::byte>(0x10000)});
    put(0x44b884u+10,12,1);put(0x46a0ec,0x38d1b717);
    put(blob,0x10a);put(blob+8,0x3f800000);
    for(Word layer:{0u,0x30u}) {
        put(blob+layer+0x14,0x3f800000);
        put(blob+layer+0x24,0x3f800000);
        put(blob+layer+0x40,0x3f000000);
    }
    run(109,0x3f000000);
    check((run(110,0x3f000000).reused!=0)==reuse);
    put(blob+0x70,0x3e800000);
    check(!run(111,0x3e800000).reused);
}
std::string hex(std::span<const std::byte> bytes) {
    static constexpr char digits[]="0123456789abcdef";std::string s;s.reserve(bytes.size()*2);
    for(auto b:bytes){const auto v=std::to_integer<unsigned>(b);s+=digits[v>>4];s+=digits[v&15u];}return s;
}
std::vector<std::byte> bytes(const std::string& s) {
    std::vector<std::byte> b(s.size()/2);
    for(std::size_t n=0;n<b.size();++n)b[n]=std::byte(std::stoul(s.substr(2*n,2),nullptr,16));
    return b;
}
J run(const J& row,NativeTu15ObjectLightingStats& stats) {
    Memory m;
    for(const auto& b:row.at("banks"))m.banks.push_back({b.at("address").get<std::uint32_t>(),bytes(b.at("before"))});
    const auto control=row.at("before_fp");
    NativeTu15PhysicsFrameFp fp{control[0].get<std::uint16_t>(),control[1].get<std::uint16_t>(),control[2].get<std::uint32_t>()};
    NativeTu15ObjectLightingServices services;
    services.query=[&m](std::uint32_t,std::uint32_t,std::uint32_t)->bool {
        // D3D90..D3DDC: no lightmap bank, BSP or matching group: AL=1, no store.
        const auto lightmaps=m.word(0x4ecc14u),structure=m.word(0x4ecc18u);
        if(!lightmaps || std::bit_cast<std::int32_t>(m.word(lightmaps+0x80u))<=0 || !structure)return true;
        const auto group=m.word(lightmaps+0x84u);
        if(m.word(group+0x1cu)==0xffffffffu || m.word(group+4u)!=m.word(structure+8u))return true;
        throw std::runtime_error("Physical case reaches the live D3D90 query owner");
    };
    const auto entry=row.at("entry").get<std::uint32_t>();
    const auto gp=row.at("gp").get<std::array<std::uint32_t,8>>();
    std::uint32_t eax=0;
    if(entry==0x3daf0u)eax=native_tu15_object_lighting_3daf0(m,gp[0],row.at("matrix").get<std::uint32_t>(),fp,services,&stats);
    else throw std::runtime_error("Unsupported native 3DAF0 test entry");
    J out;out["eax"]=eax;out["fp"]=J::array({fp.control_word,fp.status,fp.mxcsr});
    J banks=J::array();for(const auto& b:m.banks)banks.push_back({{"address",b.address},{"after",hex(b.bytes)}});
    out["banks"]=banks;return out;
}
}
int main() {
    try {
        conversion_checks();
        reuse_checks();
        NativeTu15ObjectLightingStats stats;std::string line;
        while(std::getline(std::cin,line)) {
            if(line.empty())continue;
            auto out=run(J::parse(line),stats);
            const auto& s=stats;
            out["coverage"]=J::array({s.calls,s.default_banks,s.probe_banks,s.roots,s.children,s.uncached_children,
                s.acquisitions,s.allocations,s.evictions,s.updates,s.unchanged,s.frozen,s.due,s.near_skips,s.queries,
                s.query_hits,s.interpolations,s.rotations,s.snaps,s.conversions,s.conversion_fallbacks,s.color_publications});
            stats={};
            std::cout<<out.dump()<<'\n'<<std::flush;
        }
        return 0;
    } catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
