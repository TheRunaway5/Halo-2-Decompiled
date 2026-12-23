#pragma once

#include "halo2/cache.hpp"
#include "halo2/physics_contact_record.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <sstream>
#include <utility>
#include <vector>

namespace halo2 {
struct SourceGeometryPredictionRecordTu15 {
    std::uint32_t header,base,stride;
};

// The 1303C0 queue accepts MODE sections, the active SBSP's clusters and
// instance definitions, and the selected LTMP incident-stream buckets.
// Return their actual logical addresses in strictly increasing header order.
// A projection also validates the native directory extent and receives its
// structural inputs after successful admission. The signed offset ends
// immediately before the mutable resource flags and token.
inline std::vector<SourceGeometryPredictionRecordTu15> source_geometry_prediction_catalog_tu15(
    const Cache& cache,const SourcePhysicsContactMemory& source,
    const std::function<void(std::uint32_t,std::size_t)>& binding={}) {
    using Word=std::uint32_t;
    using Record=SourceGeometryPredictionRecordTu15;
    constexpr auto limit=std::uint64_t{1}<<32;
    std::vector<Record> result;
    std::vector<std::pair<Word,std::size_t>> inputs;
    const auto word=[&](Word at,std::size_t immutable=4) {
        std::array<std::byte,4> bytes;
        source.read(at,bytes);
        if(binding)inputs.emplace_back(at,immutable);
        return Bytes(bytes).u32(0);
    };
    const auto table=word(0x4f0414u);
    // First-person continuation needs only the selected rows. A display
    // binding also depends on the complete published directory at 556D90.
    Word slots=65536u;
    if(binding) {
        const auto index=word(0x556d90u);
        if(!index || !table || std::uint64_t(index)+28u>limit || word(index+8u)!=table)
            throw FormatError("Native geometry prediction lost its published tag directory");
        slots=word(index+24u);
        if(!slots || slots>65536u || std::uint64_t(table)+std::uint64_t(slots)*16u>limit)
            throw FormatError("Native geometry prediction directory exceeds its native bounds");
    }
    const auto directory_row=[&](Word datum) {
        if((datum&65535u)>=slots)throw FormatError("Native geometry prediction lacks its published tag slot");
        const auto row=std::uint64_t(table)+(datum&65535u)*16u;
        if(row+16u>limit)throw FormatError("Native geometry prediction directory row wraps");
        return Word(row);
    };
    const auto mode=TagGroup::from_string("mode");
    for(const auto& tag:cache.select_tags({.group=mode,.require_address=true})) {
        const auto row=directory_row(tag.datum),root=word(row+8u);
        if(tag.size<0x2cu || word(row)!=mode.value || word(row+4u)!=tag.datum ||
           word(row+12u)!=tag.size || !root || std::uint64_t(root)+tag.size>limit)
            throw FormatError("Native FP geometry prediction lost its full-salt fresh Cache model owner");
        const auto count=word(root+0x24u),first=word(root+0x28u);
        if(count && (first<root || std::uint64_t(first)-root+std::uint64_t(count)*0x5cu>tag.size))
            throw FormatError("Native FP geometry prediction escaped its authored section bank");
        for(Word section=0;section<count;++section) {
            const auto base=first+section*0x5cu;
            result.push_back({base+0x38u,base,0x5cu});
        }
    }

    const auto current_bsp=word(0x4ecc18u);
    bool current_bsp_found=!current_bsp;
    for(const auto& bsp:cache.bsps()) {
        const auto* tag=cache.find_tag({bsp.datum},tag_groups::scenario_structure_bsp);
        if(!tag)throw FormatError("Native FP geometry prediction lost its Cache BSP owner");
        const auto row=directory_row(tag->datum),root=word(row+8u);
        if(root!=current_bsp)continue;
        // 1255C0 publishes only table+8. The directory extent can be zero,
        // so authenticate the root against the complete allocation at 556D94.
        const auto allocation=word(0x556d94u);
        const Bytes header(Bytes(cache.source_runtime_cache_bytes()).slice(bsp.file_offset,bsp.size));
        const auto authored_root=header.u32(4);
        if(bsp.size<16u || authored_root<bsp.memory_address ||
           std::uint64_t(authored_root)-bsp.memory_address>=bsp.size ||
           header.u32(0)!=bsp.size || (tag->address && authored_root!=tag->address))
            throw FormatError("Native FP geometry prediction lost its authored BSP allocation");
        const auto offset=authored_root-bsp.memory_address;
        const auto extent=tag->size?tag->size:bsp.size-offset;
        if(current_bsp_found || extent<0x140u || std::uint64_t(offset)+extent>bsp.size ||
           word(row)!=tag_groups::scenario_structure_bsp.value || word(row+4u)!=tag->datum ||
           (word(row+12u)!=0u && word(row+12u)!=tag->size) || !allocation ||
           std::uint64_t(allocation)+bsp.size>limit || std::uint64_t(allocation)+offset!=root ||
           word(allocation)!=bsp.size || word(allocation+4u)!=root ||
           word(allocation+12u)!=tag_groups::scenario_structure_bsp.value)
            throw FormatError("Native FP geometry prediction lost its full-salt current BSP allocation");
        current_bsp_found=true;
        for(const auto& [field,stride]:{std::pair{0x9cu,0xb0u},std::pair{0x138u,0xc8u}}) {
            const auto count=word(root+field),first=word(root+field+4u);
            if(count && (first<root || std::uint64_t(first)-root+std::uint64_t(count)*stride>extent))
                throw FormatError("Native FP geometry prediction escaped its authored BSP section bank");
            for(Word section=0;section<count;++section) {
                const auto base=first+section*stride;
                result.push_back({base+0x28u,base,stride});
            }
        }

        // 1716F0/171750 nominate bucket+C. Follow the selected scenario
        // mapping to authenticate that separate full-salt lightmap owner.
        const auto* scenario=cache.find_tag(cache.scenario_tag(),tag_groups::scenario);
        if(!scenario || !scenario->address || scenario->size<0x218u)
            throw FormatError("Native FP lightmap prediction lacks its Cache scenario mapping");
        const Bytes scnr(cache.read_tag_bytes(scenario->address,scenario->size));
        const auto selected=std::size_t(&bsp-cache.bsps().data());
        if(scnr.u32(0x210u)!=cache.bsps().size())
            throw FormatError("Native FP lightmap prediction lost its exact scenario BSP count");
        const auto mapping_at=std::uint64_t(scnr.u32(0x214u))+selected*0x44u;
        if(mapping_at+0x44u>limit)throw FormatError("Native geometry prediction scenario mapping wraps");
        const Bytes mapping(cache.read_tag_bytes(Word(mapping_at),0x44u));
        // MCC keeps zero delivery fields in the scenario mapping and
        // normalizes the allocation in MccRuntimeCacheDelivery.
        if(mapping.u32(0x14u)!=bsp.datum || (!cache.is_mcc() &&
           (mapping.u32(0)!=bsp.file_offset || mapping.u32(4)!=bsp.size || mapping.u32(8)!=bsp.memory_address))) {
            std::ostringstream message;
            message<<"Native FP lightmap prediction lost its exact scenario BSP allocation mcc="<<cache.is_mcc()
                <<std::hex<<" mapping=["<<mapping.u32(0)<<","<<mapping.u32(4)<<","<<mapping.u32(8)
                <<","<<mapping.u32(0x14u)<<"] allocation=["<<bsp.file_offset<<","<<bsp.size
                <<","<<bsp.memory_address<<","<<bsp.datum<<"]";
            throw FormatError(message.str());
        }
        const auto lightmap=word(0x4ecc14u),authored_lightmap=header.u32(8),lightmap_datum=mapping.u32(0x1cu);
        if(lightmap_datum==0xffffffffu) {
            if(lightmap)throw FormatError("Native FP lightmap prediction has a foreign published ltmp root");
            continue;
        }
        const auto* lightmap_tag=cache.find_tag({lightmap_datum},tag_groups::scenario_structure_lightmap);
        if(!lightmap_tag || authored_lightmap<bsp.memory_address ||
           std::uint64_t(authored_lightmap)-bsp.memory_address>=bsp.size ||
           (lightmap_tag->address && lightmap_tag->address!=authored_lightmap))
            throw FormatError("Native FP lightmap prediction lost its authored ltmp allocation");
        const auto lightmap_offset=authored_lightmap-bsp.memory_address;
        const auto lightmap_extent=lightmap_tag->size?lightmap_tag->size:bsp.size-lightmap_offset;
        const auto lightmap_row=directory_row(lightmap_datum);
        if(lightmap_extent<0x88u || std::uint64_t(lightmap_offset)+lightmap_extent>bsp.size ||
           std::uint64_t(allocation)+lightmap_offset!=lightmap || word(allocation+8u)!=lightmap ||
           word(lightmap_row)!=tag_groups::scenario_structure_lightmap.value || word(lightmap_row+4u)!=lightmap_datum ||
           word(lightmap_row+8u)!=lightmap || (word(lightmap_row+12u)!=0u && word(lightmap_row+12u)!=lightmap_tag->size))
            throw FormatError("Native FP lightmap prediction lost its full-salt selected ltmp publication");
        const auto group_count=word(lightmap+0x80u),groups=word(lightmap+0x84u);
        const auto authored_count=header.u32(lightmap_offset+0x80u),authored_groups=header.u32(lightmap_offset+0x84u);
        if(group_count!=authored_count || (group_count && (authored_groups<bsp.memory_address ||
           std::uint64_t(authored_groups)-bsp.memory_address+std::uint64_t(group_count)*0x68u>bsp.size ||
           std::uint64_t(allocation)+authored_groups-bsp.memory_address!=groups)))
            throw FormatError("Native FP lightmap groups differ from their independent Cache count/offset");
        if(group_count && (groups<lightmap || std::uint64_t(groups)-lightmap+std::uint64_t(group_count)*0x68u>lightmap_extent))
            throw FormatError("Native FP lightmap groups escaped their actual ltmp owner");
        // Both native consumers use group zero only with a matching
        // geometry checksum and a present authored bitmap.
        if(!group_count || word(groups+0x1cu)==0xffffffffu || word(groups+4u)!=word(root+8u))continue;
        const auto authored_group=authored_groups-bsp.memory_address;
        if(word(groups+0x1cu)!=header.u32(authored_group+0x1cu) ||
           word(groups+4u)!=header.u32(authored_group+4u) || word(root+8u)!=header.u32(offset+8u))
            throw FormatError("Native FP lightmap prediction changed its authored bitmap/checksum binding");
        const auto count=word(groups+0x40u),buckets=word(groups+0x44u);
        const auto authored_buckets=header.u32(authored_group+0x44u);
        if(count!=header.u32(authored_group+0x40u) || (count &&
           (authored_buckets<bsp.memory_address ||
            std::uint64_t(authored_buckets)-bsp.memory_address+std::uint64_t(count)*0x38u>bsp.size ||
            std::uint64_t(allocation)+authored_buckets-bsp.memory_address!=buckets)))
            throw FormatError("Native FP lightmap buckets differ from their independent Cache count/offset");
        if(count && (buckets<lightmap || std::uint64_t(buckets)-lightmap+std::uint64_t(count)*0x38u>lightmap_extent))
            throw FormatError("Native FP lightmap bucket requests escaped their authored record bank");
        for(Word bucket=0;bucket<count;++bucket) {
            const auto base=buckets+bucket*0x38u,actual=base+0xcu;
            const auto authored=authored_buckets-bsp.memory_address+bucket*0x38u+0xcu;
            for(Word at:{0u,4u,8u,0xcu,0x10u,0x18u})
                if(word(actual+at)!=header.u32(authored+at))
                    throw FormatError("Native FP lightmap prediction changed immutable resource metadata");
            const auto pointer=header.u32(authored+0x14u);
            if((pointer && (pointer<bsp.memory_address ||
                std::uint64_t(pointer)-bsp.memory_address>=bsp.size ||
                std::uint64_t(allocation)+pointer-bsp.memory_address!=word(actual+0x14u))) ||
               (!pointer && word(actual+0x14u)) ||
               (word(actual+0x1cu,2)&65535u)!=header.u16(authored+0x1cu))
                throw FormatError("Native FP lightmap prediction changed its resource pointer/static fields");
            result.push_back({actual,base,0x38u});
        }
    }
    if(!current_bsp_found)throw FormatError("Native FP geometry prediction lacks its selected Cache BSP publication");
    std::ranges::sort(result,{},&Record::header);
    if(std::ranges::adjacent_find(result,{},&Record::header)!=result.end())
        throw FormatError("Native FP geometry prediction has aliased authored section owners");
    if(binding) {
        for(const auto& record:result)inputs.emplace_back(record.header+0x1cu,2u);
        std::ranges::sort(inputs);
        const auto end=std::unique(inputs.begin(),inputs.end());
        for(auto i=inputs.begin();i!=end;++i)binding(i->first,i->second);
    }
    return result;
}
} // namespace halo2
