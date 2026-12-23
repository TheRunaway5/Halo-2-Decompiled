#pragma once
#include "gameplay/objects/native_tu15_frame_codec.hpp"
#include "physics/runtime/native_tu15_frame_node_chain_kernel.hpp"

namespace halo2::native_frame_codec {
using Window=SourceRuntimeNativeWriteWindow;
using Range=SourceRuntimeNativeWriteRange;
using Fields=detail::SourceRuntimeRenderFields;
constexpr Word state=0x510f30u,tracks=0x56e000u,scratch=0x510f10u,cursor=state+0x64u;
constexpr Word orientation=0x4e8bc0u,limit=0xfffe0000u;

struct Counts {
    unsigned long long setups{},selections{},rotations{},declined{},stores{};
};
struct Stats {
    Counts live,placement;
    ~Stats() {
        for(const auto* row:{&live,&placement})
            if(row->stores || row->declined)
                std::fprintf(stderr,"Native codec sampling: placement=%d setups=%llu selections=%llu "
                    "rotations=%llu declined=%llu stores=%llu\n",int(row==&placement),row->setups,
                    row->selections,row->rotations,row->declined,row->stores);
    }
};
inline Counts* counts(bool placement) {
    static const bool enabled=std::getenv("HALO2_NATIVE_FRAME_TICK_STATS")!=nullptr;
    if(!enabled)return nullptr;
    thread_local Stats stats;
    return placement?&stats.placement:&stats.live;
}
inline bool reference() {
    static const bool disabled=std::getenv("HALO2_REFERENCE_FRAME_CODEC_SAMPLING") ||
        std::getenv("HALO2_REFERENCE_FRAME_CODEC_SETUP") ||
        std::getenv("HALO2_REFERENCE_FRAME_NODE_CHAIN") || std::getenv("HALO2_VERIFY_NODE_REBUILD");
    return disabled || std::endian::native!=std::endian::little;
}
struct Owner {
    SourceRuntimeMemory& memory;
    const SourceRuntimeWriteSerial& serial;
    const void* receipts;
    bool (*clear)(const void*,Word,std::size_t);
    const SourceRuntimeNativeWriteLease* placement{};
    const void* journal{};
    bool admits(std::span<const Range> ranges) const {
        if(!receipts || !clear || bool(placement)!=bool(journal))return false;
        for(auto [at,size]:ranges)if(!clear(receipts,at,size))return false;
        return true;
    }
    bool refuse() const {
        if(auto* row=counts(placement!=nullptr))++row->declined;
        return false;
    }
    void record(const Window& writes,unsigned long long Counts::*operation) const {
        if(auto* row=counts(placement!=nullptr)) {
            ++(row->*operation);
            row->stores+=writes.writes();
        }
    }
};
// SourceRuntimeMemory rejects overlapping physical backing at mount.
// Copy every checked input before opening a window. In particular these
// reads cannot fall through to an adapter, nested frame or borrowed page.
struct Inputs {
    const SourceRuntimeMemory& memory;
    std::span<const Range> outputs;
    template<class T>
    bool load(std::uint64_t at,T& value) const {
        constexpr auto size=sizeof(T);
        if(at>limit-size)return false;
        for(auto [start,n]:outputs)if(at<start+n && start<at+size)return false;
        const auto bytes=memory.try_read_view(Word(at),size);
        if(!bytes)return false;
        std::memcpy(&value,bytes->data(),size);
        return true;
    }
};

// 2835B0 has no reads between clearing the track masks and publishing
// the channel flag. Placement can share the same ordered stores once a
// previous channel has claimed both complete fields in this frame.
inline bool initialize(const void* context,const Channel& channel,Word count) {
    const auto& owner=*static_cast<const Owner*>(context);
    constexpr std::array ranges{Range{tracks,0x60u},Range{state+0x0cu,0x45u}};
    if(!owner.admits(ranges))return owner.refuse();
    const auto publish=[&](Window& writes) {
        if(!writes)return owner.refuse();
        if(!writes.store_words(tracks,std::array<Word,22>{}) ||
           !writes.store_words(state+0x0cu,std::array{count,count}) ||
           !writes.store_words(tracks+0x58u,std::array<Word,2>{}) ||
           !native_frame_nodes::store_channel(writes,channel))std::terminate();
        if(owner.placement)Fields::record_direct(owner.memory,writes.writes());
        owner.record(writes,&Counts::setups);
        return true;
    };
    if(owner.placement) {
        Window writes(owner.memory,ranges,owner.serial,std::array{owner.receipts,owner.journal},
                      Window::WithinCall{*owner.placement},owner.journal);
        return publish(writes);
    }
    Window writes(owner.memory,ranges,owner.serial,std::array{owner.receipts},Window::PinPhysicalPages{});
    return publish(writes);
}

// 2835B0 selects three decoder addresses then three flag streams.
// Re-read all descriptor fields for the second pass after codec_previous.
inline bool select(const void* context,const Block& block,bool first,bool forced) {
    const auto& owner=*static_cast<const Owner*>(context);
    constexpr Range target{state+0x30u,28};
    const auto ranges=std::span(&target,1);
    const Inputs inputs{owner.memory,ranges};
    std::array<Word,4> header;
    if(!owner.admits(ranges) || block.count>255u || (first && forced) ||
       !inputs.load(block.header,header))return owner.refuse();
    const auto offset=std::int16_t(header[1]>>16);
    const auto address=std::int64_t(block.data)+(first?0:offset);
    const auto base=std::int64_t(block.data)+offset+header[3]+(first?0:std::int8_t(header[0]));
    const Word width=((block.count+31u)>>3)&~3u;
    std::uint8_t format;
    std::array<Word,3> decoder;
    if(address<0 || base<0 || base+width*2u>=limit || !inputs.load(address,format) ||
       !inputs.load(0x48c33cu+40u*format+12u*Word(forced),decoder))return owner.refuse();
    const auto publish=[&](Window& writes) {
        if(!writes)return owner.refuse();
        const Word data=Word(address),flags=Word(base);
        if(!writes.store_words(target.address,std::array{data}) ||
           !writes.store_words(state+(first?0x38u:0x34u),std::array{decoder[first?1:0]}) ||
           !writes.store_words(state+(first?0x34u:0x3cu),std::array{decoder[first?0:2]}) ||
           !writes.store_words(state+(first?0x3cu:0x38u),std::array{decoder[first?2:1]}) ||
           !writes.store_words(state+0x40u,std::array{flags,flags+width,flags+width*2u}))std::terminate();
        if(owner.placement)Fields::record_direct(owner.memory,writes.writes()-1u);
        owner.record(writes,&Counts::selections);
        return true;
    };
    if(owner.placement) {
        Window writes(owner.memory,target,owner.serial,std::array{owner.receipts,owner.journal},
                      Window::WithinRenderFields{*owner.placement,owner.journal});
        return publish(writes);
    }
    Window writes(owner.memory,target,owner.serial,std::array{owner.receipts},Window::PinPhysicalPages{});
    return publish(writes);
}

// 28ADA0, a single rotation and no translation or scale keys. Admit
// only the fixed scratch orientation. Every other pass, including an
// orientation aliasing any state or input, retains the original loop.
inline bool layer(const void* context,Word mxcsr,Compose compose) {
    static const bool bypass=std::getenv("HALO2_REFERENCE_FRAME_CODEC_ROTATIONS")!=nullptr;
    if(bypass || !compose)return false;
    const auto& owner=*static_cast<const Owner*>(context);
    constexpr std::array outputs{Range{cursor,16},Range{scratch,16},Range{orientation,16}};
    const Inputs inputs{owner.memory,outputs};
    std::array<Word,20> channel;
    if(!inputs.load(state,channel) || channel[3]!=1 || channel[19]!=orientation ||
       (channel[13]!=0x296450u && channel[13]!=0x296680u))return false;
    if(!owner.admits(outputs))return owner.refuse();
    std::array<std::uint8_t,3> flags;
    for(Word i=0;i<3u;++i)
        if(!inputs.load(channel[16+i],flags[i]) || (flags[i]&1u)!=Word(i==0))return owner.refuse();
    Rotation rotation{};
    rotation.mxcsr=mxcsr;
    rotation.interpolate=channel[13]==0x296450u;
    rotation.fraction=channel[7];
    const auto data=std::uint64_t(channel[12]);
    // Both decoders load the track stride even for track zero.
    Word stride;
    if(!inputs.load(data+0x14u,stride) ||
       !inputs.load(data+0x20u+8ull*channel[5],rotation.current) ||
       (rotation.interpolate && !inputs.load(data+0x20u+8ull*channel[6],rotation.next)))return owner.refuse();
    if(!Inputs{owner.memory,{}}.load(orientation,rotation.base))return owner.refuse();
    const auto publish=[&](Window& writes) {
        if(!writes)return owner.refuse();
        const auto result=compose(rotation);
        if(!writes.store_words(cursor,std::array{0u,0u,0u,scratch}) ||
           !writes.store(scratch,std::as_bytes(std::span(result.decoded))) ||
           !writes.store(orientation,std::as_bytes(std::span(result.orientation))) ||
           !writes.store_words(cursor,std::array{1u}) ||
           !writes.store_words(cursor+12u,std::array{scratch}) ||
           !writes.store_words(cursor+12u,std::array{scratch}))std::terminate();
        if(owner.placement)Fields::record_direct(owner.memory,writes.writes());
        owner.record(writes,&Counts::rotations);
        return true;
    };
    if(owner.placement) {
        Window writes(owner.memory,outputs,owner.serial,std::array{owner.receipts,owner.journal},
                      Window::WithinCall{*owner.placement},owner.journal);
        return publish(writes);
    }
    Window writes(owner.memory,outputs,owner.serial,std::array{owner.receipts},Window::PinPhysicalPages{});
    return publish(writes);
}

class Scope {
    const Provider* prior=Provider::current;
    Owner owner;
    Provider local{&owner.memory,native_frame_nodes::Provider::current,&owner,initialize,select,layer};
public:
    explicit Scope(Owner current):owner(current) {
        Provider::current=!prior && !reference() && (local.placement?
            (owner.placement && local.placement->memory==&owner.memory):!owner.placement)?&local:nullptr;
    }
    ~Scope(){Provider::current=prior;}
    Scope(const Scope&)=delete;
    Scope& operator=(const Scope&)=delete;
};
} // namespace halo2::native_frame_codec
