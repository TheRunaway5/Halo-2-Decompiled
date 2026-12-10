#include "halo2/native_tu15_object_deletion.hpp"
#include "halo2/native_tu15_activation_services.hpp"
#include "halo2/native_tu15_replication_lookup_fields.hpp"
#include <bit>
#include <stdexcept>
namespace halo2 {
namespace {
class Memory {
    SourcePhysicsContactMemory& memory_;const SourcePhysicsContactRecordObserver& observe_;
public:
    Memory(SourcePhysicsContactMemory&m,const SourcePhysicsContactRecordObserver&o):memory_(m),observe_(o){}
    std::uint32_t word(std::uint32_t p,unsigned width=4)const{
        std::array<std::byte,4>b{};memory_.read(p,std::span(b).first(width));std::uint32_t n{};
        for(unsigned k=0;k<width;++k)n|=std::to_integer<unsigned>(b[k])<<(8u*k);return n;
    }
    void word(std::uint32_t site,std::uint32_t p,std::uint32_t n,unsigned width=4){
        std::array<std::byte,4>b{};for(unsigned k=0;k<width;++k)b[k]=std::byte(n>>(8u*k));SourcePhysicsContactRecordStore e{site,p,{},{}};
        if(observe_){e.before.resize(width);memory_.read(p,e.before);e.written.assign(b.begin(),b.begin()+width);}
        memory_.write(p,std::span(b).first(width));if(observe_)observe_(e);
    }
};
std::int32_t signed32(std::uint32_t n){return std::bit_cast<std::int32_t>(n);}
[[noreturn]] void missing(NativeTu15ObjectDeletionStats*s,const char*owner){if(s)++s->unbound_services;throw std::runtime_error(owner);}
void spatial(Memory&m,std::uint32_t datum,NativeTu15ObjectDeletionScratch scratch,
    NativeTu15PhysicsFrameFp&fp,const NativeTu15ObjectDeletionServices&s,NativeTu15ObjectDeletionStats*stats){
    if(stats)++stats->spatial_queries;const auto pool=m.word(0x4ecbd0u),rows=m.word(pool+0x44u),header=rows+(datum&0xffffu)*12u;
    const auto flags=m.word(header+2u,1),object=m.word(header+8u);
    if((flags&0x40u)&&(m.word(object+4u)&0x200u)){
        if(!s.spatial_packet)missing(stats,"Native object deletion requires actualBA910 spatial packet owner");
        if(stats)++stats->spatial_packets;s.spatial_packet(datum,scratch.spatial_packet,fp);
        const auto actor=m.word(object+0x60u);
        if(!s.remove_spatial)missing(stats,"Native object deletion requires actual1D30A0 spatial removal owner");
        if(stats)++stats->spatial_removals;s.remove_spatial(actor,datum,scratch.spatial_packet,fp);
    }
}
void set_dependent_flag(SourcePhysicsContactMemory&memory,Memory&m,std::uint32_t datum,
    NativeTu15PhysicsFrameFp&fp,const NativeTu15ObjectDeletionServices&s,
    const SourcePhysicsContactRecordObserver&observe,NativeTu15ObjectDeletionStats*stats){
    auto pool=m.word(0x4ecbd0u);auto rows=m.word(pool+0x44u);const auto offset=(datum&0xffffu)*12u;
    const auto type=m.word(rows+offset+3u,1),object=m.word(rows+offset+8u),mask=1u<<(type&31u);
    if((mask&0x1883u)&&(m.word(object+0xc0u,1)&0x40u)){
        const auto component=m.word(object+0xb4u);
        if(component!=0xffffffffu){
            const auto components=m.word(0x52be5cu),component_rows=m.word(components+0x44u);
            if(!s.release_physics_component)missing(stats,"Native object deletion requires actual1D9F10 component owner");
            s.release_physics_component(component_rows+(component&0xffffu)*160u,fp);
            pool=m.word(0x4ecbd0u);
        }
    }
    m.word(0xbbc38u,object+0xc1u,m.word(object+0xc1u,1)&0xfeu,1);
    native_tu15_wake_object_ancestors(memory,datum,observe);
    if(mask&0x3cu){
        rows=m.word(pool+0x44u);const auto current=m.word(rows+offset+8u),actor=m.word(current+0xd4u);
        if(actor!=0xffffffffu){if(!s.actor_flags)missing(stats,"Native object deletion requires actualB7E50 actor flags owner");s.actor_flags(actor,0x400u,fp);}
    }
}
void release_player(Memory&m,std::uint32_t datum,NativeTu15PhysicsFrameFp&fp,
    const NativeTu15ObjectDeletionServices&s,NativeTu15ObjectDeletionStats*stats){
    const auto pool=m.word(0x4ecbd0u),rows=m.word(pool+0x44u),object=m.word(rows+(datum&0xffffu)*12u+8u);
    if(m.word(object+0x3dcu,1)==3u){
        const auto packet=object+0x3ecu;m.word(0xe7189u,packet+0xdu,0,1);m.word(0xe718cu,packet+0xcu,0,1);
        if(!s.release_player_state)missing(stats,"Native object deletion requires actual1F5620 player state owner");s.release_player_state(datum,packet,fp);
        if(!s.release_player_control)missing(stats,"Native object deletion requires actualE3E20 player control owner");s.release_player_control(datum,fp);
    }
}
void dependents(SourcePhysicsContactMemory&memory,Memory&m,std::uint32_t datum,
    NativeTu15PhysicsFrameFp&fp,const NativeTu15ObjectDeletionServices&s,
    const SourcePhysicsContactRecordObserver&observe,NativeTu15ObjectDeletionStats*stats){
    if(stats)++stats->dependent_calls;const auto pool=m.word(0x4ecbd0u),rows=m.word(pool+0x44u),object=m.word(rows+(datum&0xffffu)*12u+8u);
    const auto definition=m.word(object),tags=m.word(0x4f0414u),tag=m.word(tags+(definition&0xffffu)*16u+8u);
    if(!(m.word(tag+2u,1)&0x40u))return;
    const auto state=m.word(0x51daf0u);auto count=m.word(state+0x1d80u);
    if(signed32(count)<=0)return;
    std::uint32_t index{},entry=state+0x1d00u;
    for(;;){
        if(m.word(entry)==datum)break;
        count=m.word(state+0x1d80u);++index;entry+=4u;if(signed32(index)>=signed32(count))return;
    }
    m.word(0x10e51eu,object+0xc0u,m.word(object+0xc0u,1)&0xf7u,1);
    count=m.word(state+0x1d80u);const auto last=m.word(state+count*4u+0x1cfcu);
    m.word(0x10e532u,state+index*4u+0x1d00u,last);m.word(0x10e539u,state+0x1d80u,m.word(state+0x1d80u)-1u);
    auto previous=0xffffffffu;
    for(;;){
        auto next=previous+1u;if(signed32(next)<0)return;const auto extent=m.word(pool+0x38u);if(signed32(next)>=signed32(extent))return;
        const auto occupancy=m.word(pool+0x48u);
        for(;;){
            const auto shift=std::uint32_t(signed32(next)>>5u);
            if(m.word(occupancy+shift*4u)&(1u<<(next&31u)))break;
            ++next;if(signed32(next)>=signed32(extent))return;
        }
        if(next==0xffffffffu)return;
        const auto stride=m.word(pool+0x24u),current_rows=m.word(pool+0x44u),header=current_rows+next*stride;
        const auto salt=std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(m.word(header,2))));
        const auto other=(std::uint32_t(salt)<<16u)|next;previous=next;
        const auto live_pool=m.word(0x4ecbd0u),live_rows=m.word(live_pool+0x44u),other_object=m.word(live_rows+(other&0xffffu)*12u+8u);
        const auto flags=m.word(header+2u,1);if(!(flags&1u)||(flags&0x10u))continue;
        const auto body_flags=m.word(other_object+0xc0u,2);if(!(body_flags&6u))continue;
        if(m.word(other_object+0xb8u)!=datum)continue;
        const auto type=m.word(header+3u,1),mask=1u<<(type&31u);
        if(mask&0x1cu){set_dependent_flag(memory,m,other,fp,s,observe,stats);native_tu15_wake_object_ancestors(memory,other,observe);}
        else if(mask&1u){release_player(m,other,fp,s,stats);set_dependent_flag(memory,m,other,fp,s,observe,stats);native_tu15_wake_object_ancestors(memory,other,observe);}
    }
}
std::uint32_t entity_status(std::uint32_t records,std::uint32_t entity) {
    return records+(entity&0x3ffu)*8u+0x44u;
}

