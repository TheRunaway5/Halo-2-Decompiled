#include "native_tu15_observed_frame_cases.hpp"
#include "rendering/models/native_tu15_model_bitmap.hpp"
#include "rendering/models/native_tu15_packed_triangle.hpp"
#include "rendering/models/native_tu15_texel_block.hpp"
#include "rendering/models/native_tu15_texel_expand.hpp"
#include "rendering/models/native_tu15_texel_fetch.hpp"
#include "rendering/models/native_tu15_texture_address.hpp"
#include "rendering/models/native_tu15_texture_dimensions.hpp"
#include "rendering/models/native_tu15_texture_format.hpp"
#include "rendering/models/native_tu15_texture_view.hpp"
#include "rendering/models/native_tu15_lightmap_interpolation.hpp"
#include "rendering/models/native_tu15_lightmap_uv.hpp"
#include "rendering/models/native_tu15_lightmap_sample.hpp"
#include "rendering/models/native_tu15_model_light_query.hpp"

namespace {
using namespace frame_misc_harness;
using Word = std::uint32_t;
constexpr Word stack=0x60080800u, directory=0x61000000u, root=0x62000000u;
constexpr Word row=0x63000000u, output=0x64000000u;

// Compare full child entry states, return addresses and the live stack.
// Values returned by these controlled children exercise both continuations.
void child(WorldState& s, Word entry, Word cleanup, Word result) {
    const Word ret=r(s.memory,s.gp[4],4);
    log_call(mix(entry_hash(s,entry),ret));
    if (policy==~0u) throw std::runtime_error("Bitmap child rejected");
    s.pop();
    s.gp[4]+=cleanup;
    s.gp[0]=result;
    s.gp[1]^=ret;
    s.gp[2]^=entry;
    s.xmm[2]=_mm_set_ss(2.f);
}
void run_1cf90(WorldState& s) { child(s,0x1cf90,0,policy); }
void run_12360(WorldState& s) { child(s,0x12360,0,policy); }
void run_138d90(WorldState& s) { child(s,0x138d90,4,row+4); }
void run_1346c0(WorldState& s) { child(s,0x1346c0,0,0xabcdeffeu); }

void run_15cb0(WorldState& s) { child(s,0x15cb0,0,0x11223344); }
// D3D90 runs the real D4F90 probe loop. It controls the hit and sampler
// status independently for the ordinary and flag-1 calls.
void run_14da70(WorldState& s) {
    const bool query=policy!=~0u && (policy&0x20000000u);
    child(s,0x14da70,16,0xa5000000u|(query ? 1u : policy&1u));
}
void run_d4350(WorldState& s) {
    Word status=(policy>>1)&3;
    if(policy!=~0u && (policy&0x20000000u)) {
        const auto flagged=r(s.memory,s.gp[4]+12,4)&1;
        status=(policy>>(flagged ? 4 : 0))&15;
    }
    child(s,0xd4350,16,status);
}
void run_e7bc0(WorldState& s) { child(s,0xe7bc0,0,(policy>>12)&15); }
void run_d3f70(WorldState& s) { child(s,0xd3f70,12,(policy>>8)&15); }

void dispatch(WorldState& s,Word target,Word site,bool tail) {
    if (tail) throw std::runtime_error("Unexpected bitmap tail call");
    log_call(mix(target,site));
    if (target==0x1346c0 && (site==0xd55f5 || site==0xd56ed))
        return child(s,target,0,0xabcdeffeu);
    if (target==0x1349e0 && (site==0x138a73 || site==0x138a94))
        return child(s,target,0,0x80103264u);
    if (target==0x407c00 && site==0x1d2ea) {
        const Word surface=s.gp[7],descriptor=s.gp[6];
        child(s,target,0,0);
        // Controlled metadata service. All conversions, the address query
        // and the complete mip chain execute in the compared routines.
        const Word format=surface ? r(s.memory,surface+13,1) : ~0u;
        const std::array<Word,2> dimensions{(policy&64) ? 1u : 64u,(policy&128) ? 2u : 32u};
        s.memory.write(descriptor,std::as_bytes(std::span(&format,1)));
        s.memory.write(descriptor+0x14,std::as_bytes(std::span(dimensions)));
        return;
    }
    if (target==0x13a030) {
        child(s,target,0,policy&32 ? 0 : row);
        return;
    }
    const bool request=target==0x12f910;
    if (!request && target!=0x12f800) throw std::runtime_error("Unexpected bitmap dispatch");
    const bool test=site==0xd3bfa || site==0xd3c09;
    const bool hit=(policy&(test ? 16 : 2))!=0 && (request || !(policy&8));
    child(s,target,request ? 8 : 0,hit ? 0x64001234 : 0);
}

void resource_record(Memory& m,Word n) {
    // A valid stamp can supply a row directly, including the retry after
    // a null pointer. Vary the signed order around the wrap boundary.
    constexpr Word stamps[]={0,4,0xffffffffu,0x7fffffff,0x80000000u};
    m.put(0x4f2d58,stamps[n%5]);
    m.put(row+0x70,stamps[(n/5)%5]);
    m.put(row+0x50,n%7==0 ? 0x68000000 : 0);
    m.put(row+0x54,n&4 ? 0xfedcba98 : 0);
    m.put(row+12,n&64 ? 0x12 : 0x11,2);
}

// The native fetch runs real block children. These controlled calls mark
// only the independent swizzle and float packing/conversion boundaries.
void run_358c0(WorldState& s) {
    const auto dest=r(s.memory,s.gp[4]+8,4);
    child(s,0x358c0,8,policy);
    constexpr std::array<Word,2> indices{0x5a,0xa0};
    s.memory.write(dest,std::as_bytes(std::span(indices)));
}
void run_134960(WorldState& s) { child(s,0x134960,0,0x3750217fu); }
void run_1349e0(WorldState& s) { child(s,0x1349e0,0,0x80103264u); }
void run_138360(WorldState& s) {
    const auto v=s.gp[0]&0xffffu;
    child(s,0x138360,0,v);
    s.xmm[0]=_mm_set_ss(std::bit_cast<float>(((v&0x8000u)<<16)|((v&0x7fe0u)<<8)|(((v&31u)+0x70u)<<23)));
}

#include "observed.inc"
#include "native_tu15_texel_block_cases.inc"
#include "native_tu15_texel_expand_cases.inc"
#include "native_tu15_texel_fetch_cases.inc"
#include "native_tu15_texture_address_cases.inc"
#include "native_tu15_texture_dimensions_cases.inc"
#include "native_tu15_texture_format_cases.inc"
#include "native_tu15_texture_view_cases.inc"
#include "native_tu15_lightmap_interpolation_cases.inc"
#include "native_tu15_lightmap_uv_cases.inc"
#include "native_tu15_lightmap_sample_cases.inc"
#include "native_tu15_model_light_query_cases.inc"

Word sample(Case& c,std::mt19937& rng,Word n) {
    const auto sp=stack+n%16;
    random_abi(rng,c,sp);
    c.full_observation=true;
    c.policy=n>=128 && n%37==0 ? ~0u : n;
    auto& m=c.memory;
    for (Word i=sp-192;i<sp+32;i+=4) m.put(i,rng());
    for (Word i=0;i<12;i+=4) m.put(output+i,rng());
    const Word handle=(rng()&0xffff0000u)|0x4567u;
    c.abi.gp[0]=n%32==0 ? ~0u : handle;
    c.abi.gp[7]=n%17==1 ? sp-12 : output;
    m.put(0x4f0414,directory);
    m.put(directory+(handle&0xffff)*16+8,n%32==1 ? 0u : root);
    m.put(root+0x44,n%32==2 ? 0u : n%32==3 ? ~0u : 1u);
    m.put(root+0x48,n%32==4 ? 0 : row);
    c.abi.eflags&=~0x400u; // Forward caller frame. Standalone 1D2D0 covers both directions.
    texture_source(m,0x68000000,n);
    texture_source(m,0x64001234,n);
    resource_record(m,n);
    m.put(sp+4,n&8 ? 2 : 0);
    m.put(0x46a0d0,0x3f800000);
    constexpr Word misses[]={root,row,0x4f0414,0x46a0d0,directory+0x45670,output};
    return misses[n%std::size(misses)];
}

Word resource(Case& c,std::mt19937& rng,Word n) {
    const auto sp=stack+n%16;
    random_abi(rng,c,sp);
    c.full_observation=true;
    c.policy=n>=128 && n%37==0 ? ~0u : n;
    auto& m=c.memory;
    for (Word i=sp-24;i<sp+8;i+=4) m.put(i,rng());
    resource_record(m,n);
    c.abi.gp[0]=row;
    if (n%23==21) {
        // The saved ESI word aliases the resource word.
        c.abi.gp[0]=sp-4-0x50;
        m.put(c.abi.gp[0]+0x70,4);
    }
    return n%2 ? 0x4f2d58 : row;
}

Word scene(Case& c,std::mt19937& rng,Word n) {
    const auto sp=stack+n%16;
    random_abi(rng,c,sp);
    c.full_observation=true;
    c.policy=n>=128 && n%37==0 ? ~0u : n;
    auto& m=c.memory;
    for (Word i=sp-192;i<sp+32;i+=4) m.put(i,rng());
    for (Word i=0;i<12;i+=4) m.put(output+i,rng());
    c.abi.gp[3]=n%17==5 ? sp-16 : output;
    c.abi.eflags&=~0x400u; // Forward caller frame. Standalone 1D2D0 covers both directions.
    texture_source(m,0x68000000,n);
    texture_source(m,0x64001234,n);
    resource_record(m,n);
    m.put(0x4ecc14,n%32==0 ? 0 : root);
    m.put(root+0x80,n%32==1 ? 0 : n%32==2 ? ~0u : 1);
    m.put(root+0x84,directory);
    m.put(directory+0x1c,n%32==3 ? ~0u : 0x53120000);
    m.put(sp+4,n&8 ? 2 : 0);
    m.put(0x46a0d0,0x3f800000);
    constexpr Word misses[]={root,row,0x4ecc14,0x46a0d0,directory,output,0x4f2d58};
    return misses[n%std::size(misses)];
}

Word mode(Case& c,std::mt19937& rng,Word n) {
    const auto sp=stack+n%16;
    random_abi(rng,c,sp);
    c.full_observation=true;
    c.abi.gp[0]=n<128 ? n%8 : n%2 ? n%6 : rng();
    c.memory.put(sp,rng());
    for (Word i=0;i<5;++i) c.memory.put(0x1404f8+i*4,i<3 ? 0x1404e9 : 0x1404dd);
    if (n>=128 && n%3==1) c.memory.put(0x1404f8+4*(n%5),n&4 ? 0x1d4a9 : 0xffffffffu);
    return 0x1404f8;
}

Word section(Case& c,std::mt19937& rng,Word n) {
    const auto sp=stack+n%16;
    random_abi(rng,c,sp);
    c.full_observation=true;
    auto& m=c.memory;
    m.put(sp,rng());
    c.abi.gp[1]=n%11 ? row : 0;
    m.put(row+12,n%11==1 ? ~0u : 0xb54e0023);
    m.put(0x4f0414,directory);
    m.put(directory+0x238,root);
    m.put(root+0x24,root+0x100);
    m.put(root+0x160,root+0x200);
    const Word index=n%11==2 ? 0xffff : n%11==3 ? 0x8000 : n%11==4 ? 0xfffe : n;
    m.put(root+0x200,index,2);
    m.put(root+0x108,output);
    m.put(output+12*sign_extend(index&0xffff,2),rng());
    constexpr Word misses[]={root,row,0x4f0414,directory+0x238,output};
    return misses[n%std::size(misses)];
}

Word dimensions(Case& c,std::mt19937& rng,Word n) {
    const auto sp=stack+n%16;
    random_abi(rng,c,sp);
    c.full_observation=true;
    auto& m=c.memory;
    for (Word i=sp-24;i<sp+24;i+=4) m.put(i,rng());
    const auto address=n%19==18 ? sp-16 : row;
    c.abi.gp[6]=address;
    c.abi.gp[2]=n<128 ? n%7 : rng();
    m.put(address+4,n<128 ? 39 : rng(),2);
    m.put(address+6,n<128 ? 14 : rng(),2);
    m.put(address+8,n<128 ? 7 : rng(),1);
    m.put(address+10,n%3 ? rng() : 2,2);
    m.put(address+14,n%2 ? 2 : 0,2);
    return address;
}

Word triangle(Case& c,std::mt19937& rng,Word n) {
    constexpr Word streams=0x66000000,indices=0x67000000,data=0x68000000;
    const Word sp=stack+n%16, tri=n%23;
    random_abi(rng,c,sp);
    c.full_observation=true;
    auto& m=c.memory;
    c.abi.gp[3]=tri;
    c.abi.gp[6]=n%13==8 ? sp-8 : output;
    for (Word i=sp-32;i<sp+32;i+=4) m.put(i,rng());
    for (Word i=0;i<12;i+=4) m.put(output+i,rng());
    m.put(sp+4,root);
    constexpr Word factors[]={0x3f800000u,0x3e800000u,0x7f812345u,0xffe02345u,
                              0u,1u,0x80000000u,0x7f800000u};
    m.put(sp+8,n<128 ? factors[n%8] : rng());
    m.put(sp+12,n<128 ? factors[n/8%8] : rng());
    constexpr Word counts[]={0,1,2,3,4,5,6,7,0xffffffffu,0x80000000u};
    m.put(root+0x38,counts[n%10]);
    m.put(root+0x3c,streams);
    m.put(root+0x24,indices);
    // Direct match, delayed match and exhausted scan. Each descriptor has
    // distinct packed values so an incorrect final selection is observable.
    for (Word i=3;i<=6;++i) {
        m.put(streams+32*i,i==3+(n%7) ? 0x30 : 0x40,1);
        m.put(streams+32*i+12,data+i*64);
        for (Word j=0;j<3;++j) m.put(data+i*64+4*j,rng());
    }
    for (Word i=0;i<3;++i) m.put(indices+6*tri+2*i,(n+i)%3,2);
    m.put(0x46a0d0,0x3f800000);
    m.put(0x46a25c,0x35800000);
    m.put(0x46a24c,0x3a001002);
    m.put(0x46a258,0x35000000);
    m.put(0x46a248,0x3a802008);
    constexpr Word misses[]={root,streams,indices,data,output,0x46a0d0};
    return misses[n%std::size(misses)];
}
} // namespace

