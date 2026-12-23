#include "halo2/native_tu15_geometry_visibility_value.hpp"
#include "halo2/native_tu15_visibility_association_value.hpp"
#include "halo2/native_tu15_id_search_kernel.hpp"
#include "halo2/source_object_admission_memory.hpp"
#include "halo2/source_object_spatial_pool.hpp"
#include "halo2/detail/render_visibility_stats.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
#include <type_traits>

namespace halo2 {
const SourceBspAdmissionRecord *SourceObjectAdmission::object(std::uint32_t id) const {
    return native_id_search_detail::record(objects,id);
}
namespace {
using Bounds=detail::RetainedObjectBounds;
inline auto object_type(const SourceObjectAdmissionObject& o){return o.type;}
inline auto object_type(const Bounds& o){return std::to_integer<std::int8_t>(o.body[0xaa]);}
inline auto object_flags(const SourceObjectAdmissionObject& o){return o.flags;}
inline auto object_flags(const Bounds& o){return Bytes({o.body,0xabu}).u32(4);}
inline const auto& object_sphere(const SourceObjectAdmissionObject& o,bool light) {
    if(light && !o.lighting_sphere)
        throw FormatError("source object light admission lacks its retained lighting sphere");
    return light?*o.lighting_sphere:o.rendering_sphere;
}
inline ObjectLightSpatialSphere object_sphere(const Bounds& o,bool light) {
    const auto *p=o.body+(light?0x50u:0x30u);
    if constexpr(std::endian::native==std::endian::little) {
        ObjectLightSpatialSphere sphere;
        static_assert(sizeof(sphere)==16 && std::is_trivially_copyable_v<ObjectLightSpatialSphere>);
        std::memcpy(&sphere,p,sizeof(sphere));
        return sphere;
    }
    const Bytes b({p,16});
    return {{b.f32(0),b.f32(4),b.f32(8)},b.f32(12)};
}
// The memory adapter verifies a 2048-slot object header. Standalone callers
// can supply any 16-bit slot, so retain their full registry domain.
template<std::size_t Slots=65536,class Lists,class Object>
SourceObjectAdmission admit(const SourcePortalVisibilitySet &visible,
    const Lists &collidable,const Lists &noncollidable,
    std::span<const Object> objects,const SourceObjectAdmissionInput &in,
    std::span<const std::array<std::uint32_t,4>> prior) {
    if(collidable.size()!=noncollidable.size() || collidable.size()>512 ||
        visible.clusters.size()>128 || visible.groups.size()>6 || visible.frustums.size()>512 ||
        in.containing_fog.size()!=collidable.size() || in.capacity<1 || in.capacity>32768 ||
        prior.size()>512 || (in.flags&~0x6d1u) || in.mode>1 || in.sky_cluster<-1 ||
        (in.sky_cluster>=0 && std::size_t(in.sky_cluster)>=collidable.size()))
        throw FormatError("unsupported source object admission context");
    SourceObjectAdmission out;out.associations.assign(prior.begin(),prior.end());
    using Stats=detail::RenderVisibilityStats;
    Stats::Walk walk(in.context_2a78?Stats::Light:Stats::Main);
    auto *ledger=walk.ledger;
    if(ledger) {
        ledger->word(std::uint32_t(visible.clusters.size()));
        if constexpr(std::is_same_v<Object,Bounds>)ledger->bound+=objects.size();
    }
    const auto empty_table=[] {
        if constexpr(Slots==2048) {
            std::array<int,Slots> table;table.fill(-1);return table;
        } else return std::vector<int>(Slots,-1);
    };
    auto registry=empty_table(),admitted=empty_table();
    for(std::size_t i=0;i<objects.size();++i) {
        const auto &object=objects[i];const auto slot=object.full_handle&0xffff;
        if(object.full_handle==0xffffffffu || slot>=Slots || registry[slot]!=-1)
            throw FormatError("source object admission registry has ambiguous full handles");
        registry[slot]=int(i);
    }
    const auto spheres=visible.sphere_bank();
    const auto associate=[&](std::uint16_t association,std::size_t ordinal) {
        if(ordinal>=128)throw FormatError("source sky bypass requires negative association-bank write");
        out.associations.at(association)[ordinal/32]|=1u<<(ordinal%32);
    };
    const auto submit=[&](std::uint32_t id,std::size_t ordinal,bool fog,bool skip) {
        const auto slot=id&0xffff;const auto index=slot<Slots?registry[slot]:-1;
        if(index==-1 || objects[index].full_handle!=id)
            throw FormatError("source cluster list refers to absent object generation");
        if(ledger && Stats::Trace::current)
            Stats::Trace::current->visit(id,skip?in.sky_cluster:visible.clusters[ordinal].source_cluster);
        if(admitted[slot]!=-1) {
            if(ledger)ledger->merge(id);
            auto &record=out.objects[admitted[slot]];
            if(!(record.flags&0x800) && record.association!=0xffff)associate(record.association,ordinal);
            if(fog)record.flags|=0x400;
            if(skip)record.flags|=0x200;
            return;
        }
        const auto &object=objects[index];
        const auto &sphere=object_sphere(object,in.context_2a78!=0);
        const auto result=native_geometry_visibility_detail::geometry(spheres,ordinal,sphere.center,sphere.radius,in.mode,skip,in.context_2a78!=0,in.sphere_center,in.sphere_radius);
        if(ledger)ledger->outcome(id,result.visible || (in.flags&0x80));
        if(!result.visible && !(in.flags&0x80))return;
        //132E60 only reaches the small-sphere shortcut after successful
        // frustum admission (or the explicit sky skip), before plane flags.
        bool negative=true,positive=true;
        if(in.flags&0x200) {
            const auto &p=in.clipping_plane;
            const float distance=(p[2]*sphere.center.z+p[1]*sphere.center.y)+
                sphere.center.x*p[0]-p[3];
            if(sphere.radius<std::abs(distance)){negative=distance<0.f;positive=distance>0.f;}
        }
        const bool main_owner=!result.visible || !in.auxiliary || !(in.flags&1) ||
            in.auxiliary->object(id)!=nullptr;
        const auto bits=object_flags(object);
        const bool secondary=main_owner && (!in.context_2a78 || !(bits&0x10000u));
        const auto flags=std::uint16_t((main_owner?0x1000:0)|(secondary?0x2000:0)|
            (negative?0x8000:0)|(positive?0x4000:0)|
            (result.contained?0x800:0)|(fog?0x400:0)|(skip?0x200:0));
        std::uint16_t association=0xffff;
        if(!result.contained && (bits&0x80000000u)) {
            if(ordinal>=128)throw FormatError("source sky bypass requires negative association-bank write");
            association=native_visibility_association_detail::reserve_mask(out.associations,out.association_capacity_reached,ordinal);
        }
        //163C80 reserves the last queue slot. Allocation happens first and
        // survives failure; BEC70 stamps only a successful append.
        if(out.objects.size()<in.capacity-1) {
            admitted[slot]=int(out.objects.size());out.objects.push_back({id,flags,association,0});
        }
    };
    const auto visit=[&](std::int16_t cluster,std::size_t ordinal,bool fog,bool skip) {
        for(const auto &record:collidable.cluster(cluster)) {
            const auto slot=record.object&0xffff;
            const auto index=slot<Slots?registry[slot]:-1;
            if(index==-1 || objects[index].full_handle!=record.object)
                throw FormatError("source collidable list refers to absent object generation");
            //132220 filters the regular collidable traversal only; its sky
            // traversal and all noncollidable owners bypass flag400.
            if(!skip && (in.flags&0x400) && object_type(objects[index])!=7)continue;
            submit(record.object,ordinal,fog,skip);
        }
        for(const auto &record:noncollidable.cluster(cluster))submit(record.object,ordinal,fog,skip);
    };
    if(!(in.flags&0x40)) {
        for(std::size_t ordinal=0;ordinal<visible.clusters.size();++ordinal) {
            const auto cluster=visible.clusters[ordinal].source_cluster;
            if(cluster<0 || std::size_t(cluster)>=collidable.size())
                throw FormatError("source constructed cluster outside object registration bank");
            visit(cluster,ordinal,in.containing_fog[cluster]!=0,false);
        }
        if(in.context_2a78==0 && in.sky_cluster!=-1 && !visible.clusters.empty())visit(in.sky_cluster,std::size_t(-1),false,true);
    }
    if(ledger) {
        ledger->queued+=out.objects.size();
        ledger->word(std::uint32_t(out.objects.size()));
        for(const auto& row:out.objects) {
            Stats::Frame::note(row.id,Stats::submitted);
            ledger->word(row.id);ledger->word(row.flags);ledger->word(row.association);
        }
        for(const auto& mask:out.associations)for(auto word:mask)ledger->word(word);
    }
    return out;
}
struct PoolView {
    const SourceObjectSpatialPool &pool;
    std::size_t size() const {return pool.heads.size();}
    std::vector<ObjectLightSpatialRecord> cluster(std::int16_t id) const {
        return pool.cluster(id);
    }
};
struct RetainedPoolView {
    struct Owner {std::uint32_t object;};
    using Scratch=std::array<Owner,SourceObjectSpatialDatumPool::capacity>;
    detail::RetainedObjectClusterLists lists;
    Scratch& scratch;
    std::size_t size() const {return lists.heads.size()/4;}
    std::span<const Owner> cluster(std::int16_t id) const {
        if(id<0 || std::size_t(id)>=size())throw FormatError("source spatial cluster exceeds bank");
        auto token=Bytes(lists.heads).u32(std::size_t(id)*4);
        const Bytes rows(lists.entries);
        // As in SourceObjectSpatialPool::cluster, finish the chain before
        // admitting the first owner. A malformed tail must fail first.
        std::size_t count=0;
        while(token!=0xffffffffu) {
            const auto index=token&0xffffu;
            if(index>=scratch.size() || count>=scratch.size())
                throw FormatError("source spatial cluster link exceeds pool");
            scratch[count++].object=rows.u32(index*32u+4u);
            token=rows.u32(index*32u+8u);
        }
        return std::span(scratch).first(count);
    }
};
}
SourceObjectAdmission detail::admit_retained_object_lists(const SourcePortalVisibilitySet &visible,
    RetainedObjectClusterLists collidable,RetainedObjectClusterLists noncollidable,
    std::span<const RetainedObjectBounds> objects,const SourceObjectAdmissionInput &in,
    std::span<const std::array<std::uint32_t,4>> prior) {
    // The walks are sequential. Only their populated prefix is consumed,
    // and no span or source pointer is retained in the completed admission.
    RetainedPoolView::Scratch scratch;
    return admit<2048>(visible,RetainedPoolView{collidable,scratch},
        RetainedPoolView{noncollidable,scratch},objects,in,prior);
}
SourceObjectAdmission source_object_admission(const SourcePortalVisibilitySet &visible,
    const ObjectLightSpatialLists &collidable,const ObjectLightSpatialLists &noncollidable,
    std::span<const SourceObjectAdmissionObject> objects,const SourceObjectAdmissionInput &in,
    std::span<const std::array<std::uint32_t,4>> prior) {
    return admit(visible,collidable,noncollidable,objects,in,prior);
}
SourceObjectAdmission source_object_admission(const SourcePortalVisibilitySet &visible,
    const SourceObjectSpatialPool &collidable,const SourceObjectSpatialPool &noncollidable,
    std::span<const SourceObjectAdmissionObject> objects,const SourceObjectAdmissionInput &in,
    std::span<const std::array<std::uint32_t,4>> prior) {
    return admit(visible,PoolView{collidable},PoolView{noncollidable},objects,in,prior);
}
}