std::int16_t signed_word(Memory& m,std::uint32_t address) {
    return std::bit_cast<std::int16_t>(std::uint16_t(m.word(address,2)));
}

void clear_session_variant_entity(Memory& m,std::uint32_t entry,std::uint32_t offset,
    std::uint32_t site) {
    const auto session=m.word(0x4f63b8u);
    const auto variant=m.word(0x56dfa0u+m.word(session+0xc14u)*4u);
    const auto slot=session+offset;
    const auto entity=variant?m.word(slot):0xffffffffu;
    if(m.word(entry)==entity)m.word(site,slot,0xffffffffu);
}

// A4EF0 checks the sixteen session slots and verifies the first match again.
void clear_session_variant_entity_slot(Memory& m,std::uint32_t entry) {
    const auto session=m.word(0x4f63b8u);
    const auto variant=m.word(0x56dfa0u+m.word(session+0xc14u)*4u);
    const auto entity=m.word(entry);
    for(std::uint32_t slot=0;slot<16u;++slot) {
        const auto address=session+0x2cu+slot*4u;
        if((variant?m.word(address):0xffffffffu)!=entity)continue;
        if((variant?m.word(address):0xffffffffu)==entity)m.word(0xa4f90u,address,0xffffffffu);
        break;
    }
}

void retire_active_entity_type(Memory& m,std::uint32_t receiver,std::uint32_t entry,
    NativeTu15ObjectDeletionStats* stats) {
    const auto type=std::uint32_t(signed_word(m,entry+4u));
    const auto types=m.word(receiver+0x10u);
    const auto definition=m.word(types+type*4u+4u);
    const auto vtable=m.word(definition);
    switch(m.word(vtable+0x60u)) {
    case 0xaeb20u: clear_session_variant_entity(m,entry,0x24u,0xaeb4du); break;
    case 0xa4ef0u: clear_session_variant_entity_slot(m,entry); break;
    case 0xa5a90u: clear_session_variant_entity(m,entry,0x28u,0xa5abdu); break;
    case 0xa7190u: m.word(0xa7194u,entry+8u,0xffffffffu); break;
    case 0xafd40u:
        if(m.word(entry+8u)!=0xffffffffu)
            missing(stats,"Native object deletion requires actualAFD40 nested object lifecycle");
        break;
    default:
        missing(stats,"Native object deletion requires actual8EB10 entity type retirement callback");
    }
    m.word(0x8eb39u,entry+6u,0,1);
    m.word(0x8eb3du,entry+0xcu,0);
    m.word(0x8eb44u,entry+0x10u,0);
}

// 69FF0 binds the entity world at state+2098 as the receiver in [records].
// Its vtable (45CA28) selects 8EB10 for the first callback.
void begin_entity_retirement(Memory& m,std::uint32_t records,std::uint32_t entity,
    NativeTu15ObjectDeletionStats* stats) {
    const auto receiver=m.word(records);
    const auto vtable=m.word(receiver);
    if(m.word(vtable+0x28u)!=0x8eb10u)
        missing(stats,"Native object deletion requires actual 8D310/8D380 entity world vtable slot +28");
    const auto entry=receiver+(entity&0x3ffu)*0x24u+0x14u;
    if(m.word(entry+6u,1))retire_active_entity_type(m,receiver,entry,stats);
}

// 337AA0 walks the hash bucket using the pool's chosen intrusive link.
std::uint32_t find_replication_descriptor(Memory& m,std::uint32_t pool,std::uint32_t key,
    std::uint32_t size_class) {
    const bool alternate_link=m.word(pool+0x10u,1)!=0;
    const auto shift=m.word(pool+0xcu);
    const auto mask=m.word(pool+8u);
    const auto table=m.word(pool+0x30u);
    const auto bucket=((key*native_replication_lookup_fields::hash_multiplier)>>(shift&31u))&mask;
    const auto link_offset=native_replication_lookup_fields::descriptor_link_offset(alternate_link);
    const auto link=native_replication_lookup_fields::find_descriptor_link(m.word(table+bucket*8u+4u),
        [&](auto cursor){return m.word(cursor-link_offset+0x20u)==key;},
        [&](auto cursor){return m.word(cursor-link_offset+0x38u)==size_class;},
        [&](auto cursor){return m.word(cursor+4u);});
    return link?link-link_offset:0;
}

// 338420 derives the size class's hash key from the allocation address.
std::uint32_t find_replication_block(Memory& m,std::uint32_t pool,std::uint32_t data,
    std::uint32_t search_state) {
    const auto alignment=m.word(search_state+0x24u);
    const auto size_class=m.word(search_state+0xcu);
    return find_replication_descriptor(m,pool,data&~(alignment-1u),size_class);
}

void require_unlocked_replication_policy(Memory& m,std::uint32_t policy,
    NativeTu15ObjectDeletionStats* stats) {
    if(m.word(policy+0x20u,1))
        missing(stats,"Native object deletion requires actual2DC124 replication allocator thread ownership");
}

