// Included by the sound DMA owner after its shared source-word reader.
std::uint32_t SourceRuntimeSoundDmaResources::buffer_page_physical(
    std::uint32_t node,std::uint32_t apu,std::uint32_t slot) const {
    require_owner();
    if(!packet_pages_)throw std::runtime_error("Native buffer command has no retained physical owner");
    const auto found=packet_pages_->buffer_mappings_.find(node);
    if(found==packet_pages_->buffer_mappings_.end())
        throw std::invalid_argument("Native buffer command has no pinned source mapping");
    const auto &mapping=found->second;
    const auto pages=mapping.bytes>>12u;
    if(mapping.apu!=apu || slot<mapping.first_slot || slot-mapping.first_slot>=mapping.translated_pages ||
       word(memory_,node+8u)!=(mapping.first_slot|(pages<<16u)) || !word(memory_,node+0xcu) ||
       word(memory_,node+0x10u)!=mapping.source)
        throw std::invalid_argument("Native buffer command lost its translated source slot");
    return mapping.backing.physical_address(mapping.source+(slot-mapping.first_slot)*0x1000u);
}

SourceRuntimeSoundPacketPages::SourceRuntimeSoundPacketPages(SourceRuntimeMemory &memory,Retain retain)
    :memory_(memory),retain_(std::move(retain)) {
    if(!retain_)throw std::invalid_argument("DirectSound packet pages require their original physical allocation owner");
    source_runtime_register_topology_guard(memory_,this,[this](auto address,auto bytes){validate_topology(address,bytes);});
}
SourceRuntimeSoundPacketPages::~SourceRuntimeSoundPacketPages() {
    source_runtime_unregister_topology_guard(memory_,this);
}
void SourceRuntimeSoundPacketPages::require_owner() const {
    if(std::this_thread::get_id()!=thread_)
        throw std::runtime_error("DirectSound packet pages require their creating executor");
}
void SourceRuntimeSoundPacketPages::validate_topology(std::uint32_t address,std::size_t bytes) const {
    std::lock_guard lock(mutex_);
    const auto end=std::uint64_t(address)+bytes;
    const auto overlaps=[&](std::uint32_t base,std::uint32_t length) {
        return length && address<std::uint64_t(base)+length && end>base;
    };
    for(const auto &[node,entry]:pins_)
        if(!bytes || overlaps(node,0x28u) || overlaps(entry.voice,4u) || overlaps(entry.source,entry.bytes))
            throw std::runtime_error("Native memory topology cannot replace a pinned DirectSound packet");
    for(const auto &[node,entry]:buffer_mappings_)
        if(!bytes || overlaps(node,0x14u) || overlaps(entry.apu+0x60u,0x20u) || overlaps(entry.source,entry.bytes))
            throw std::runtime_error("Native memory topology cannot replace a pinned DirectSound buffer mapping");
}
bool SourceRuntimeSoundPacketPages::quiescent() const noexcept {
    return std::this_thread::get_id()==thread_ && pins_.empty() && buffer_mappings_.empty();
}
void SourceRuntimeSoundPacketPages::read(std::uint32_t packet,std::uint32_t physical,std::span<std::byte> output) const {
    require_owner();
    const auto found=pins_.find(packet);
    if(found==pins_.end() || !found->second.backing)
        throw std::invalid_argument("DirectSound packet DMA read has no pinned backing");
    found->second.backing->read(physical,output);
}

