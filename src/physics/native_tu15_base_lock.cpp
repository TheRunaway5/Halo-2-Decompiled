#include "halo2/native_tu15_base_lock.hpp"
#include "halo2/native_tu15_lazy_heap.hpp"
#include "halo2/native_tu15_main_heap_release.hpp"
#include "halo2/native_tu15_raw_allocator.hpp"

namespace halo2 {
namespace {
using namespace native_tu15_base_lock_detail;

void store_word(SourcePhysicsContactMemory& memory,const SourcePhysicsContactRecordObserver& observer,
    std::uint32_t site,std::uint32_t address,std::uint32_t value) {
    std::array<std::byte,4> bytes{};
    for(unsigned n=0;n<4;++n) bytes[n]=std::byte(value>>(n*8u));
    SourcePhysicsContactRecordStore event{site,address,{},{}};
    if(observer) {
        event.before.resize(bytes.size());
        memory.read(address,event.before);
        event.written.assign(bytes.begin(),bytes.end());
    }
    memory.write(address,bytes);
    if(observer) observer(event);
}

void release_name(SourcePhysicsContactMemory& memory,std::uint32_t address,
    NativeTu15PhysicsFrameFp& fp,const SourcePhysicsContactRecordObserver& observer) {
    const auto registry_allocator=word(memory,0x48c938u);
    if(word(memory,word(memory,registry_allocator)+4u)!=0x149c40u)
        throw std::runtime_error("Native TU1.5 base lock requires its raw name release router");
    NativeTu15RawAllocatorMemory allocator(memory);
    NativeTu15RawAllocatorServices raw;
    raw.default_heap=[&](NativeTu15PhysicsFrameFp&) {return native_tu15_require_published_default_heap(memory);};
    raw.release_owner=[&](const NativeTu15RawReleaseRequest& request,NativeTu15PhysicsFrameFp& context) {
        if(request.owner==0x2331a0u) {
            NativeTu15ArrayGrowthServices tagged;
            tagged.release=[&](const NativeTu15ArrayReleaseRequest& release,NativeTu15PhysicsFrameFp&) {
                if(release.owner!=0x233420u)
                    throw std::runtime_error("Native TU1.5 base lock requires its tagged pool release owner");
                NativeTu15PoolMemory pool(memory,release.receiver,observer);
                if(!native_tu15_pool_release(pool,release.data,release.bytes))
                    throw std::runtime_error("Native TU1.5 base lock requires its large pool release owner");
            };
            native_tu15_release_tagged_raw_block(memory,request.receiver,request.data,context,tagged,observer);
            return;
        }
        if(request.owner!=0x232ac0u || word(memory,word(memory,request.receiver)+12u)!=0x232c80u)
            throw std::runtime_error("Native TU1.5 base lock requires its raw main heap release owner");
        native_tu15_remove_main_heap_allocation(memory,request.receiver,request.data,observer);
    };
    native_tu15_route_raw_release(allocator,address,fp,raw);
}

// 2E3430 preserves cluster order by moving a key only when its original
// probe would have crossed the current hole. The three ranges distinguish
// candidates and homes on either side of the wrap through slot zero.
bool fills_hole(std::uint32_t candidate,std::uint32_t key_home,
    std::uint32_t hole,std::uint32_t first) {
    if(candidate>=first && key_home>hole) return false;
    if(candidate<hole && (key_home>hole || key_home<=candidate)) return false;
    return key_home<=hole || key_home>=first;
}

void remove_slot(SourcePhysicsContactMemory& memory,std::uint32_t registry,std::uint32_t hole,
    const SourcePhysicsContactRecordObserver& observer) {
    const auto count=word(memory,registry+4u);
    store_word(memory,observer,0x2e3436u,registry+4u,count-1u);
    auto keys=word(memory,registry);
    store_word(memory,observer,0x2e3441u,keys+hole*4u,0);
    auto mask=word(memory,registry+8u);
    keys=word(memory,registry);
    auto previous=(hole-1u)&mask;
    while(word(memory,keys+previous*4u)) previous=(previous-1u)&mask;
    const auto first=(previous+1u)&mask;

    for(auto candidate=(hole+1u)&mask;word(memory,keys+candidate*4u);
        candidate=(candidate+1u)&mask) {
        keys=word(memory,registry);
        const auto key=word(memory,keys+candidate*4u);
        if(fills_hole(candidate,home(key,mask),hole,first)) {
            store_word(memory,observer,0x2e34b2u,keys+hole*4u,key);
            mask=word(memory,registry+8u);
            keys=word(memory,registry);
            const auto values=keys+(mask+1u)*4u;
            const auto name=word(memory,values+candidate*4u);
            store_word(memory,observer,0x2e34c3u,values+hole*4u,name);
            keys=word(memory,registry);
            store_word(memory,observer,0x2e34c9u,keys+candidate*4u,0);
            hole=candidate;
        }
        mask=word(memory,registry+8u);
        keys=word(memory,registry);
    }
}
} // namespace

void native_tu15_release_base_lock(SourcePhysicsContactMemory& memory,std::uint32_t object,
    NativeTu15PhysicsFrameFp& fp,const SourcePhysicsContactRecordObserver& observer) {
    const auto registry=word(memory,0x48c93cu)+8u;
    if(const auto slot=find_slot(memory,registry,object)) {
        const auto mask=word(memory,registry+8u);
        const auto keys=word(memory,registry);
        release_name(memory,word(memory,keys+(mask+1u+*slot)*4u),fp,observer);
        remove_slot(memory,registry,*slot,observer);
    }
    clear_flag(memory,object,observer);
}
} // namespace halo2