void require_unlocked_replication_pool(Memory& m,std::uint32_t pool,
    NativeTu15ObjectDeletionStats* stats) {
    require_unlocked_replication_policy(m,m.word(pool+0x3cu),stats);
}

struct ReplicationBlockLookup {
    std::uint32_t descriptor;
    bool cached;
};

ReplicationBlockLookup lookup_replication_block(Memory& m,std::uint32_t pool,std::uint32_t data,
    std::uint32_t search_state,std::uint32_t increment_site) {
    const auto key=data&~m.word(pool+0x1cu);
    const auto count=m.word(pool+0x20u);
    const auto threshold=m.word(pool+0x2cu);
    if(signed32(count)<signed32(threshold)) {
        m.word(increment_site,pool+0x20u,count+1u);
    } else {
        const auto shift=m.word(pool+0x28u);
        const auto mask=m.word(pool+0x24u);
        const auto table=m.word(pool+0x34u);
        const auto entry=table+(((key*native_replication_lookup_fields::hash_multiplier)>>(shift&31u))&mask)*8u;
        if(m.word(entry)==key)return {m.word(entry+4u),true};
    }
    return {find_replication_block(m,pool,data,search_state),false};
}

// 337950 completes cache hits and absent-block searches with the allocator's
// unlocked policy. The other arms retain their actual first child.
template<class WriteSize>
bool query_replication_block_size(Memory& m,std::uint32_t pool,std::uint32_t data,
    std::uint32_t descriptor_result,std::uint32_t search_state,WriteSize write_size,
    NativeTu15ObjectDeletionStats* stats) {
    require_unlocked_replication_pool(m,pool,stats);
    const auto [descriptor,cached]=lookup_replication_block(m,pool,data,search_state,0x3379d3u);
    if(descriptor) {
        if(!cached||descriptor_result)
            missing(stats,"Native object deletion requires actual3393A0 replication block validation");
        // 339240 reports direct blocks from the descriptor and pooled
        // blocks from their original size class.
        const auto bytes=native_replication_lookup_fields::descriptor_size(descriptor,
            [&](auto,auto address){return m.word(address);},[](auto kind){return kind==0xffffffffu;});
        write_size(bytes);
    }

    require_unlocked_replication_pool(m,pool,stats);
    return descriptor!=0;
}

struct ReplicationSlot {
    std::uint32_t bitmap,allocated_bit,alignment_bit;
    std::int32_t word_index;
    bool aligned;
};

// 338F60 unlinks an element from its doubly linked list.
void unlink_replication_node(Memory& m,std::uint32_t node,std::uint32_t list) {
    const auto previous=m.word(node+4u);
    if(previous)m.word(0x338f6eu,previous,m.word(node));
    else m.word(0x338f75u,list,m.word(node));
    const auto next=m.word(node);
    if(next) {
        m.word(0x338f80u,next+4u,m.word(node+4u));
        m.word(0x338f83u,node+4u,0);
        m.word(0x338f8au,node,0);
    } else {
        m.word(0x338f96u,list+4u,m.word(node+4u));
        m.word(0x338f99u,node+4u,0);
        m.word(0x338fa0u,node,0);
    }
}

// 338FB0 appends an element to its destination list.
void append_replication_node(Memory& m,std::uint32_t node,std::uint32_t list) {
    const auto tail=m.word(list+4u);
    m.word(0x338fb9u,node+4u,tail);
    if(tail) {
        m.word(0x338fcbu,m.word(list+4u),node);
        m.word(0x338fcdu,list+4u,node);
        m.word(0x338fd0u,node,0);
    } else {
        m.word(0x338fbeu,list,node);
        m.word(0x338fc0u,list+4u,node);
        m.word(0x338fc3u,node,tail);
    }
}

// 339B20 moves a formerly full descriptor onto the size class's free list.
void insert_replication_free_page(Memory& m,std::uint32_t size_class,std::uint32_t descriptor,
    NativeTu15ObjectDeletionStats* stats) {
    m.word(0x339b24u,size_class+0x28u,m.word(size_class+0x28u)+1u);
    if(m.word(size_class+0x30u))
        missing(stats,"Native object deletion requires actual339B2F ordered replication list insertion");
    append_replication_node(m,descriptor,size_class+0x2cu);
    const auto tail=m.word(size_class+0x30u);
    const auto class_span=m.word(size_class+0x24u);
    m.word(0x339b7eu,size_class+0x34u,class_span+m.word(tail+0x20u)-1u);
}

void reclaim_replication_pool_page(Memory&,std::uint32_t owner,std::uint32_t descriptor,
    NativeTu15ObjectDeletionStats*);

// 339D10 retains a configured number of completely empty descriptors.
void trim_replication_class(Memory& m,std::uint32_t size_class,std::uint32_t limit,
    NativeTu15ObjectDeletionStats* stats) {
    auto count=m.word(size_class+0x28u);
    if(signed32(count)<=signed32(limit))return;
    auto descriptor=m.word(size_class+0x2cu);
    while(descriptor) {
        const auto live=signed_word(m,descriptor+0x2cu);
        const auto next=m.word(descriptor);
        if(live<=0) {
            const auto owner=m.word(size_class+8u);
            --count;
            reclaim_replication_pool_page(m,owner,descriptor,stats);
        }
        if(signed32(count)<=signed32(limit))return;
        descriptor=next;
    }
}

// 3393A0's immediate-release arm uses the class's actual index callback.
ReplicationSlot locate_replication_slot(Memory& m,std::uint32_t descriptor,std::uint32_t data,
    NativeTu15ObjectDeletionStats* stats) {
    const auto size_class=m.word(descriptor+0x34u);
    (void)m.word(size_class+0x5eu,2);
    const auto base=m.word(descriptor+0x20u);
    const auto index_context=size_class+m.word(size_class+0x4cu);
    const auto index_owner=m.word(size_class+0x48u);
    if(index_owner!=0x3399c0u&&index_owner!=0x3399a0u)
        missing(stats,"Native object deletion requires actual3393A0 replication class index callback");

    const auto displacement=signed32(data-base);
    std::int32_t index;
    bool aligned;
    if(index_owner==0x3399a0u) {
        const auto shift=m.word(index_context+0x38u)&31u;
        index=displacement>>shift;
        aligned=(std::uint32_t(index)<<shift)==std::uint32_t(displacement);
    } else {
        const auto divisor=signed32(m.word(index_context+0x1cu));
        const auto division=native_replication_lookup_fields::divide_class_displacement(displacement,divisor);
        if(!division)
            missing(stats,"Native object deletion requires actual3399C0 replication class division");
        index=division->quotient;
        aligned=division->remainder==0;
    }
    const auto word_index=index/16;
    const auto shift=std::uint32_t((word_index*16-index)*2+30)&31u;
    (void)m.word(descriptor+0x34u);
    return {descriptor+0x3cu+std::uint32_t(word_index)*4u,2u<<shift,1u<<shift,word_index,aligned};
}