bool SourceRuntimeSoundPacketPages::dispatch_buffer_mapping(const SourcePhysicsContactRuntimeCall &call,
    SourcePhysicsWorldRuntimeAbi &abi) {
    const auto site=call.instruction,sp=abi.gp[4],frame=abi.gp[5];
    const bool translate=site==0x38a523u;
    const auto import=translate?0x41b7bcu:0x41b7c0u;
    const auto target=translate?0x800000adu:0x800000afu;
    if(call.tail || call.target!=target || !memory_.is_read_only(import,4u) ||
       word(memory_,import)!=target || word(memory_,sp)!=site+6u)
        throw std::invalid_argument("DirectSound buffer page request differs from its original import or frame");

    const auto address=word(memory_,sp+4u);
    if(site==0x38a511u) {
        const auto node=abi.gp[7],caller=word(memory_,frame);
        const auto voice=word(memory_,caller-0x10u),apu=word(memory_,voice+8u);
        const auto pages=word(memory_,frame+0x10u),bytes=word(memory_,sp+8u);
        const auto source=word(memory_,caller+8u),extent=word(memory_,caller+0xcu);
        const auto slot=word(memory_,frame+8u),slot_record=word(memory_,node+8u);
        if(word(memory_,frame+4u)!=0x38a815u || word(memory_,caller+4u)!=0x38cc93u ||
           word(memory_,frame+0xcu)!=address || (address&0xfffu) || word(memory_,sp+12u) ||
           !pages || pages>0xffffu || pages!=abi.gp[3] || bytes!=pages*0x1000u ||
           (source&0xfffff000u)!=address || ((std::uint64_t(source&0xfffu)+extent+0xfffu)>>12u)!=pages ||
           !apu || !(word(memory_,voice+0x12u)&0x100u) ||
           (slot_record&0xffffu)!=slot || (slot_record>>16u)!=pages || word(memory_,node+0xcu)!=1u ||
           word(memory_,node+0x10u)!=address || buffer_mappings_.contains(node))
            throw std::invalid_argument("DirectSound buffer pin has no new retained source mapping");
        // The original allocator has already committed its row and slot
        // accounting. A failed host retain must fault the enclosing DMA call.
        ++revision_;
        auto backing=retain_(address,bytes);
        if(!backing.matches(memory_,address,bytes))
            throw std::invalid_argument("DirectSound buffer pin did not retain the exact owned page range");
        std::lock_guard lock(mutex_);
        buffer_mappings_.emplace(node,BufferMapping{apu,address,bytes,slot,0u,std::move(backing)});
    } else if(translate) {
        const auto node=word(memory_,frame-0x14u);
        const auto found=buffer_mappings_.find(node);
        if(word(memory_,frame+4u)!=0x38a815u || found==buffer_mappings_.end())
            throw std::invalid_argument("DirectSound buffer translation has no matching pinned mapping");
        auto &mapping=found->second;
        const auto pages=mapping.bytes>>12u,translated=mapping.translated_pages;
        const auto slot_record=word(memory_,node+8u);
        if(translated>=pages || word(memory_,frame+8u)!=mapping.first_slot || word(memory_,frame+0x10u)!=pages ||
           abi.gp[3]!=pages-translated || abi.gp[7]!=mapping.first_slot+translated ||
           word(memory_,frame+0xcu)!=address || address!=mapping.source+translated*0x1000u ||
           slot_record!=(mapping.first_slot|(pages<<16u)) || word(memory_,node+0xcu)!=1u ||
           word(memory_,node+0x10u)!=mapping.source)
            throw std::invalid_argument("DirectSound buffer translation lost source slot order or pinned extent");
        abi.gp[0]=mapping.backing.physical_address(address);
        ++mapping.translated_pages;
        ++revision_;
    } else {
        const auto node=word(memory_,frame+8u);
        const auto found=buffer_mappings_.find(node);
        if(word(memory_,sp+16u)!=0x38a979u || word(memory_,frame+4u)!=0x38c67du ||
           word(memory_,sp+12u)!=1u || found==buffer_mappings_.end())
            throw std::invalid_argument("DirectSound buffer unpin has no matching final-release frame");
        const auto &mapping=found->second;
        const auto voice=word(memory_,frame-0x10u),bytes=word(memory_,sp+8u);
        if(address!=mapping.source || bytes!=mapping.bytes || mapping.translated_pages!=(bytes>>12u) ||
           word(memory_,sp+20u)!=address || word(memory_,sp+24u)!=(bytes>>12u) ||
           word(memory_,voice+8u)!=mapping.apu || word(memory_,voice+0x84u)!=node ||
           word(memory_,node+0xcu) || !mapping.backing.matches(memory_,address,bytes))
            throw std::invalid_argument("DirectSound buffer unpin lost the retained source range or its final reference");
        std::lock_guard lock(mutex_);
        buffer_mappings_.erase(found);
        ++revision_;
    }
    abi.gp[4]+=translate?8u:16u;
    return true;
}

