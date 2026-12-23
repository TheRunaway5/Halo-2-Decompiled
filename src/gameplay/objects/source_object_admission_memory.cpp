#include "halo2/source_object_admission_memory.hpp"
#include "halo2/source_object_spatial_pool.hpp"
#include "halo2/detail/render_visibility_stats.hpp"
#include <bit>
#include <cstring>

namespace halo2 {
SourceObjectClusterMemberships source_object_cluster_memberships(
    const SourceObjectAdmissionMemory& memory,std::size_t clusters) {
    if(!memory.read || clusters>512)throw FormatError("Source cluster census lacks its actual BSP/banks");
    if(!clusters)return {};
    const auto read=[&](std::uint32_t address,std::size_t size){return Bytes(memory.read(address,size));};
    const auto header=[&](std::uint32_t address,unsigned stride) {
        const auto h=read(address,76);
        if(h.u32(0x20)!=2048 || h.u32(0x24)!=stride || !h.u32(0x44) || !h.u32(0x48))
            throw FormatError("Source cluster census data-array shape differs");
        return h;
    };
    const auto objects=header(memory.objects,12);
    const auto records=read(objects.u32(0x44),2048*12),occupied=read(objects.u32(0x48),256);
    const auto pool=[&](std::uint32_t heads,std::uint32_t entries) {
        const auto h=header(entries,32);
        return std::pair{read(heads,clusters*4),read(h.u32(0x44),2048*32)};
    };
    const std::array pools{pool(memory.collidable_heads,memory.collidable_entries),
        pool(memory.noncollidable_heads,memory.noncollidable_entries)};
    SourceObjectClusterMemberships result;
    for(unsigned cluster=0;cluster<clusters;++cluster)for(const auto& [heads,entries]:pools) {
        auto token=heads.u32(cluster*4);unsigned links{};
        while(token!=0xffffffffu) {
            const auto index=token&65535u;
            if(index>=2048 || ++links>2048)throw FormatError("Source cluster census link exceeds pool");
            const auto owner=entries.u32(index*32+4),slot=owner&65535u;
            if(owner==0xffffffffu || slot>=2048 || !(occupied.u32((slot/32)*4)&(1u<<(slot%32))) ||
               ((std::uint32_t(records.u16(slot*12))<<16)|slot)!=owner)
                throw FormatError("Source cluster census contains a stale object generation");
            auto& membership=result[owner];
            if(membership.empty() || membership.back()!=cluster)membership.push_back(std::int16_t(cluster));
            token=entries.u32(index*32+8);
        }
    }
    return result;
}
SourceObjectAdmission source_object_admission_memory(const SourcePortalVisibilitySet& visibility,
    const SourceObjectAdmissionMemory& memory,const SourceObjectAdmissionInput& in,
    std::span<const std::array<std::uint32_t,4>> prior) {
    if(!memory.read || in.containing_fog.size()>512)
        throw FormatError("source object admission requires current memory and fog banks");
    // Record both complete partitions once after presentation placement.
    // The camera's visible list alone cannot distinguish a moving object
    // from a moving camera. Use the body spans the normal reader validates.
    auto* trace=detail::RenderVisibilityStats::Trace::current;
    if(trace && (in.context_2a78 || !trace->begin_memberships()))trace=nullptr;
    if(trace) {
        for(const auto& [owner,clusters]:source_object_cluster_memberships(memory,in.containing_fog.size()))
            for(auto cluster:clusters)trace->member(owner,cluster);
    }
    const auto read=[&](std::uint32_t address,std::size_t size){return Bytes(memory.read(address,size));};
    const auto header=[&](std::uint32_t address,unsigned stride) {
        const auto h=read(address,76);
        if(h.u32(0x20)!=2048 || h.u32(0x24)!=stride || !h.u32(0x44) || !h.u32(0x48))
            throw FormatError("source object admission data-array shape differs");
        return h;
    };
    const auto load_objects=[&] {
        const auto h=header(memory.objects,12),raw=read(h.u32(0x44),2048*12),occupied=read(h.u32(0x48),256);
        std::vector<SourceObjectAdmissionObject> objects;
        for(unsigned n=0;n<2048;++n)if(occupied.u32((n/32)*4)&(1u<<(n%32))) {
            const auto address=raw.u32(n*12+8);
            if(raw.u16(n*12+6)<0xacu || !address)
                throw FormatError("source object admission has incomplete live object body");
            const auto b=read(address,0xacu);
            if(trace)trace->location((std::uint32_t(raw.u16(n*12))<<16)|n,b.u32(0x14u),b.u16(0x2cu),
                                     {b.u32(0x64u),b.u32(0x68u),b.u32(0x6cu)});
            const auto sphere=[&](unsigned p){return ObjectLightSpatialSphere{
                {b.f32(p),b.f32(p+4),b.f32(p+8)},b.f32(p+12)};};
            objects.push_back({(std::uint32_t(raw.u16(n*12))<<16)|n,b.u32(4),std::int8_t(std::to_integer<unsigned>(b.slice(0xaa,1)[0])),
                sphere(0x30),sphere(0x50)});
        }
        return objects;
    };
    if(memory.retained_immutable_views) {
        const auto borrow=[&](std::uint32_t heads,std::uint32_t entries) {
            const auto h=header(entries,32);
            const auto head_bytes=in.containing_fog.size()*4;
            // Preserve the original read order and check both complete banks,
            // including unvisited rows, before asking for the next owner.
            const auto raw=read(h.u32(0x44),2048*32),links=read(heads,head_bytes);
            return detail::RetainedObjectClusterLists{links.slice(0,head_bytes),raw.slice(0,2048*32)};
        };
        const auto collidable=borrow(memory.collidable_heads,memory.collidable_entries);
        const auto noncollidable=borrow(memory.noncollidable_heads,memory.noncollidable_entries);
        // Prove each occupied body in the same fault order as the copying
        // route. Only cluster members will actually fetch sphere fields.
        const auto h=header(memory.objects,12),raw=read(h.u32(0x44),2048*12),occupied=read(h.u32(0x48),256);
        std::vector<detail::RetainedObjectBounds> objects;
        objects.reserve(256);
        for(unsigned i=0;i<64;++i) {
            auto bits=occupied.u32(i*4);
            while(bits) {
                const auto slot=32u*i+std::countr_zero(bits);
                const auto address=raw.u32(slot*12+8);
                if(raw.u16(slot*12+6)<0xacu || !address)
                    throw FormatError("source object admission has incomplete live object body");
                const auto body=read(address,0xacu);
                if(trace)trace->location((std::uint32_t(raw.u16(slot*12))<<16)|slot,body.u32(0x14u),body.u16(0x2cu),
                                         {body.u32(0x64u),body.u32(0x68u),body.u32(0x6cu)});
                objects.push_back({(std::uint32_t(raw.u16(slot*12))<<16)|slot,body.slice(0,0xabu).data()});
                bits&=bits-1u;
            }
        }
        return detail::admit_retained_object_lists(visibility,collidable,noncollidable,objects,in,prior);
    }
    SourceObjectSpatialPool collidable(in.containing_fog.size()),noncollidable(in.containing_fog.size(),false);
    const auto load=[&](SourceObjectSpatialPool& out,std::uint32_t heads,std::uint32_t entries) {
        const auto h=header(entries,32);
        const auto raw=read(h.u32(0x44),2048*32),links=read(heads,out.heads.size()*4);
        if constexpr(std::endian::native==std::endian::little) {
            static_assert(sizeof(out.entries.records)==2048u*32u);
            const auto head_bytes=out.heads.size()*sizeof(std::uint32_t);
            const auto row_bytes=sizeof(out.entries.records);
            if(links.size()>=head_bytes && raw.size()>=row_bytes) {
                if(head_bytes)std::memcpy(out.heads.data(),links.slice(0,head_bytes).data(),head_bytes);
                std::memcpy(out.entries.records.data(),raw.slice(0,row_bytes).data(),row_bytes);
                return;
            }
        }
        for(unsigned n=0;n<out.heads.size();++n)out.heads[n]=links.u32(n*4);
        for(unsigned n=0;n<2048;++n)for(unsigned k=0;k<8;++k)out.entries.records[n][k]=raw.u32(n*32+k*4);
    };
    load(collidable,memory.collidable_heads,memory.collidable_entries);
    load(noncollidable,memory.noncollidable_heads,memory.noncollidable_entries);
    const auto objects=load_objects();
    return source_object_admission(visibility,collidable,noncollidable,objects,in,prior);
}
}