// 339260 returns a slot to the size class before it considers reclaiming
// the page. The last-slot page lifecycle belongs to 3353A0 or 339D10.
bool release_replication_slot(Memory& m,std::uint32_t descriptor,const ReplicationSlot& slot,
    NativeTu15ObjectDeletionStats* stats) {
    if(!(m.word(slot.bitmap)&slot.allocated_bit)||!slot.aligned)return false;
    m.word(0x339287u,slot.bitmap,m.word(slot.bitmap)&~(slot.allocated_bit|slot.alignment_bit));
    if(signed_word(m,descriptor+0x30u)>slot.word_index)
        m.word(0x339297u,descriptor+0x30u,std::uint32_t(slot.word_index),2);
    if(signed_word(m,descriptor+0x2eu)<=0)
        insert_replication_free_page(m,m.word(descriptor+0x34u),descriptor,stats);
    m.word(0x3392abu,descriptor+0x2cu,m.word(descriptor+0x2cu,2)-1u,2);
    const auto live=signed_word(m,descriptor+0x2cu);
    m.word(0x3392b3u,descriptor+0x2eu,m.word(descriptor+0x2eu,2)+1u,2);
    if(live>0)return true;

    const auto size_class=m.word(descriptor+0x34u);
    if(m.word(size_class+0xcu)==0xffffffffu) {
        trim_replication_class(m,size_class,m.word(m.word(size_class+4u)+4u),stats);
    } else {
        reclaim_replication_pool_page(m,m.word(size_class+8u),descriptor,stats);
    }
    return true;
}

// 3370D0 removes a descriptor from a pool and clears matching cache entries.
void remove_replication_descriptor(Memory& m,std::uint32_t pool,std::uint32_t descriptor,
    NativeTu15ObjectDeletionStats* stats) {
    const auto base=m.word(descriptor+0x20u);
    require_unlocked_replication_pool(m,pool,stats);
    const auto shift=m.word(pool+0xcu);
    const auto alternate=m.word(pool+0x10u,1);
    const auto mask=m.word(pool+8u);
    const auto table=m.word(pool+0x30u);
    const auto bucket=((base*native_replication_lookup_fields::hash_multiplier)>>(shift&31u))&mask;
    unlink_replication_node(m,descriptor+native_replication_lookup_fields::descriptor_link_offset(alternate!=0),
                            table+bucket*8u);

    const auto lookups=m.word(pool+0x20u);
    if(signed32(lookups)>=signed32(m.word(pool+0x2cu))) {
        const auto size_class=m.word(descriptor+0x34u);
        auto step=m.word(size_class+0x1cu);
        const auto alignment_mask=m.word(pool+0x1cu);
        if(signed32(step)<=signed32(alignment_mask))step=alignment_mask+1u;
        auto span=m.word(size_class+0x24u);
        for(std::uint32_t offset=0;signed32(offset)<signed32(span);offset+=step) {
            const auto key=(base+offset)&~m.word(pool+0x1cu);
            const auto cache_shift=m.word(pool+0x28u);
            const auto cache_mask=m.word(pool+0x24u);
            const auto cache=m.word(pool+0x34u);
            const auto entry=cache+(((key*native_replication_lookup_fields::hash_multiplier)>>(cache_shift&31u))&cache_mask)*8u;
            if(m.word(entry)==key) {
                m.word(0x3371a5u,entry,0xffffffffu);
                m.word(0x3371abu,entry+4u,0xffffffffu);
            }
            span=m.word(size_class+0x24u);
        }
    }
    const auto count=m.word(pool+0x78u);
    const auto policy=m.word(pool+0x3cu);
    m.word(0x3371c2u,pool+0x78u,count-1u);
    require_unlocked_replication_policy(m,policy,stats);
}

// 338B80 finds the backing block through the original class and pool.
bool release_replication_class_block(Memory& m,std::uint32_t size_class,std::uint32_t data,
    NativeTu15ObjectDeletionStats* stats) {
    require_unlocked_replication_policy(m,m.word(size_class+0x68u),stats);
    require_unlocked_replication_pool(m,m.word(size_class+0x10u),stats);
    const auto alignment=m.word(size_class+0x24u);
    const auto backing_class=m.word(size_class+0xcu);
    const auto pool=m.word(size_class+0x10u);
    const auto descriptor=find_replication_descriptor(m,pool,data&~(alignment-1u),backing_class);
    ReplicationSlot slot{};
    if(descriptor) {
        (void)m.word(size_class+0x10u);
        slot=locate_replication_slot(m,descriptor,data,stats);
    }
    require_unlocked_replication_pool(m,m.word(size_class+0x10u),stats);
    if(!descriptor)missing(stats,"Native object deletion requires actual334F40 missing replication backing block handler");
    const bool released=release_replication_slot(m,descriptor,slot,stats);
    require_unlocked_replication_policy(m,m.word(size_class+0x68u),stats);
    return released;
}

// 1AB610 returns a direct arena span through the provider's own bitmap.
void release_replication_provider_pages(Memory& m,std::uint32_t provider,std::uint32_t data,
    std::uint32_t bytes,NativeTu15ObjectDeletionStats* stats) {
    if(m.word(m.word(provider))!=0x1ab610u)
        missing(stats,"Native object deletion requires actual3354C8 arena page-release callback");
    const auto offset=data-m.word(provider+4u);
    constexpr auto page_bytes=std::int32_t(native_replication_lookup_fields::arena_page_bytes);
    const auto first=signed32(offset)/page_bytes;
    const auto end=signed32(offset+bytes+std::uint32_t(page_bytes-1))/page_bytes;
    for(auto page=first;page<end;++page) {
        const auto word=provider+0x10u+std::uint32_t(page>>5)*4u;
        const auto bit=1u<<(std::uint32_t(page)&31u);
        m.word(0x1ab66eu,word,m.word(word)&~bit);
    }
    const auto counter=m.word(provider+0xffcu);
    m.word(0x1ab681u,counter,m.word(counter)+std::uint32_t(first-end));
}