int main(int argc,char** argv) {
    if (argc!=2) return 1;
    const auto count=std::stoul(argv[1]);
    Totals totals;
    std::set<Word> sites;
    exercise_observed(count,totals,true,model::run_d5610,model::update_d5610,sample,0xd5610,{},&sites);
    exercise_observed(count,totals,true,model::run_138fc0,model::update_138fc0,dimensions,0x138fc0,{},&sites);
    exercise_observed(count,totals,true,model::run_d5700,model::update_d5700,triangle,0xd5700,{},&sites);
    exercise_observed(count,totals,true,model::run_140510,model::update_140510,section,0x140510,{},&sites);
    exercise_observed(count,totals,true,model::run_d54d0,model::update_d54d0,scene,0xd54d0,{},&sites);
    exercise_observed(count,totals,true,model::run_d3b20,model::update_d3b20,resource,0xd3b20,{},&sites);
    exercise_observed(count,totals,true,model::run_d3b70,model::update_d3b70,resource,0xd3b70,{},&sites);
    exercise_observed(count,totals,true,model::run_d3bc0,model::update_d3bc0,resource,0xd3bc0,{},&sites);
    exercise_observed(count,totals,true,model::run_1404d0,model::update_1404d0,mode,0x1404d0,{},&sites);
    exercise_observed(count,totals,true,model::run_138510,model::update_138510,texel_offset,0x138510,{},&sites);
    exercise_observed(count,totals,true,model::run_138780,model::update_138780,texel_expand,0x138780,{},&sites);
    exercise_observed(count,totals,true,model::run_22a880,model::update_22a880,texel_rgb565,0x22a880,{},&sites);
    exercise_observed(count,totals,true,model::run_22a8e0,model::update_22a8e0,texel_color,0x22a8e0,{},&sites);
    exercise_observed(count,totals,true,model::run_22aa50,model::update_22aa50,texel_dxt3,0x22aa50,{},&sites);
    exercise_observed(count,totals,true,model::run_22aa90,model::update_22aa90,texel_dxt5,0x22aa90,{},&sites);
    exercise_observed(count,totals,true,model::run_138c20,model::update_138c20,texel_fetch,0x138c20,{},&sites);
    exercise_observed(count,totals,true,model::run_407aa0,model::update_407aa0,texture_dimensions,0x407aa0,{},&sites);
    exercise_observed(count,totals,true,model::run_407ca0,model::update_407ca0,texture_address,0x407ca0,{},&sites);
    exercise_observed(count,totals,true,model::run_405770,model::update_405770,texture_resource_type,0x405770,{},&sites);
    exercise_observed(count,totals,true,model::run_1d490,model::update_1d490,texture_decode,0x1d490,{},&sites);
    exercise_observed(count,totals,true,model::run_138f70,model::update_138f70,texture_mip_chain,0x138f70,{},&sites);
    exercise_observed(count,totals,true,model::run_1d2d0,model::update_1d2d0,texture_view,0x1d2d0,{},&sites);
    exercise_observed(count,totals,true,model::run_d5130,model::update_d5130,lightmap_interpolation,0xd5130,{},&sites);
    exercise_observed(count,totals,true,model::run_d5300,model::update_d5300,lightmap_uv,0xd5300,{},&sites);
    exercise_observed(count,totals,true,model::run_d4f90,model::update_d4f90,lightmap_sample,0xd4f90,{},&sites);
    exercise_observed(count,totals,true,model::run_d3d90,model::update_d3d90,model_light_query,0xd3d90,{},&sites);
    exercise_observed(count,totals,true,cache::run_d5610,cache::update_d5610,sample,0xd5610,{},&sites);
    exercise_observed(count,totals,true,cache::run_138fc0,cache::update_138fc0,dimensions,0x138fc0,{},&sites);
    exercise_observed(count,totals,true,cache::run_d5700,cache::update_d5700,triangle,0xd5700,{},&sites);
    exercise_observed(count,totals,true,cache::run_140510,cache::update_140510,section,0x140510,{},&sites);
    exercise_observed(count,totals,true,cache::run_d54d0,cache::update_d54d0,scene,0xd54d0,{},&sites);
    exercise_observed(count,totals,true,cache::run_d3b20,cache::update_d3b20,resource,0xd3b20,{},&sites);
    exercise_observed(count,totals,true,cache::run_d3b70,cache::update_d3b70,resource,0xd3b70,{},&sites);
    exercise_observed(count,totals,true,cache::run_d3bc0,cache::update_d3bc0,resource,0xd3bc0,{},&sites);
    exercise_observed(count,totals,true,cache::run_1404d0,cache::update_1404d0,mode,0x1404d0,{},&sites);
    exercise_observed(count,totals,true,cache::run_138510,cache::update_138510,texel_offset,0x138510,{},&sites);
    exercise_observed(count,totals,true,cache::run_138780,cache::update_138780,texel_expand,0x138780,{},&sites);
    exercise_observed(count,totals,true,cache::run_22a880,cache::update_22a880,texel_rgb565,0x22a880,{},&sites);
    exercise_observed(count,totals,true,cache::run_22a8e0,cache::update_22a8e0,texel_color,0x22a8e0,{},&sites);
    exercise_observed(count,totals,true,cache::run_22aa50,cache::update_22aa50,texel_dxt3,0x22aa50,{},&sites);
    exercise_observed(count,totals,true,cache::run_22aa90,cache::update_22aa90,texel_dxt5,0x22aa90,{},&sites);
    exercise_observed(count,totals,true,cache::run_138c20,cache::update_138c20,texel_fetch,0x138c20,{},&sites);
    exercise_observed(count,totals,true,cache::run_407aa0,cache::update_407aa0,texture_dimensions,0x407aa0,{},&sites);
    exercise_observed(count,totals,true,cache::run_407ca0,cache::update_407ca0,texture_address,0x407ca0,{},&sites);
    exercise_observed(count,totals,true,cache::run_405770,cache::update_405770,texture_resource_type,0x405770,{},&sites);
    exercise_observed(count,totals,true,cache::run_1d490,cache::update_1d490,texture_decode,0x1d490,{},&sites);
    exercise_observed(count,totals,true,cache::run_138f70,cache::update_138f70,texture_mip_chain,0x138f70,{},&sites);
    exercise_observed(count,totals,true,cache::run_1d2d0,cache::update_1d2d0,texture_view,0x1d2d0,{},&sites);
    exercise_observed(count,totals,true,cache::run_d5130,cache::update_d5130,lightmap_interpolation,0xd5130,{},&sites);
    exercise_observed(count,totals,true,cache::run_d5300,cache::update_d5300,lightmap_uv,0xd5300,{},&sites);
    exercise_observed(count,totals,true,cache::run_d4f90,cache::update_d4f90,lightmap_sample,0xd4f90,{},&sites);
    std::printf("{\"compared\":%llu,\"sites\":%u,\"faults\":%llu,\"stores\":%llu,\"children\":%llu}\n",
                (unsigned long long)totals.compared,unsigned(sites.size()),(unsigned long long)totals.faults,
                (unsigned long long)totals.stores,(unsigned long long)totals.children);
}
