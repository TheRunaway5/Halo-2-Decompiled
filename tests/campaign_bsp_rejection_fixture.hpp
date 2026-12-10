#pragma once

#include "halo2/cache.hpp"
#include "halo2/source_runtime_cache_tags.hpp"

namespace campaign_bsp_test {

struct DeliveryRejection {
    halo2::SourceRuntimeMemory &memory;
    std::uint32_t address;
    bool injected{};
};
inline thread_local DeliveryRejection *active_rejection{};

} // namespace campaign_bsp_test

#if defined(HALO2_TEST_CAMPAIGN_BSP_DELIVERY_WRAP)
#define HALO2_BSP_DELIVERY_SYMBOL "_ZN5halo237source_deliver_runtime_cache_bsp_tu15ERNS_19SourceRuntimeMemoryERKNS_26SourceRuntimeCacheBspImageENS_29SourceRuntimeNativeCacheRangeERKSt8functionIFbvEE"
extern "C" bool real_bsp_delivery(halo2::SourceRuntimeMemory &,const halo2::SourceRuntimeCacheBspImage &,
    halo2::SourceRuntimeNativeCacheRange,const halo2::SourceRuntimePreparedCacheBspRead &)
    asm("__real_" HALO2_BSP_DELIVERY_SYMBOL);
extern "C" bool wrap_bsp_delivery(halo2::SourceRuntimeMemory &,const halo2::SourceRuntimeCacheBspImage &,
    halo2::SourceRuntimeNativeCacheRange,const halo2::SourceRuntimePreparedCacheBspRead &)
    asm("__wrap_" HALO2_BSP_DELIVERY_SYMBOL);
extern "C" bool wrap_bsp_delivery(halo2::SourceRuntimeMemory &memory,const halo2::SourceRuntimeCacheBspImage &image,
    halo2::SourceRuntimeNativeCacheRange range,const halo2::SourceRuntimePreparedCacheBspRead &read) {
    const auto delivered=real_bsp_delivery(memory,image,range,read);
    auto *rejection=campaign_bsp_test::active_rejection;
    if(!delivered || !rejection || &rejection->memory!=&memory || image.index!=1u || rejection->injected)
        return delivered;
    // Change only the private delivered bytes. The native I/O and the stock
    // 12567E header check retain their ordinary observers and guards.
    if(image.region.address!=rejection->address ||
        halo2::Bytes(memory.view(rejection->address+12u,4)).u32(0)!=0x73627370u)
        throw halo2::FormatError("Matched BSP delivery did not publish its authored header");
    memory.write(rejection->address+12u,std::array<std::byte,4>{});
    rejection->injected=true;
    return true;
}
#undef HALO2_BSP_DELIVERY_SYMBOL
#endif