// 3353A0 recycles the empty descriptor before releasing its backing data.
void reclaim_replication_pool_page(Memory& m,std::uint32_t owner,std::uint32_t descriptor,
    NativeTu15ObjectDeletionStats* stats) {
    const auto size_class=m.word(descriptor+0x34u);
    const auto index=std::uint32_t(signed_word(m,size_class+0x56u));
    const auto span=m.word(descriptor+0x24u);
    const auto base=m.word(descriptor+0x20u);
    const auto policy=m.word(owner+0x38u);
    const auto directory=m.word(owner+0x28u)+(index<<native_replication_lookup_fields::descriptor_directory_shift);
    require_unlocked_replication_policy(m,policy,stats);

    const auto count=m.word(size_class+0x28u)-1u;
    m.word(0x339ad3u,size_class+0x28u,count);
    if(signed32(count)<0)missing(stats,"Native object deletion requires actual334F40 replication free-list count handler");
    unlink_replication_node(m,descriptor,size_class+0x2cu);
    if(const auto tail=m.word(size_class+0x30u)) {
        const auto last=m.word(tail+0x20u);
        m.word(0x339af6u,size_class+0x34u,last+m.word(size_class+0x24u)-1u);
    } else {
        m.word(0x339afdu,size_class+0x34u,0xffffffffu);
    }

    if(const auto secondary=m.word(size_class+0x14u))remove_replication_descriptor(m,secondary,descriptor,stats);
    if(const auto primary=m.word(size_class+0x10u))remove_replication_descriptor(m,primary,descriptor,stats);

    const auto list=directory+native_replication_lookup_fields::descriptor_directory_list_offset(
        m.word(size_class+0xcu)==0xffffffffu);
    unlink_replication_node(m,descriptor+8u,list);
    m.word(0x3397e1u,descriptor+0x28u,m.word(descriptor+0x28u)+1u);
    for(const auto offset:{0x18u,0x10u,8u,0u}) {
        m.word(0x339080u,descriptor+offset+4u,0);
        m.word(0x339087u,descriptor+offset,0);
    }
    append_replication_node(m,descriptor+8u,directory+0xcu);
    require_unlocked_replication_policy(m,m.word(owner+0x38u),stats);

    if(span!=0xffffffffu) {
        release_replication_provider_pages(m,m.word(owner+0x30u),base,span,stats);
    } else if(!release_replication_class_block(m,m.word(size_class+0xcu),base,stats)) {
        missing(stats,"Native object deletion requires actual334F40 replication backing block release handler");
    }
}

// 337780 hands the original cached descriptor to 3382D0 and its immediate
// release child 339A80.
bool release_replication_pool_block(Memory& m,std::uint32_t pool,std::uint32_t data,
    std::uint32_t search_state,NativeTu15ObjectDeletionStats* stats) {
    require_unlocked_replication_pool(m,pool,stats);
    const auto [descriptor,cached]=lookup_replication_block(m,pool,data,search_state,0x337804u);
    if(!descriptor) {
        require_unlocked_replication_pool(m,pool,stats);
        return false;
    }
    if(!cached)missing(stats,"Native object deletion requires actual3393A0 uncached replication pool release validation");

    const auto policy=m.word(pool+0x3cu);
    const auto size_class=m.word(descriptor+0x34u);
    const auto generation=m.word(descriptor+0x28u);
    if(policy)(void)m.word(0x46f220u,1); // Original prefetch flag has no DATA effect.
    require_unlocked_replication_pool(m,pool,stats);

    if(m.word(m.word(size_class+0x68u)+0x20u,1))
        missing(stats,"Native object deletion requires actual2DC124 replication class thread ownership");
    if(m.word(size_class+0x58u,1))
        missing(stats,"Native object deletion requires actual33831A deferred replication class release");
    bool released=false;
    if(m.word(descriptor+0x28u)==generation) {
        (void)m.word(size_class+0x10u);
        const auto slot=locate_replication_slot(m,descriptor,data,stats);
        released=release_replication_slot(m,descriptor,slot,stats);
    }
    if(m.word(m.word(size_class+0x68u)+0x20u,1))
        missing(stats,"Native object deletion requires actual2DC124 replication class thread ownership");
    return released;
}

// 334070 validates its allocator, then 335EF0 searches the active pools.
void inspect_replication_payload(Memory& m,std::uint32_t allocator,std::uint32_t payload,
    NativeTu15ObjectDeletionStats* stats) {
    if(m.word(allocator+0x28u)!=0xdeadbeefu)return;
    const auto state=m.word(allocator+0xcu);
    if(!m.word(state+1u,1))return;
    const auto search=m.word(state+0x50u);
    const auto first=m.word(state+0x44u);
    const auto write_private_size=[](std::uint32_t){};
    if(query_replication_block_size(m,first,payload,0,search,write_private_size,stats))return;
    const auto second=m.word(state+0x48u);
    if(second)query_replication_block_size(m,second,payload,0,m.word(state+0x50u),write_private_size,stats);
}

// 333F40 delegates to 336B00. The 8ED10 caller passes -1 for the unknown
// byte length, which uses each pool's default search state.
void release_replication_payload(Memory& m,std::uint32_t allocator,std::uint32_t payload,
    NativeTu15ObjectDeletionStats* stats) {
    if(m.word(allocator+0x28u)!=0xdeadbeefu)return;
    const auto state=m.word(allocator+0xcu);
    if(!m.word(state+1u,1))return;
    const auto search=m.word(state+0x50u);
    const auto first=m.word(state+0x44u);
    if(release_replication_pool_block(m,first,payload,search,stats))return;
    if(m.word(state+0x48u)) {
        const auto next_search=m.word(state+0x50u);
        const auto next=m.word(state+0x48u);
        release_replication_pool_block(m,next,payload,next_search,stats);
    }
}

void reclaim_entity_payload(Memory& m,std::uint32_t source,std::uint32_t pointer_site,
    std::uint32_t size_site,std::uint32_t count_site,
    NativeTu15ObjectDeletionStats* stats) {
    const auto payload=m.word(source+4u);
    if(!payload)return;

    auto wrapper=m.word(0x4e5458u);
    auto allocator=m.word(wrapper);
    auto vtable=m.word(allocator);
    if(m.word(vtable+4u)!=0x334070u)
        missing(stats,"Native object deletion requires actual 8ED10 replication allocator information method");
    inspect_replication_payload(m,allocator,payload,stats);

    wrapper=m.word(0x4e5458u);
    allocator=m.word(wrapper);
    vtable=m.word(allocator);
    if(m.word(vtable)!=0x333f40u)
        missing(stats,"Native object deletion requires actual 8ED10 replication allocator release method");
    release_replication_payload(m,allocator,payload,stats);
    m.word(count_site,wrapper+4u,m.word(wrapper+4u)-1u);
    m.word(pointer_site,source+4u,0);
    m.word(size_site,source,0);
}

// 8EB60 delegates its entry reclamation to 8ED10.
void finish_entity_retirement(Memory& m,std::uint32_t receiver,std::uint32_t entity,
    NativeTu15ObjectDeletionStats* stats) {
    const auto vtable=m.word(receiver);
    if(m.word(vtable+0x30u)!=0x8eb60u)
        missing(stats,"Native object deletion requires actual 8D310/8D380 entity world vtable slot +30");
    (void)m.word(receiver+5u,1);
    const auto entry=receiver+(entity&0x3ffu)*0x24u+0x14u;
    reclaim_entity_payload(m,entry+0x14u,0x8ed63u,0x8ed66u,0x8ed60u,stats);
    reclaim_entity_payload(m,entry+0x1cu,0x8ed99u,0x8ed9cu,0x8ed96u,stats);
    m.word(0x8ed9fu,entry,0xffffffffu);
    m.word(0x8eda5u,entry+4u,0xffffu,2);
}

