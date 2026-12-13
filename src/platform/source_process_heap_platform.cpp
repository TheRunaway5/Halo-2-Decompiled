#include "halo2/source_process_heap_platform.hpp"
#include "halo2/detail/native_tu15_heap_free.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "platform/source_process_heap_platform_bindings.hpp"
#include <algorithm>
#include <bit>
#include <system_error>

namespace halo2 {
namespace {
std::uint32_t word(const SourceRuntimeMemory &memory, std::uint32_t address) {
    const auto bytes=memory.view(address,4);
    std::uint32_t result=0;
    for(unsigned i=0;i<4;++i) result|=std::to_integer<std::uint32_t>(bytes[i])<<(i*8);
    return result;
}
void put(SourceRuntimeMemory &memory, std::uint32_t address, std::uint32_t value) {
    std::array<std::byte,4> bytes;
    for(unsigned i=0;i<4;++i) bytes[i]=std::byte(value>>(i*8));
    memory.write(address,bytes);
}

struct HeapMemoryCall {
    physics_platform_call_detail::Binding call;
    std::int32_t base_offset, size_offset;
    std::uint32_t type;
};

// Both image layouts share the same argument cells. The two register calls
// load their allocation target from the same import as descriptor growth.
constexpr std::array<HeapMemoryCall,7> additional_memory_calls{{
    {{0x2d972du,0x800000b8u,0x2d9733u,0x2dd1e3u}, -12, -4, 0x1000u},
    {{0x2d976fu,0x800000b8u,0x2d9771u,0x2dd221u},   8, -8, 0x2000u},
    {{0x2d9789u,0x800000b8u,0x2d978bu,0x2dd23bu},   8, -4, 0x1000u},
    {{0x2d979cu,0x800000c7u,0x2d97a2u,0x2dd252u},   8, -8, 0x8000u},
    {{0x2da355u,0x800000b8u,0x2da35bu,0x2dde0bu},  28, 12, 0x1000u},
    {{0x2daacfu,0x800000c7u,0x2daad5u,0x2de585u}, -28, 16, 0x8000u},
    {{0x2db2c9u,0x800000b8u,0x2db2cfu,0x2ded7fu}, -36, -32,0x1000u},
}};

constexpr std::array<HeapMemoryCall,6> tu15_growth_memory_calls{{
    {{0x2dd3d8u,0x800000b8u,0u,0x2dd3deu}, 12,   0, 0x1000u},
    {{0x2dde05u,0x800000b8u,0u,0x2dde0bu}, 28,  12, 0x1000u},
    {{0x2ddf6fu,0x800000b8u,0u,0x2ddf71u}, -4,   8, 0x2000u},
    {{0x2ddf95u,0x800000b8u,0u,0x2ddf97u}, -4,   8, 0x2000u},
    {{0x2ddfcau,0x800000b8u,0u,0x2ddfccu}, -4, -16, 0x1000u},
    {{0x2de031u,0x800000c7u,0u,0x2de037u}, -4,   8, 0x8000u},
}};

constexpr HeapMemoryCall tu15_free_pages{{0x2de150u,0x800000c7u,0u,0x2de156u},-4,12,0x4000u};
constexpr HeapMemoryCall tu15_free_reservation{{0x2df042u,0x800000c7u,0u,0x2df048u},-44,-32,0x8000u};
constexpr auto legacy_heap_image = SourcePhysicsContactImage::MapPack11;

bool run_heap_memory_call(SourceRuntimeMemory &memory,const SourcePhysicsContactRuntimeCall &call,
    SourcePhysicsContactRuntimeAbi &abi,SourceRuntimeHostVirtualMemory &vm,
    const SourceProcessHeapMemoryObserver &observe,const HeapMemoryCall &binding,
    std::uint32_t expected,bool round_pages,bool growth) {
    if(call.tail || !vm.backs(memory))
        throw std::runtime_error("Native process-heap resource call requires its actual frame and bank owner");
    const auto esp=abi.gp[4], ebp=abi.gp[5];
    const bool release=binding.type==0x8000u;
    const bool whole_reservation=binding.call.instruction==tu15_free_reservation.call.instruction;
    const bool large_allocation=call.instruction==0x2db2c9u;
    const bool free=release || binding.type==0x4000u;
    memory.view(esp,free?16:24);
    const auto bp=word(memory,esp+4), np=word(memory,esp+(free?8:12));
    const auto expected_size=binding.size_offset ? ebp+std::uint32_t(binding.size_offset) : word(memory,ebp+16);
    if(word(memory,esp)!=expected || bp!=ebp+std::uint32_t(binding.base_offset) || np!=expected_size ||
        (!binding.size_offset && np!=abi.gp[3]))
        throw std::runtime_error("Native process-heap resource return/cell owner mismatch");
    if(free) {
        if(word(memory,esp+12)!=binding.type)
            throw std::runtime_error("Native process-heap free argument owner mismatch");
        const auto base=word(memory,bp), bytes=word(memory,np);
        if(release && !whole_reservation) {
            vm.release(base,bytes,binding.type);
            // This cleanup discards EAX and the two argument cells.
        } else {
            memory.validate_mutable_view(bp,4);
            memory.validate_mutable_view(np,4);
            if(whole_reservation && bytes)
                throw std::runtime_error("Native heap whole release requires its zero extent argument");
            const auto result=whole_reservation?vm.release_reservation(base):vm.decommit(base,bytes);
            if(!result.status) {
                put(memory,bp,result.base);
                put(memory,np,result.bytes);
            }
            abi.gp[0]=result.status;
        }
        abi.gp[4]=esp+16u;
        return true;
    }
    const SourceVirtualAllocationRequest request{word(memory,bp),word(memory,esp+8),
        word(memory,np),word(memory,esp+16),word(memory,esp+20)};
    // The large allocation requests a fresh commitment. Its optional Xbox
    // MEM_NOZERO bit permits foregoing initialization; anonymous backing is zeroed.
    const auto type=large_allocation?request.allocation_type&~0x800000u:request.allocation_type;
    if(request.zero_bits || type!=binding.type || request.protection!=4u || (large_allocation && request.base))
        throw std::runtime_error("Native process-heap resource argument owner mismatch");
    auto host_request=request;
    if(growth && (request.allocation_type==0x2000u ? request.base!=0 : request.base==0))
        throw std::runtime_error("Native heap growth received an invalid base address");
    if(round_pages) {
        // These callers consume the returned page span. The checked Cxbx
        // compatibility contract rejects a zero-size request and rounds a
        // positive span to the pages it touches.
        constexpr std::uint64_t mask=0xfff;
        constexpr std::uint32_t invalid_parameter=0xc000000du;
        const auto end=(std::uint64_t(request.base)+request.bytes+mask)&~mask;
        const auto base=request.base&~std::uint32_t(mask);
        const auto bytes=end-base;
        if(!request.bytes || end>0x100000000ull || bytes>0xffffffffu) {
            if(observe) observe({call.instruction,bp,np,request,{invalid_parameter,request.base,request.bytes}});
            abi.gp[0]=invalid_parameter;
            abi.gp[4]=esp+24u;
            return true;
        }
        host_request.base=base;
        host_request.bytes=std::uint32_t(bytes);
    }
    memory.mutable_view(bp,4); memory.mutable_view(np,4);
    SourceVirtualAllocationResult result;
    try {
        result=large_allocation?vm.reserve_and_commit(host_request.bytes):vm.allocate(host_request);
    } catch(const std::system_error &error) {
        if((!growth && !large_allocation) || error.code()!=std::errc::not_enough_memory) throw;
        constexpr std::uint32_t no_memory=0xc0000017u;
        result={no_memory,request.base,request.bytes};
        if(observe) observe({call.instruction,bp,np,request,result});
        abi.gp[0]=no_memory;
        abi.gp[4]=esp+24u;
        return true;
    }
    if(observe) observe({call.instruction,bp,np,request,result});
    if(!result.status) {put(memory,bp,result.base); put(memory,np,result.bytes);}
    abi.gp[0]=result.status; abi.gp[4]=esp+24u;
    return true;
}

bool query_heap_backing(SourceRuntimeMemory &memory, const SourcePhysicsContactRuntimeCall &call,
    SourcePhysicsContactRuntimeAbi &abi, SourcePhysicsContactImage image,
    const SourceRuntimeHostVirtualMemory &vm) {
    if(call.target!=0x800000d9u || (call.instruction!=0x2da9dfu && call.instruction!=0x2daa29u)) return false;
    if(call.tail || !vm.backs(memory))
        throw std::runtime_error("Native heap query requires its actual frame and bank owner");
    const auto esp=abi.gp[4];
    memory.view(esp,12);
    const bool initial=call.instruction==0x2da9dfu;
    const auto expected=(initial?0x2da9e1u:0x2daa2bu)+
        (image==SourcePhysicsContactImage::MapPack11?0u:0x3ab0u);
    const auto address=word(memory,esp+4), record=word(memory,esp+8);
    if(word(memory,esp)!=expected || record!=abi.gp[5]-0x48u ||
        address!=(initial?word(memory,abi.gp[5]+12):abi.gp[3]))
        throw std::runtime_error("Native heap query return or argument owner mismatch");
    const auto region=vm.query(address);
    if(!region) return false;

    // Owned reservation records describe real source pages. The constructor
    // consumes the source base, span and committed/reserved state.
    const std::array fields{region->base,region->reservation,4u,region->bytes,
        region->committed?0x1000u:0x2000u,region->committed?4u:0u,0x20000u};
    memory.mutable_view(record,fields.size()*4);
    std::array<std::byte,fields.size()*4> bytes{};
    for(std::size_t i=0;i<fields.size();++i)
        for(unsigned j=0;j<4;++j) bytes[i*4+j]=std::byte(fields[i]>>(j*8));
    memory.write(record,bytes);
    abi.gp[0]=0;
    abi.gp[4]=esp+12u;
    return true;
}
}
bool source_try_native_process_heap_memory_call(SourceRuntimeMemory &memory,
    const SourcePhysicsContactRuntimeCall &call, SourcePhysicsContactRuntimeAbi &abi,
    SourcePhysicsContactImage image, SourceRuntimeHostVirtualMemory &vm,
    const SourceProcessHeapMemoryObserver &observe) {
    if(image!=SourcePhysicsContactImage::MapPack11 && image!=SourcePhysicsContactImage::TitleUpdate15)
        throw std::runtime_error("Unverified native process-heap platform call image");
    if(query_heap_backing(memory,call,abi,image,vm)) return true;
    const auto &bindings=physics_platform_call_detail::heap_memory_bindings;
    const auto matches=[&](const auto &b) {
        return b.instruction==call.instruction && b.target==call.target;
    };
    const auto constructor=std::ranges::find_if(bindings,matches);
    const auto additional=std::ranges::find_if(additional_memory_calls,
        [&](const auto &entry) { return matches(entry.call); });
    if(constructor==bindings.end() && additional==additional_memory_calls.end()) return false;
    const bool reserve_constructor=call.instruction==0x2daa75u;
    const auto binding=constructor!=bindings.end()
        ? HeapMemoryCall{*constructor,reserve_constructor?-0x1c:-0x20,
            reserve_constructor?0x10:0x14,reserve_constructor?0x2000u:0x1000u}
        : *additional;
    const auto expected=image==SourcePhysicsContactImage::MapPack11?binding.call.return11:binding.call.return15;
    return run_heap_memory_call(memory,call,abi,vm,observe,binding,expected,
        call.instruction==0x2da355u || call.instruction==0x2db2c9u,false);
}

namespace {
std::uint32_t heap_image_site(std::uint32_t tu15_site,SourcePhysicsContactImage image) {
    return image==legacy_heap_image
        ? native_tu15_heap_growth::heap_image_address<legacy_heap_image>(tu15_site) : tu15_site;
}

bool try_heap_growth_memory_call(SourceRuntimeMemory &memory,
    const SourcePhysicsContactRuntimeCall &call,SourcePhysicsContactRuntimeAbi &abi,
    SourcePhysicsContactImage image,SourceRuntimeHostVirtualMemory &vm,
    const SourceProcessHeapMemoryObserver &observe) {
    const auto found=std::ranges::find_if(tu15_growth_memory_calls,[&](const auto &entry) {
        return heap_image_site(entry.call.instruction,image)==call.instruction && entry.call.target==call.target;
    });
    if(found==tu15_growth_memory_calls.end()) return false;
    return run_heap_memory_call(memory,call,abi,vm,observe,*found,heap_image_site(found->call.return15,image),true,true);
}

bool try_heap_free_call(SourceRuntimeMemory &memory,
    const SourcePhysicsContactRuntimeCall &call,SourcePhysicsContactRuntimeAbi &abi,
    SourcePhysicsContactImage image,SourceRuntimeHostVirtualMemory &vm) {
    for(const auto &binding:{tu15_free_pages,tu15_free_reservation}) {
        if(call.instruction==heap_image_site(binding.call.instruction,image) && call.target==binding.call.target)
            return run_heap_memory_call(memory,call,abi,vm,{},binding,heap_image_site(binding.call.return15,image),
                false,false);
    }

    constexpr std::array compare_sites{0x2dd5c3u,0x2dd632u,0x2dd70fu,0x2dd793u};
    if(call.target!=0x8000010du || std::ranges::none_of(compare_sites,[&](auto site) {
        return heap_image_site(site,image)==call.instruction;
    }))
        return false;
    const auto esp=abi.gp[4];
    memory.view(esp,16);
    const auto address=word(memory,esp+4), bytes=word(memory,esp+8), pattern=word(memory,esp+12);
    if(call.tail || !vm.backs(memory) || word(memory,esp)!=call.instruction+6 ||
        address!=abi.gp[0] || pattern!=0xfeeefeeeu || std::uint64_t(address)+(bytes&~3u)>0x100000000ull)
        throw std::runtime_error("Native heap guard comparison requires its actual call frame");
    // Xbox ordinal 269 compares complete DWORDs and returns the byte count
    // before the first mismatch. Uncompared words are never read.
    std::uint32_t matched=0;
    for(;matched<(bytes&~3u);matched+=4)
        if(word(memory,address+matched)!=pattern)break;
    abi.gp[0]=matched;
    abi.gp[4]=esp+16u;
    return true;
}

using physics_world_runtime_detail::WorldState;

void dispatch_mappack11_heap(WorldState &state,std::uint32_t target,std::uint32_t site) {
    using namespace native_tu15_heap_growth;
    switch(target) {
    case 0x2d96e3u:
        native_process_heap_ranges::acquire_segment_descriptor(state,std::identity{},dispatch_mappack11_heap);
        return;
    case 0x2d9803u:
        native_process_startup::release_segment_descriptor(state);
        return;
    case 0x2d9824u:
        native_process_heap_ranges::install_uncommitted_range(state,std::identity{},dispatch_mappack11_heap);
        return;
    case 0x2d98b7u:
        commit_range<legacy_heap_image>(state,dispatch_mappack11_heap);
        return;
    case 0x2d9a74u:
        coalesce_free_blocks<legacy_heap_image>(state,dispatch_mappack11_heap);
        return;
    case 0x2d9d19u:
        native_process_heap_segment::insert_free_blocks(state);
        return;
    case 0x2da2ebu:
        native_process_heap_segment::install_segment(state,std::identity{},dispatch_mappack11_heap);
        return;
    case 0x2da590u:
        decommit_free_pages<legacy_heap_image>(state,dispatch_mappack11_heap);
        return;
    case 0x2db5bau:
        leave_free_heap_lock<legacy_heap_image>(state,dispatch_mappack11_heap);
        return;
    case 0x326b74u:
        native_process_startup::enter_exception_frame(state,std::identity{});
        return;
    case 0x326bafu:
        native_process_startup::leave_exception_frame(state);
        return;
    default:
        state.required(site,target,false);
    }
}

bool is_mappack11_heap_caller(std::uint32_t site,std::uint32_t target) {
    if(target==0x2da409u)return site==0x2daeb1u;
    return target==0x2db3d9u && (site==0x2d795eu || site==0x2d7998u || site==0x2dbbf8u);
}

bool matches_mappack11_heap_arguments(const SourceRuntimeMemory &memory,std::uint32_t site,
    const SourcePhysicsContactRuntimeAbi &abi) {
    const auto stack=abi.gp[4];
    const auto ebp=abi.gp[5];
    const auto heap=word(memory,stack+4u);
    auto matches_arguments=[&](auto args) {
        for(unsigned i=0;i<12;i+=4)
            if(word(memory,stack+4u+i)!=word(memory,args+i))return false;
        return true;
    };
    switch(site) {
    case 0x2daeb1u:
        return heap==abi.gp[3] && word(memory,stack+8u)==word(memory,ebp-32u);
    case 0x2d795eu:
        return matches_arguments(stack+20u);
    case 0x2d7998u:
        return heap==word(memory,0x566f08u) && word(memory,stack+8u)==0 &&
            word(memory,stack+12u)==word(memory,stack+20u);
    case 0x2dbbf8u:
        return matches_arguments(ebp+8u);
    default:
        return false;
    }
}
} // namespace

bool source_try_native_tu15_heap_growth_memory_call(SourceRuntimeMemory &memory,
    const SourcePhysicsContactRuntimeCall &call,SourcePhysicsContactRuntimeAbi &abi,
    SourceRuntimeHostVirtualMemory &vm,const SourceProcessHeapMemoryObserver &observe) {
    return try_heap_growth_memory_call(memory,call,abi,SourcePhysicsContactImage::TitleUpdate15,vm,observe);
}

bool source_try_native_tu15_heap_free_call(SourceRuntimeMemory &memory,
    const SourcePhysicsContactRuntimeCall &call,SourcePhysicsContactRuntimeAbi &abi,
    SourceRuntimeHostVirtualMemory &vm) {
    return try_heap_free_call(memory,call,abi,SourcePhysicsContactImage::TitleUpdate15,vm);
}

bool source_try_native_mappack11_heap_call(SourceRuntimeMemory &memory,SourcePhysicsContactMemory &caller_bank,
    const SourcePhysicsContactRuntimeCall &call,SourcePhysicsContactRuntimeAbi &abi,
    SourcePhysicsFactoryFloatingPoint fp,const SourcePhysicsContactRuntimeServices &services,
    SourceRuntimeHostVirtualMemory &vm,PhysicsPlatformLocks &locks,const PhysicsPlatformLockServices &platform,
    const SourcePhysicsContactRecordObserver &observe,const SourceProcessHeapMemoryObserver &memory_observe) {
    if(call.instruction==0x2dadeeu && call.target==0x2dd1d0u) {
        if(&caller_bank!=&memory || !vm.backs(memory) || call.tail || word(memory,abi.gp[4])!=0x2dadf3u)
            throw std::runtime_error("MapPack11 heap bitmap call lost its native caller frame");
        if(services.instruction)services.instruction(0x2dd1d0u);
        constexpr auto zero_flag=0x40u;
        if(abi.gp[1]) {
            abi.gp[0]=std::countr_zero(abi.gp[1]);
            abi.eflags&=~zero_flag;
        } else abi.eflags|=zero_flag;
        if(services.instruction)services.instruction(0x2dd1d3u);
        (void)word(memory,abi.gp[4]);
        abi.gp[4]+=4u;
        return true;
    }
    if(!is_mappack11_heap_caller(call.instruction,call.target))return false;
    if(&caller_bank!=&memory || !vm.backs(memory) || call.tail ||
        word(memory,abi.gp[4])!=call.instruction+5u ||
        !matches_mappack11_heap_arguments(memory,call.instruction,abi))
        throw std::runtime_error("MapPack11 heap bank, return or argument frame differs");

    auto joined=services;
    joined.required_owner=[&](auto &bank,const auto &child,auto &state,const auto &store) {
        if(&bank!=&memory)throw std::runtime_error("MapPack11 heap child bank differs");
        if(try_heap_growth_memory_call(memory,child,state,legacy_heap_image,vm,memory_observe) ||
            try_heap_free_call(memory,child,state,legacy_heap_image,vm) ||
            source_try_native_process_heap_memory_call(memory,child,state,legacy_heap_image,vm,memory_observe) ||
            source_try_native_physics_lock_call(bank,child,state,legacy_heap_image,locks,platform))return;
        if(!services.required_owner)
            throw std::runtime_error("Required MapPack11 heap callback has no owner");
        services.required_owner(bank,child,state,store);
    };
    physics_world_runtime_detail::FpScope scope(fp);
    WorldState state{memory,observe,joined,legacy_heap_image};
    state.load(abi);
    try {
        if(call.target==0x2da409u)native_tu15_heap_growth::extend_heap<legacy_heap_image>(state,dispatch_mappack11_heap);
        else native_tu15_heap_growth::free_heap_block<legacy_heap_image>(state,dispatch_mappack11_heap);
    } catch(...) {
        abi=state.save();
        throw;
    }
    abi=state.save();
    return true;
}

bool source_try_native_process_shutdown_call(SourceRuntimeMemory &memory,
    const SourcePhysicsContactRuntimeCall &call, SourcePhysicsContactRuntimeAbi &abi,
    SourcePhysicsContactImage image, SourceProcessShutdownRegistry &registry,
    const SourceProcessShutdownObserver &observe) {
    if(image!=SourcePhysicsContactImage::MapPack11 && image!=SourcePhysicsContactImage::TitleUpdate15)
        throw std::runtime_error("Unverified native process shutdown call image");
    if(call.instruction!=0x2d7fa5u || call.target!=0x8000002fu)return false;
    if(call.tail || !registry.backs(memory))
        throw std::runtime_error("Native shutdown registration requires actual frame/bank ownership");
    const bool later=image==SourcePhysicsContactImage::TitleUpdate15;
    const auto esp=abi.gp[4];memory.view(esp,12);
    if(word(memory,esp)!=(later?0x2dba5bu:0x2d7fabu) ||
        word(memory,esp+4)!=(later?0x46e2e8u:0x469228u) || word(memory,esp+8)!=1u)
        throw std::runtime_error("Native shutdown registration caller/argument mismatch");
    registry.registration(word(memory,esp+4),true,observe);
    abi.gp[4]=esp+12;return true;
}
bool source_try_native_process_startup_record_call(SourceRuntimeMemory &memory,
    const SourcePhysicsContactRuntimeCall &call, SourcePhysicsContactRuntimeAbi &abi,
    SourcePhysicsContactImage image, const SourceProcessStartupRecordObserver &observe) {
    if(image!=SourcePhysicsContactImage::MapPack11 && image!=SourcePhysicsContactImage::TitleUpdate15)
        throw std::runtime_error("Unverified native startup record call image");
    const bool dpc=call.instruction==0x2dc611u && call.target==0x8000006bu;
    const bool timer=call.instruction==0x2dc61eu && call.target==0x80000071u;
    if(!dpc && !timer)return false;
    if(call.tail)throw std::runtime_error("Native startup initializer requires its actual call frame");
    const bool later=image==SourcePhysicsContactImage::TitleUpdate15;
    const auto esp=abi.gp[4];memory.view(esp,dpc?16:12);
    if(dpc) {
        if(word(memory,esp)!=(later?0x2e00c7u:0x2dc617u) ||
            word(memory,esp+4)!=(later?0x56edc0u:0x566ea0u) ||
            word(memory,esp+8)!=(later?0x2e009du:0x2dc5edu) || word(memory,esp+12)!=0)
            throw std::runtime_error("Native DPC initializer caller/argument mismatch");
        source_initialize_process_dpc(memory,word(memory,esp+4),word(memory,esp+8),word(memory,esp+12),observe);
    } else {
        if(word(memory,esp)!=(later?0x2e00d4u:0x2dc624u) ||
            word(memory,esp+4)!=(later?0x56ede0u:0x566ec0u) || word(memory,esp+8)!=0)
            throw std::runtime_error("Native timer initializer caller/argument mismatch");
        source_initialize_process_timer(memory,word(memory,esp+4),word(memory,esp+8),observe);
    }
    abi.gp[4]=esp+(dpc?16:12);return true;
}
void source_run_process_heap_with_native_platform(SourceRuntimeMemory &memory,
    std::uint32_t entry, SourcePhysicsContactRuntimeAbi &abi, SourcePhysicsContactImage image,
    SourcePhysicsFactoryFloatingPoint fp, const SourcePhysicsContactRuntimeServices &services,
    SourceRuntimeHostVirtualMemory &vm, PhysicsPlatformLocks &locks,
    const PhysicsPlatformLockServices &platform, const SourcePhysicsContactRecordObserver &observe,
    const SourceProcessHeapMemoryObserver &memory_observe, const PhysicsPlatformLockObserver &lock_observe,
    SourceProcessShutdownRegistry *shutdown, const SourceProcessShutdownObserver &shutdown_observe,
    const SourceProcessStartupRecordObserver &startup_observe, const SourceProcessHeapDataImportOwner &data_owner) {
    if(!vm.backs(memory)) throw std::runtime_error("Native process-heap runtime bank owner mismatch");
    auto joined=services;
    joined.instruction=[&](std::uint32_t p) {
        if(p==0x2dc624u) {
            const bool later=image==SourcePhysicsContactImage::TitleUpdate15;
            const SourceProcessHeapDataImport request{p,later?0x2e00d4u:p,
                later?0x41b66cu:0x417bccu,322,8};
            if(!data_owner)throw SourceProcessHeapDataUnavailable(request);
            data_owner(memory,request);
            memory.view(word(memory,request.cell),request.bytes);
        }
        if(services.instruction)services.instruction(p);
    };
    joined.required_owner=[&](auto &bank,const auto &call,auto &state,const auto &original_observer) {
        if(shutdown && source_try_native_process_shutdown_call(memory,call,state,image,*shutdown,shutdown_observe))return;
        if(source_try_native_process_startup_record_call(memory,call,state,image,startup_observe))return;
        if(source_try_native_process_heap_memory_call(memory,call,state,image,vm,memory_observe)) return;
        if(source_try_native_physics_lock_call(bank,call,state,image,locks,platform,lock_observe)) return;
        if(!services.required_owner)
            throw std::runtime_error("Required original process-heap callee unavailable after native platform join");
        services.required_owner(bank,call,state,original_observer);
    };
    source_run_process_heap_runtime(memory,entry,abi,image,fp,joined,observe);
}
} // namespace halo2