bool SourceRuntimeSoundPacketPages::dispatch(SourcePhysicsContactMemory &bank,
    const SourcePhysicsContactRuntimeCall &call,SourcePhysicsWorldRuntimeAbi &abi) {
    const auto site=call.instruction;
    const bool pin=site==0x38a10fu,unpin=site==0x389951u;
    const bool translate=site==0x38e66fu || site==0x38e6b5u;
    const bool buffer=site==0x38a511u || site==0x38a523u || site==0x38a574u;
    if(!pin&&!unpin&&!translate&&!buffer)return false;
    if(buffer) {
        require_owner();
        if(&bank!=&memory_)throw std::invalid_argument("DirectSound buffer page request uses the wrong source bank");
        return dispatch_buffer_mapping(call,abi);
    }
    const auto sp=abi.gp[4],frame=abi.gp[5];
    if(translate) {
        // 38E668 also serves GP/EP scratch. Only the 3896F8 parent queries a
        // DirectSound stream packet's retained allocation.
        const auto parent=memory_.try_read_view(frame+4u,4u);
        if(!parent || word(memory_,frame+4u)!=0x389775u)return false;
    }
    require_owner();
    if(&bank!=&memory_)throw std::invalid_argument("DirectSound page request uses the wrong source bank");
    const auto import=translate?0x41b7bcu:0x41b7c0u;
    const auto target=translate?0x800000adu:0x800000afu;
    if(call.tail || call.target!=target || !memory_.is_read_only(import,4u) ||
       word(memory_,import)!=target || word(memory_,sp)!=site+6u)
        throw std::invalid_argument("DirectSound page request differs from its original import or frame");
    const auto address=word(memory_,sp+4u);
    if(translate) {
        const auto parent=word(memory_,frame);
        const auto node=word(memory_,parent+0xcu);
        // The first lookup still carries the voice in EDI. The page walk
        // saves it at EBP-0xC and reuses EDI for the 4 KiB stride.
        const auto voice=site==0x38e66fu?abi.gp[7]:word(memory_,frame-0xcu);
        const auto found=pins_.find(node);
        if(found==pins_.end() || !found->second.backing || found->second.voice!=voice ||
           found->second.source!=word(memory_,node+8u) || found->second.bytes!=word(memory_,node+0xcu))
            throw std::invalid_argument("DirectSound page translation has no matching pinned packet");
        abi.gp[0]=found->second.backing->physical_address(address);
        abi.gp[4]+=8u;
        return true;
    }
    const auto node=abi.gp[pin?3:6],voice=pin?word(memory_,frame-4u):abi.gp[3];
    const auto bytes=word(memory_,sp+8u);
    if(!voice || word(memory_,node+8u)!=address || word(memory_,node+0xcu)!=bytes ||
       word(memory_,sp+12u)!=unsigned(unpin))
        throw std::invalid_argument("DirectSound pin/unpin lost its exact packet range");
    if(pin) {
        if(abi.gp[0]!=node+8u || word(memory_,frame+4u)!=0x384e62u ||
           word(memory_,node+0x20u) || word(memory_,node+0x24u)!=0x8000000au)
            throw std::invalid_argument("DirectSound pin has no newly retained Process descriptor");
        if(pins_.contains(node))throw std::invalid_argument("DirectSound packet is already pinned");
        Packet packet{voice,address,bytes,{}};
        if(bytes) {
            packet.backing.emplace(retain_(address,bytes));
            if(!packet.backing->matches(memory_,address,bytes))
                throw std::invalid_argument("DirectSound pin provider returned a different source range");
        }
        std::lock_guard lock(mutex_);
        pins_.emplace(node,std::move(packet));++revision_;
    } else {
        if(abi.gp[7]!=node+8u || word(memory_,sp+28u)!=0x389b81u || word(memory_,sp+32u)!=node)
            throw std::invalid_argument("DirectSound unpin has no original retirement frame");
        const auto found=pins_.find(node);
        if(found==pins_.end() || found->second.voice!=voice || found->second.source!=address ||
           found->second.bytes!=bytes || (found->second.backing && !found->second.backing->matches(memory_,address,bytes)))
            throw std::invalid_argument("DirectSound unpin has no matching retained packet");
        std::lock_guard lock(mutex_);
        pins_.erase(found);++revision_;
    }
    abi.gp[4]+=16u;
    return true;
}