// A36D0 updates the per-replica notification row and its pending-list links.
void transition_entity_notification(Memory& m,std::uint32_t record,std::uint32_t entity,
    std::int32_t next_state) {
    const auto index=entity&0x3ffu;
    const auto row=record+index*0x14u;
    const auto current_state=signed_word(m,row+0x2cu);
    if(next_state==current_state)return;

    const auto status=entity_status(m.word(record+0x14u),entity);
    if(current_state==1) {
        m.word(0xa3704u,record+0x502cu,m.word(record+0x502cu)-1u);
    } else if(current_state==3) {
        const auto bit=1u<<(m.word(record+0xcu)&31u);
        if(m.word(status+2u,2)&bit)
            m.word(0xa3724u,record+0x503cu,m.word(record+0x503cu)-1u);
        else if(m.word(row+0x28u))
            m.word(0xa3736u,record+0x5034u,m.word(record+0x5034u)-1u);
    }

    if(next_state==0) {
        m.word(0xa37c0u,row+0x24u,0xffffffffu);
        auto store_site=0xa380du;
        if(m.word(record+0x5024u)==index) {
            const auto next=signed_word(m,row+0x2eu);
            m.word(0xa37cfu,record+0x5024u,std::uint32_t(next));
            store_site=0xa37dbu;
        } else {
            for(std::uint32_t prior=0;prior<0x400u;++prior) {
                const auto link=record+prior*0x14u+0x2eu;
                if(signed_word(m,link)!=std::int32_t(index))continue;
                m.word(0xa3828u,link,m.word(row+0x2eu,2),2);
                store_site=0xa3833u;
                break;
            }
        }
        m.word(store_site,row+0x2eu,0xffffu,2);
        m.word(store_site+4u,row+0x34u,0,2);
        m.word(store_site+10u,row+0x2cu,0,2);
        return;
    }

    if(next_state==1) {
        m.word(0xa3745u,record+0x502cu,m.word(record+0x502cu)+1u);
    } else if(next_state==3) {
        const auto bit=1u<<(m.word(record+0xcu)&31u);
        if(m.word(status+2u,2)&bit)
            m.word(0xa379fu,record+0x503cu,m.word(record+0x503cu)+1u);
        else if(m.word(row+0x28u))
            m.word(0xa37b1u,record+0x5034u,m.word(record+0x5034u)+1u);
    }
    if(m.word(row+0x2cu,2)==0) {
        m.word(0xa3756u,row+0x24u,entity);
        m.word(0xa3759u,row+0x28u,0);
        m.word(0xa3760u,row+0x30u,0);
        m.word(0xa376eu,row+0x2eu,m.word(record+0x5024u,2),2);
        m.word(0xa3772u,record+0x5024u,index);
    }
    m.word(0xa377du,row+0x2cu,std::uint32_t(next_state),2);
}

// A3600 publishes retirement to one replica. A pending entry ending
// immediately releases its list position. A published entry awaits an ack.
void notify_entity_retirement(Memory& m,std::uint32_t record,std::uint32_t entity) {
    const auto status=entity_status(m.word(record+0x14u),entity);
    const auto row=record+(entity&0x3ffu)*0x14u;
    if(m.word(row+0x2cu,2)==1u) {
        if(!(m.word(row+0x34u,1)&1u)) {
            transition_entity_notification(m,record,entity,0);
            m.word(0xa3635u,record+0x5038u,m.word(record+0x5038u)+1u);
            return;
        }
        transition_entity_notification(m,record,entity,3);
    }

    const auto bit=std::uint16_t(1u<<(m.word(record+0xcu)&31u));
    m.word(0xa3654u,status+2u,m.word(status+2u,2)|bit,2);
    if(m.word(row+0x2cu,2)==3u) {
        if(m.word(row+0x28u))m.word(0xa3666u,record+0x5034u,m.word(record+0x5034u)-1u);
        m.word(0xa366cu,record+0x503cu,m.word(record+0x503cu)+1u);
    }
}

// 8D310 retires the single record selected by B7F00.
void retire_network_entity(Memory& m,std::uint32_t records,std::uint32_t entity,
    NativeTu15ObjectDeletionStats* stats) {
    const auto status=entity_status(records,entity);
    m.word(0x8d321u,status,m.word(status,1)|2u,1);
    begin_entity_retirement(m,records,entity,stats);
    if(m.word(records+0x40u)) {
        for(std::uint32_t slot=0;slot<15u;++slot)
            if(m.word(records+0x40u)&(1u<<slot))
                notify_entity_retirement(m,m.word(records+4u+slot*4u),entity);
    }
    if(!m.word(status+2u,2)) {
        finish_entity_retirement(m,m.word(records),entity,stats);
        m.word(0x8d377u,status,m.word(status,1)&0xfeu,1);
    }
}

// 8D380 collects the linked world records before visiting them in reverse.
void retire_network_entity_chain(Memory& m,std::uint32_t records,std::uint32_t entity,
    NativeTu15ObjectDeletionStats* stats) {
    std::array<std::uint32_t,4> chain{};
    std::size_t count=0;
    for(auto link=entity;link!=0xffffffffu;link=m.word(entity_status(records,link)+4u)) {
        if(count==chain.size())
            missing(stats,"Native object deletion requires the original 8D380 entity chain range");
        chain[count++]=link;
    }
    for(auto n=count;n>0;) {
        const auto current=chain[--n];
        const auto status=entity_status(records,current);
        m.word(0x8d3d9u,status,m.word(status,1)|2u,1);
        begin_entity_retirement(m,records,current,stats);
    }
    if(m.word(records+0x40u)) {
        for(std::uint32_t slot=0;slot<15u;++slot) {
            if(!(m.word(records+0x40u)&(1u<<slot)))continue;
            for(auto n=count;n>0;)
                notify_entity_retirement(m,m.word(records+4u+slot*4u),chain[--n]);
        }
    }
    if(!m.word(entity_status(records,entity)+2u,2)) {
        for(auto n=count;n>0;) {
            const auto current=chain[--n];
            const auto receiver=m.word(records);
            const auto status=entity_status(records,current);
            finish_entity_retirement(m,receiver,current,stats);
            m.word(0x8d45eu,status,m.word(status,1)&0xfeu,1);
        }
    }
}

