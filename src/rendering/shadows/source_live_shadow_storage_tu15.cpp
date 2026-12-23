#include "halo2/source_live_shadow_storage_tu15.hpp"
#include "halo2/physics_live_world_tu15.hpp"
#include "halo2/source_runtime_memory.hpp"
#include "halo2/detail/source_runtime_render_fields.hpp"
#include "../world/native_tu15_command_publication.hpp"
#include "../renderer/source_transparent_storage_tu15.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <limits>
#include <stdexcept>

namespace halo2 {
namespace {
std::uint32_t word(std::span<const std::byte,4> bytes) {
    std::uint32_t value{};
    for(unsigned n=0;n<4;++n)value|=std::to_integer<std::uint32_t>(bytes[n])<<(8*n);
    return value;
}
std::uint32_t word(const SourceRuntimeMemory& memory,std::uint32_t address) {
    return word(memory.view(address,4).first<4>());
}
std::array<std::uint32_t,3> bindings(const SourceRuntimeMemory& memory) {
    return transparent_storage_tu15::bindings([&](auto at){return word(memory,at);});
}
using transparent_storage_tu15::storage_sizes;
constexpr std::array<char,32> hash_name{"transparent planes"};
bool hash_definition_matches(std::span<const std::byte> hash,std::uint32_t allocator) {
    return allocator && word(hash.subspan<0x20,4>())==0x1000u &&
        word(hash.subspan<0x24,4>())==0x800u && word(hash.subspan<0x28,4>())==0x10u &&
        word(hash.subspan<0x2c,4>())==0x1e8a0u && word(hash.subspan<0x30,4>())==0x1e8d0u &&
        word(hash.subspan<0x34,4>())==allocator;
}
SourceLiveShadowStorageTu15 inspect(const SourceRuntimeMemory& memory) {
    SourceLiveShadowStorageTu15 result;
    result.bsp=word(memory,0x4ecc18u);
    if(!result.bsp)throw std::invalid_argument("TU1.5 shadow storage has no activated source BSP");
    const auto bsp=memory.view(result.bsp,0x160);
    result.bsp_native=NativeRuntimeAddress{reinterpret_cast<std::uintptr_t>(bsp.data())};
    result.plane_count=word(bsp.subspan<0x158,4>());
    result.plane_rows=word(bsp.subspan<0x15c,4>());
    if(std::bit_cast<std::int32_t>(result.plane_count)<0)
        throw std::invalid_argument("TU1.5 shadow BSP plane count is invalid");
    if(result.plane_count) {
        const auto bytes=std::uint64_t(result.plane_count)*0x14u;
        if(!result.plane_rows || bytes>std::numeric_limits<std::uint32_t>::max() ||
           std::uint64_t(result.plane_rows)+bytes>0x100000000ull)
            throw std::invalid_argument("TU1.5 shadow BSP plane span wraps its source bank");
        result.plane_rows_native=memory.native_address(result.plane_rows,std::size_t(bytes));
    }
    const auto storage=bindings(memory);
    result.plane_storage=storage[0];result.index_storage=storage[1];result.hash=storage[2];
    transparent_storage_tu15::validate(memory,storage);
    result.allocator=word(memory,0x474cb8u);
    // Reborrow after all three permission checks. The single committed
    // extent proves the owner and native identity of both subranges.
    const auto hash=memory.view(result.hash,storage_sizes[2]);
    if(!hash_definition_matches(hash,result.allocator))
        throw std::invalid_argument("TU1.5 shadow plane hash definition or allocator differs");
    if(!std::ranges::equal(hash.first<32>(),std::as_bytes(std::span(hash_name))))
        throw std::invalid_argument("TU1.5 shadow plane hash name differs");
    result.plane_storage_native=memory.native_address(result.plane_storage,storage_sizes[0]);
    result.index_storage_native=memory.native_address(result.index_storage,storage_sizes[1]);
    result.hash_native=NativeRuntimeAddress{reinterpret_cast<std::uintptr_t>(hash.data())};
    result.buckets_native=result.hash_native+0x3cu;
    result.nodes_native=result.hash_native+0x403cu;
    static_assert(0x3cu+0x4000u+0xe000u==storage_sizes[2]);
    for(const auto address:std::array{result.bsp_native,result.plane_storage_native,
            result.index_storage_native,result.hash_native,result.buckets_native,result.nodes_native})
        if(address.value<=0xffffffffu)
            throw std::invalid_argument("TU1.5 shadow storage lacks native64 backing");
    if(result.plane_count && result.plane_rows_native.value<=0xffffffffu)
        throw std::invalid_argument("TU1.5 shadow BSP planes lack native64 backing");
    return result;
}
}
bool detail::CommandPublication::planes_current(const SourceLiveShadowStorageTu15& retained) const {
    if(!lease_)return false;
    // The preceding command's lease excludes active registry guards below
    // limit. Reject private backing guards too. Each allocation must still
    // resolve to its complete, committed span from the first inspection.
    const auto pages=closed_walk_?SourceRuntimeRenderFields::private_page_count(*memory_):0u;
    if(planes_) {
        const auto& fields=*planes_;
        if(fields.private_pages==pages && fields.owner==retained) {
            // Reload every mutable source field. A prior bank or packet may
            // alias the globals, BSP or hash header even during this lease.
            const auto scalar=[](const std::byte* p){return word(std::span<const std::byte,4>(p,4));};
            if(scalar(fields.globals[0])!=retained.bsp || scalar(fields.globals[1])!=retained.allocator ||
               scalar(fields.globals[2])!=retained.plane_storage || scalar(fields.globals[3])!=retained.index_storage ||
               scalar(fields.globals[4])!=retained.hash || scalar(fields.bsp+0x158u)!=retained.plane_count ||
               scalar(fields.bsp+0x15cu)!=retained.plane_rows ||
               !hash_definition_matches(std::span<const std::byte>(fields.hash,0x38u),retained.allocator) ||
               !std::ranges::equal(std::span<const std::byte,32>(fields.hash,32),std::as_bytes(std::span(hash_name))))
                return false;
            if(auto* stats=command_field_counts())++stats->planes;
            return true;
        }
        planes_.reset();
    }
    PlaneFields fields;
    unsigned next{};
    const auto matches=[&](std::uint32_t at,std::uint32_t value) {
        const auto view=memory_->try_read_view(at,4);
        if(closed_walk_ && view)fields.globals[next++]=view->data();
        return view && word(view->first<4>())==value;
    };
    using transparent_storage_tu15::cells;
    if(!matches(0x4ecc18u,retained.bsp) || !matches(0x474cb8u,retained.allocator) ||
       !matches(cells[0],retained.plane_storage) || !matches(cells[1],retained.index_storage) ||
       !matches(cells[2],retained.hash))
        return false;
    const auto same=[](const auto& view,NativeRuntimeAddress address) {
        return view && reinterpret_cast<std::uintptr_t>(view->data())==address.value;
    };
    const auto bsp=memory_->try_read_view(retained.bsp,0x160);
    if(!same(bsp,retained.bsp_native) || word(bsp->subspan<0x158,4>())!=retained.plane_count ||
       word(bsp->subspan<0x15c,4>())!=retained.plane_rows)return false;
    if(retained.plane_count && !same(memory_->try_read_view(retained.plane_rows,
           std::size_t(retained.plane_count)*0x14u),retained.plane_rows_native))return false;
    const std::array storage{retained.plane_storage,retained.index_storage,retained.hash};
    const std::array backing{retained.plane_storage_native,retained.index_storage_native,retained.hash_native};
    for(unsigned n=0;n<storage.size();++n) {
        if(std::uint64_t(storage[n])+storage_sizes[n]>limit)return false;
        const auto view=memory_->try_write_extent(storage[n],storage_sizes[n]);
        if(!same(view,backing[n]))return false;
        // A packet or command may alias a header. Check its live contents
        // each time. 45CD0 still walks the actual buckets and plane rows.
        if(closed_walk_ && n==2)fields.hash=view->data();
        if(n==2 && (!hash_definition_matches(*view,retained.allocator) ||
            !std::ranges::equal(view->first<32>(),std::as_bytes(std::span(hash_name)))))return false;
    }
    if(closed_walk_) {
        fields.bsp=bsp->data();
        fields.owner=retained;
        fields.private_pages=pages;
        planes_=fields;
    }
    return true;
}
SourceLiveShadowStorageTu15 source_live_shadow_storage_activate_tu15(PhysicsLiveWorldTu15& world) {
    auto& memory=world.memory();
    const auto storage=bindings(memory);
    const bool cold=std::ranges::all_of(storage,[](auto address){return !address;});
    if(!cold && std::ranges::any_of(storage,[](auto address){return !address;}))
        throw std::invalid_argument("TU1.5 shadow storage is only partially constructed");
    if(!word(memory,0x4ecc18u))
        throw std::invalid_argument("TU1.5 shadow storage activation requires its actual source BSP");
    if(cold && !(world.call_actual(0x1e0f0u)&255u))
        throw std::runtime_error("TU1.5 shadow storage constructor failed");
    const auto retained=inspect(memory);
    //1E0F0's140C80 constructor already executes140CF0. Existing storage
    //takes the actual BSP-deactivation reset before the new BSP insertion.
    if(!cold)world.call_actual(0x22690u);
    world.call_actual(0x1e1a0u);
    const auto activated=inspect(memory);
    if(activated!=retained)
        throw std::runtime_error("TU1.5 shadow activation changed its retained source or native ownership");
    return activated;
}
void source_live_shadow_storage_validate_tu15(PhysicsLiveWorldTu15& world,
    const SourceLiveShadowStorageTu15& retained) {
    source_live_shadow_storage_validate_tu15(world.memory(),retained);
}
void source_live_shadow_storage_validate_tu15(const SourceRuntimeMemory& memory,
    const SourceLiveShadowStorageTu15& retained) {
    if(inspect(memory)!=retained)
        throw std::invalid_argument("TU1.5 shadow storage no longer belongs to its retained BSP activation");
}
SourceLiveShadowStorageTu15 source_live_shadow_storage_frame_tu15(PhysicsLiveWorldTu15& world) {
    return inspect(world.memory());
}
SourceLiveShadowStorageTu15 source_live_shadow_storage_rebind_tu15(PhysicsLiveWorldTu15& world,
    const SourceLiveShadowStorageTu15& retained) {
    const auto rebound=inspect(world.memory());
    if(rebound.bsp!=retained.bsp || rebound.plane_rows!=retained.plane_rows ||
       rebound.plane_count!=retained.plane_count || rebound.plane_storage!=retained.plane_storage ||
       rebound.index_storage!=retained.index_storage || rebound.hash!=retained.hash ||
       rebound.allocator!=retained.allocator)
        throw std::invalid_argument("TU1.5 shadow storage rebind changed its retained source activation");
    return rebound;
}
}
