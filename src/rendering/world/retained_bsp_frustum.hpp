#pragma once
#include "halo2/detail/native_tu15_arithmetic_environment.hpp"
#include "halo2/source_bsp_ranges.hpp"
#include <cstring>

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
namespace halo2::detail {
// One immutable, resident BSP section owns these entries. Switching BSPs
// destroys the section, including its tree, mapping and all cached masks.
// This is only for the mode-zero 44E80 accelerated BSP path. Linear model
// entries can test a previously written bit and must still run in order.
class RetainedBspFrustum {
    using Planes=std::array<ShaderVector,6>;
    struct Entry {
        std::vector<Planes> planes;
        std::vector<std::uint32_t> mask;
        NativeTu15PhysicsFrameFp before,after;
        std::optional<Transform> transform;
        std::array<std::int16_t,6> counts{};
        unsigned groups{},instance{},flag{};
    };
    const SourceBspRangeGeometry& geometry_;
    std::array<Entry,4> entries_;
    unsigned next_{};
public:
    explicit RetainedBspFrustum(const SourceBspRangeGeometry& geometry):geometry_(geometry){}

    // Return true only on reuse. A miss computes and publishes the ordinary
    // result before returning false. Malformed inputs keep the same failure.
    bool run(SourceCullDrawUnit& unit,SourceBspRangeArena& arena,std::uint32_t base,
             const SourcePortalVisibilitySet& visibility,unsigned entry,
             const std::optional<Transform>& transform,NativeTu15PhysicsFrameFp& fp) {
        const auto evaluate=[&](SourceCullDrawUnit& target,SourceBspRangeArena& destination) {
            NativeTu15ArithmeticEnvironment environment(fp);
            source_bsp_frustum_cull_entry(target,{&geometry_,true,transform},destination,
                {0,0,0,0,base},visibility,entry);
            return false;
        };
        const auto address=unit.words[5];
        const auto offset=(address-base)/4u;
        const auto words=(geometry_.subparts.size()+31u)/32u;
        if(unit.words[1]!=0xffffffffu || bool(unit.words[7])!=transform.has_value() ||
           !base || address<base || (address-base)%4u || !words || offset>=arena.words.size() ||
           words>arena.words.size()-offset || entry>=visibility.clusters.size() ||
           visibility.groups.size()>6)return evaluate(unit,arena);
        const auto& cluster=visibility.clusters[entry];
        std::array<const Planes*,16> planes;
        unsigned used{};
        for(unsigned group=0;group<visibility.groups.size();++group) {
            const int first=cluster.first_indices[group],count=cluster.counts[group];
            if(count<=0)continue;
            if(first<0 || std::size_t(first+count)>visibility.frustums.size() ||
                used+count>planes.size())return evaluate(unit,arena);
            for(int i=0;i<count;++i)planes[used++]=&visibility.frustums[first+i].planes;
        }
        if(!used)return evaluate(unit,arena);
        const auto instance=unit.words[0]&0x1000u;
        const auto matches=[&](const Entry& e) {
            if(e.planes.size()!=used || e.instance!=instance || e.counts!=cluster.counts ||
               e.groups!=visibility.groups.size() || e.before.control_word!=fp.control_word ||
               e.before.status!=fp.status || e.before.mxcsr!=fp.mxcsr ||
               bool(e.transform)!=bool(transform) ||
               (transform && std::memcmp(&*e.transform,&*transform,sizeof(Transform))))return false;
            for(unsigned i=0;i<used;++i)
                if(std::memcmp(&e.planes[i],planes[i],sizeof(Planes)))return false;
            return true;
        };
        // 458D0/45A80 only OR flags and subpart bits. Compute the contribution
        // on zeroes and OR it into the *current* destination. In particular,
        // a saturated 1332B0 arena may alias a previous entry's mask.
        const auto apply=[&](const Entry& e) {
            fp=e.after;
            unit.words[0]|=e.flag;
            for(std::size_t i=0;i<words;++i)arena.words[offset+i]|=e.mask[i];
        };
        for(const auto& e:entries_)if(matches(e)){apply(e);return true;}
        auto target=unit;target.words[0]&=~1u;
        SourceBspRangeArena destination{};
        const auto before=fp;
        evaluate(target,destination);
        auto& e=entries_[next_++%entries_.size()];
        e.planes.clear();
        e.mask.assign(destination.words.begin()+offset,destination.words.begin()+offset+words);
        e.planes.resize(used);
        for(unsigned i=0;i<used;++i)e.planes[i]=*planes[i];
        e.flag=target.words[0]&1u;e.instance=instance;e.counts=cluster.counts;
        e.groups=unsigned(visibility.groups.size());e.before=before;e.after=fp;e.transform=transform;
        apply(e);
        return false;
    }
};
}
#endif
