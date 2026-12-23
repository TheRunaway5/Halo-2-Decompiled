#include "rendering/world/source_depth_material_jobs.hpp"
#include "halo2/material_pass_bank.hpp"
#include "halo2/texture_pixels.hpp"
#include <atomic>
#include <cfenv>
#include <iostream>
#include <source_location>
#include <stdexcept>
#include <thread>

namespace {
using namespace halo2;
void require(bool ok,std::source_location place=std::source_location::current()) {
    if(!ok)throw std::runtime_error("Depth material job test failed at line "+std::to_string(place.line()));
}
struct Snapshot {
    std::size_t index{};
    std::vector<std::byte> tokens;
    TexturePixels texture;
    std::uint32_t generation{};
};
struct Source {
    TexturePixels image{std::byte{0x47},std::byte{0xff}};
    MaterialPassBank passes;
    explicit Source(std::uint32_t serial) {
        auto& p=passes.emplace_back();
        p.template_pass=serial;
        p.vertex_code={std::byte{0x42},std::byte{0x70}};
    }
};
struct Fault {unsigned slot{};bool authored{};};
void run(std::size_t count,int reject=-1,int malformed=-1,int retry=-1,bool sealed=true,bool reusable=true) {
    const bool parallel=detail::use_depth_material_jobs(sealed,reusable,count);
    const auto owner=std::this_thread::get_id();
    Source source(0x1c34u);
    auto& exposed=source.image[0];
    const Source& frozen=source;
    std::vector<std::size_t> checked;
    std::vector<unsigned> attempts(count);
    std::atomic<unsigned> pending{};
    std::atomic<unsigned> borrowed{};
    const auto first=count/4;
    std::vector<unsigned char> accepted(count);
    std::vector<Snapshot> snapshots;
    const auto admit=[&](std::size_t n) {
        require(owner==std::this_thread::get_id() && checked.size()==n);
        if(!parallel || n>=first)require(pending.load()==0);
        if(parallel && n==first && malformed<0 && retry<0)
            require(borrowed.load()==count-first);
        checked.push_back(n);
        if(int(n)==reject)throw Fault{unsigned(n),true};
        accepted[n]=true;
    };
    const auto copy=[&](std::size_t n) {
        ++attempts[n];
        const auto& pass=frozen.passes.at(0);
        const bool speculative=!accepted[n];
        struct Outstanding {
            std::atomic<unsigned>& value;
            ~Outstanding(){--value;}
        };
        ++pending;
        Outstanding release{pending};
        if(speculative) {
            ++borrowed;
            errno=EDOM;
        }
        if(int(n)==malformed || (int(n)==retry && !accepted[n]))throw Fault{unsigned(n),false};
        return Snapshot{n,pass.vertex_code,frozen.image,pass.template_pass};
    };
    errno=ERANGE;
    try {
        detail::prepare_depth_material_owners(snapshots,count,sealed,reusable,admit,copy);
        require(reject<0 && malformed<0);
    } catch(const Fault& fault) {
        const bool authored=reject>=0 && (malformed<0 || reject<=malformed);
        const unsigned slot=unsigned(authored?reject:malformed);
        require(fault.authored==authored && fault.slot==slot);
        require(checked.size()==slot+1 && checked.back()==slot);
        require(errno==ERANGE && pending.load()==0);
        return;
    }
    require(errno==ERANGE && pending.load()==0);
    require(bool(borrowed.load())==parallel);
    require(checked.size()==count && snapshots.size()==count);
    exposed=std::byte{0};
    source.passes.at(0).vertex_code[1]=std::byte{0};
    source.passes.at(0).template_pass=1;
    // Reuse the actual input address with changed pass metadata and a live
    // writable pixel alias. Both generations must remain independent.
    std::vector<Snapshot> replacement;
    if(retry<0) {
        checked.clear();
        borrowed=0;
        for(auto& flag:accepted)flag=0;
        detail::prepare_depth_material_owners(replacement,count,sealed,reusable,admit,copy);
        require(replacement.size()==count && checked.size()==count && pending.load()==0);
        exposed=std::byte{0x91};
    }
    for(std::size_t n=0;n<count;++n) {
        const auto& item=snapshots[n];
        require(item.index==n && item.generation==0x1c34u);
        require(item.tokens.size()==2 && item.tokens[1]==std::byte{0x70});
        require(item.texture[0]==std::byte{0x47});
        if(retry<0) {
            const auto& next=replacement[n];
            require(next.index==n && next.generation==1 && next.tokens[1]==std::byte{0});
            require(next.texture[0]==std::byte{0} && attempts[n]==2);
        } else require(attempts[n]==(parallel && int(n)==retry && n>=first?2u:1u));
    }
}
}
int main() {
    const bool disabled=std::getenv("HALO2_REFERENCE_INLINE_DEPTH_MATERIALS") ||
        std::getenv("HALO2_REFERENCE_INLINE_CAMERA_JOBS") || std::getenv("HALO2_REFERENCE_MAIN_THREAD_DEPTH_INPUT") ||
        std::getenv("HALO2_VERIFY_DEPTH_MATERIAL_OWNERS") || std::getenv("HALO2_REFERENCE_FULL_DEPTH_MATERIAL_LOADS") ||
        std::getenv("HALO2_VERIFY_ACTIVE_MATERIALS") ||
        std::getenv("HALO2_REFERENCE_AUTHORED_PASS_LOOKUP");
    const bool eligible=!disabled && native_parallel_workers()!=0;
    require(detail::use_depth_material_jobs(true,true,96)==eligible);
    require(!detail::use_depth_material_jobs(true,true,95));
    require(!detail::use_depth_material_jobs(true,false,145));
    require(!detail::use_depth_material_jobs(false,true,145));
    run(145,-1,-1,-1,false,true);
    run(145,-1,-1,-1,true,false);
    const auto old_rounding=std::fegetround();
    require(std::fesetround(FE_DOWNWARD)==0);
    std::feraiseexcept(FE_INVALID);
    for(auto count:{0u,1u,3u,4u,7u,95u,96u,97u,145u,172u,251u})run(count);
    for(int n=0;n<145;++n) {
        run(145,n);
        run(145,-1,n);
        run(145,n,n);
        run(145,n,144-n);
        run(145,-1,-1,n);
    }
    // A nested pool executes each band inline. This is still an ordered
    // handoff with an isolated projection and the complete retry path.
    native_parallel_for(3,[](auto){run(155,-1,-1,87);run(113,62,51);});
    require(std::fegetround()==FE_DOWNWARD && std::fetestexcept(FE_INVALID));
    require(std::fesetround(old_rounding)==0);
    std::cout<<"Depth material ordering, copy, lifetime and retry checks passed. Workers "<<native_parallel_workers()<<'\n';
}