// B7F00 clears the retained object association before the retirement owner
// sees it, including on arms that publish changes to network replicas.
void unregister_entity(Memory& m,std::uint32_t entity,NativeTu15ObjectDeletionStats* stats) {
    const auto session=m.word(0x4dc04cu);
    const auto mode=m.word(session+8u);
    if(mode!=4u && mode!=5u)return;

    const auto state=m.word(session+4u)+0x2098u;
    const auto index=entity&0x3ffu;
    const auto flags_offset=index*8u+0x44u;
    const auto flags=m.word(m.word(state+0xcu)+flags_offset,1);
    const auto entry=state+index*0x24u+0x14u;
    m.word(0xb7f35u,entry+6u,0,1);
    m.word(0xb7f39u,entry+8u,0xffffffffu);
    if(!(flags&4u))return;

    const auto records=m.word(state+0xcu);
    const auto retirement=m.word(records+flags_offset,1);
    if(retirement&8u)retire_network_entity_chain(m,records,entity,stats);
    else if(!(retirement&0x10u))retire_network_entity(m,records,entity,stats);
}

// D2EC0 is the registered +54 callback shared by object types 0 and 1.
void clear_unit_entity_references(Memory& m,std::uint32_t datum) {
    const auto pool=m.word(0x4ecbd0u),rows=m.word(pool+0x44u);
    const auto unit=m.word(rows+(datum&0xffffu)*12u+8u);
    m.word(0xd2edcu,unit+0x2a0u,0xffffffffu);
    m.word(0xd2ee2u,unit+0x2a4u,0xffffu,2);
    m.word(0xd2ee9u,unit+0x2a8u,0xffffffffu);
    m.word(0xd2eefu,unit+0x2acu,0xffffffffu);
}

void actor(Memory&m,std::uint32_t datum,NativeTu15PhysicsFrameFp&fp,
    const NativeTu15ObjectDeletionServices&s,NativeTu15ObjectDeletionStats*stats){
    if(stats)++stats->actor_calls;const auto pool=m.word(0x4ecbd0u),rows=m.word(pool+0x44u),offset=(datum&0xffffu)*12u,object=m.word(rows+offset+8u),attachment=m.word(object+0xd4u);
    if(attachment==0xffffffffu)return;
    unregister_entity(m,attachment,stats);
    const auto current_pool=m.word(0x4ecbd0u),current_rows=m.word(current_pool+0x44u),current=m.word(current_rows+offset+8u);
    const auto notification_pool=m.word(0x4ecbd0u),notification_rows=m.word(notification_pool+0x44u),notified=m.word(notification_rows+offset+8u);
    const auto type=std::int32_t(std::bit_cast<std::int8_t>(std::uint8_t(m.word(notified+0xaau,1))));
    const auto definition=m.word(0x474b90u+std::uint32_t(type)*4u);auto list=definition+0x84u;auto value=m.word(list);std::uint32_t index{};
    while(value){
        const auto current_value=m.word(list),owner=m.word(current_value+0x54u);
        if(owner==0xd2ec0u)clear_unit_entity_references(m,datum);
        else if(owner){if(!s.actor_notification)missing(stats,"Native object deletion requires actual actor notification owner");s.actor_notification(datum,owner,fp);}
        ++index;const auto signed_index=std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(index)));
        list=definition+std::uint32_t(signed_index)*4u+0x84u;value=m.word(list);
    }
    m.word(0xb1cccu,current+0xd4u,0xffffffffu);m.word(0xb1cd6u,current+0xd8u,0,1);
}
void projectile(Memory&m,std::uint32_t datum,NativeTu15PhysicsFrameFp&fp,
    const NativeTu15ObjectDeletionServices&s,NativeTu15ObjectDeletionStats*stats){
    if(stats)++stats->projectile_calls;const auto pool=m.word(0x4ecbd0u),rows=m.word(pool+0x44u),offset=(datum&0xffffu)*12u,object=m.word(rows+offset+8u);
    m.word(0x2f30f4u,0x46e468u,0,1);
    if(!(m.word(object+0x12cu,1)&2u)){
        const auto current_pool=m.word(0x4ecbd0u),current_rows=m.word(current_pool+0x44u),current=m.word(current_rows+offset+8u);
        const auto index=m.word(current+0x1au,2);
        if(index!=0xffffu){
            const auto state=m.word(0x4ecc20u),controllers=m.word(state+0x54u);
            const auto signed_index=std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(index)));
            const auto slot=m.word(controllers+std::uint32_t(signed_index)*0x5cu+0x58u,2);
            const auto entry=std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(slot))))-1u;
            if(entry!=0xffffffffu){
                if(m.word(0x52be74u)){
                    if(!s.release_projectile_controller)missing(stats,"Native object deletion requires actual1CE340 projectile controller owner");s.release_projectile_controller(datum,fp);
                }
                const auto entries=m.word(0x52be70u);m.word(0x10f37fu,entries+entry*4u,0xffffffffu);
            }
        }
        m.word(0x10f386u,object+0x12cu,m.word(object+0x12cu)|2u);
    }
}
}
bool native_tu15_query_replication_block_size(SourcePhysicsContactMemory& memory,
    std::uint32_t pool,std::uint32_t data,std::uint32_t descriptor_result,std::uint32_t search_state,
    std::uint32_t result_address,const SourcePhysicsContactRecordObserver& observe,
    NativeTu15ObjectDeletionStats* stats) {
    Memory m(memory,observe);
    return query_replication_block_size(m,pool,data,descriptor_result,search_state,
        [&](auto bytes){m.word(0x337a2eu,result_address,bytes);},stats);
}

bool native_tu15_object_or_ancestor_deleting(SourcePhysicsContactMemory&memory,
    std::uint32_t datum,NativeTu15ObjectDeletionStats*stats){
    if(stats)++stats->ancestor_queries;const SourcePhysicsContactRecordObserver none;Memory m(memory,none);const auto pool=m.word(0x4ecbd0u),rows=m.word(pool+0x44u);
    for(;;){const auto header=rows+(datum&0xffffu)*12u;const bool deleting=(m.word(header+2u,1)&0x10u)!=0;
        const auto object=m.word(header+8u);if(deleting)return true;if(m.word(object+4u,1)&1u)return true;
        datum=m.word(object+0x14u);if(datum==0xffffffffu)return false;}
}
bool native_tu15_object_root_attached(SourcePhysicsContactMemory&memory,
    std::uint32_t datum,NativeTu15ObjectDeletionStats*stats){
    if(stats)++stats->root_queries;const SourcePhysicsContactRecordObserver none;Memory m(memory,none);const auto pool=m.word(0x4ecbd0u);auto root=0xffffffffu;
    if(datum!=0xffffffffu){const auto rows=m.word(pool+0x44u);do{root=datum;const auto object=m.word(rows+(datum&0xffffu)*12u+8u);datum=m.word(object+0x14u);}while(datum!=0xffffffffu);}
    const auto rows=m.word(pool+0x44u);return(m.word(rows+(root&0xffffu)*12u+2u,1)&0x40u)!=0;
}
void native_tu15_clear_object_tracking(SourcePhysicsContactMemory&memory,std::uint32_t datum,
    const SourcePhysicsContactRecordObserver&observe,NativeTu15ObjectDeletionStats*stats){
    if(stats)++stats->tracking_clears;Memory m(memory,observe);const auto pool=m.word(0x4ecbd0u),rows=m.word(pool+0x44u),object=m.word(rows+(datum&0xffffu)*12u+8u);
    if(m.word(object+0xacu,2)==0xffffu)return;const auto state=m.word(0x4ecc20u);
    m.word(0xc10e8u,object+0xacu,0xffffu,2);auto count=m.word(state+0x48u);
    if(signed32(count)>0){const auto entries=m.word(0x4eaba0u);std::uint32_t index{},offset{};do{
        if(m.word(entries+offset*4u)==datum)m.word(0xc1108u,entries+offset*4u,0xffffffffu);
        count=m.word(state+0x48u);++index;offset=std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(index))));
    }while(signed32(offset)<signed32(count));}
}
void native_tu15_clear_object_player(SourcePhysicsContactMemory&memory,std::uint32_t datum,
    std::int32_t player,const SourcePhysicsContactRecordObserver&observe,NativeTu15ObjectDeletionStats*stats){
    if(stats)++stats->player_clears;Memory m(memory,observe);const auto pool=m.word(0x4ecbd0u),rows=m.word(pool+0x44u),mode=m.word(0x4f3218u),object=m.word(rows+(datum&0xffffu)*12u+8u);
    if(m.word(mode+0xcu,1)!=4){const auto players=m.word(0x4f63b8u);m.word(0x15dc6fu,players+std::uint32_t(player)*8u+0x7dcu,0xffffffffu);m.word(0x15dc76u,object+0xafu,0xffu,1);}
    else m.word(0x15dc80u,object+0xafu,0xffu,1);
}
void native_tu15_update_object_delete_schedule(SourcePhysicsContactMemory&memory,
    std::uint32_t datum,bool enabled,std::uint32_t ticks,
    const SourcePhysicsContactRecordObserver&observe,NativeTu15ObjectDeletionStats*stats){
    if(stats)++stats->schedule_updates;Memory m(memory,observe);const auto pool=m.word(0x4ecbd0u),rows=m.word(pool+0x44u),header=rows+(datum&0xffffu)*12u,object=m.word(header+8u);auto flags=m.word(object+4u);
    if(enabled){
        if(!(flags&0xc000u)){
            const auto state=m.word(0x4eabc4u),head=m.word(state+8u);m.word(0xbd9c0u,object+0x1cu,head);m.word(0xbd9c3u,state+8u,datum);
            m.word(0xbd9c6u,object+4u,m.word(object+4u)|0x4000u);
            if(m.word(header+2u,1)&1u)m.word(0xbd9d3u,state+4u,m.word(state+4u,2)+1u,2);
        }
        const auto clock=m.word(0x51df54u),now=m.word(clock+8u),expiry=ticks+now,previous=m.word(object+0x20u);
        m.word(0xbd9eeu,object+0x20u,signed32(previous)>signed32(expiry)?previous:expiry);
    }else if(flags&0x4000u){
        const auto state=m.word(0x4eabc4u);auto link=state+8u;
        if(m.word(link)!=datum)do{const auto current=m.word(link),entry=m.word(rows+(current&0xffffu)*12u+8u);const auto next=m.word(entry+0x1cu);link=entry+0x1cu;if(next==datum)break;}while(true);
        const auto next=m.word(object+0x1cu);m.word(0xbda2bu,link,next);m.word(0xbda2du,object+0x1cu,0xffffffffu);
        m.word(0xbda34u,object+4u,m.word(object+4u)&0xffffbfffu);
        if(m.word(header+2u,1)&1u)m.word(0xbda41u,state+4u,m.word(state+4u,2)-1u,2);
    }
}
void native_tu15_clear_object_references(SourcePhysicsContactMemory&memory,std::uint32_t datum,
    const SourcePhysicsContactRecordObserver&observe,NativeTu15ObjectDeletionStats*stats){
    if(stats)++stats->reference_clears;if(datum==0xffffffffu)return;Memory m(memory,observe);
    const auto pool=m.word(0x4ecbd0u),rows=m.word(pool+0x44u),object=m.word(rows+(datum&0xffffu)*12u+8u);
    if(m.word(object+0xc0u,2)&0x200u){const auto state=m.word(0x51daf4u);auto entry=state+0x280u;
        for(unsigned n=0;n<32;++n){if(m.word(entry)==datum)m.word(0x10fdd4u,entry,0xffffffffu);entry+=4u;}
        m.word(0x10fde0u,object+0xc1u,m.word(object+0xc1u,1)&0xfdu,1);
    }
}
void native_tu15_delete_object(SourcePhysicsContactMemory&memory,std::uint32_t datum,
    NativeTu15ObjectDeletionScratch scratch,NativeTu15PhysicsFrameFp&fp,
    const NativeTu15ObjectDeletionServices&s,const SourcePhysicsContactRecordObserver&observe,
    NativeTu15ObjectDeletionStats*stats){
    if(stats)++stats->calls;Memory m(memory,observe);const auto pool=m.word(0x4ecbd0u),rows=m.word(pool+0x44u),header=rows+(datum&0xffffu)*12u,object=m.word(header+8u);
    if(!native_tu15_object_or_ancestor_deleting(memory,datum,stats)&&native_tu15_object_root_attached(memory,datum,stats)){
        if(!s.detach_object)missing(stats,"Native object deletion requires actualC0F60 detach owner");
        if(stats)++stats->detach_calls;s.detach_object(datum,fp);
    }
    m.word(0xba5b5u,header+2u,m.word(header+2u,1)|0x10u,1);spatial(m,datum,scratch,fp,s,stats);
    if((1u<<(m.word(header+3u,1)&31u))&0x40u)projectile(m,datum,fp,s,stats);
    native_tu15_clear_object_tracking(memory,datum,observe,stats);
    m.word(0xba5d9u,object+0xabu,0xffu,1);m.word(0xba5e0u,object+0xa8u,0xffffu,2);m.word(0xba5e9u,object+0xa4u,0xffffffffu);
    const auto player=m.word(object+0xafu,1);if(player!=0xffu)native_tu15_clear_object_player(memory,datum,std::int32_t(std::bit_cast<std::int8_t>(std::uint8_t(player))),observe,stats);
    dependents(memory,m,datum,fp,s,observe,stats);
    native_tu15_update_object_delete_schedule(memory,datum,false,0xffffffffu,observe,stats);
    actor(m,datum,fp,s,stats);
    native_tu15_clear_object_references(memory,datum,observe,stats);
}
}
