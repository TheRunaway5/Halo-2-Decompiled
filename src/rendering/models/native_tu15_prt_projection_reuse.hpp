#pragma once
#include "rendering/models/native_tu15_prt_projection.hpp"

namespace halo2::prt_projection_detail {
// Live 23C80, order 3, 10 clusters and 4 PCA vectors. Every call retains
// its own saved registers, output addresses, stack residue and ordered writes.
// Only the arithmetic on the two literal input banks can cross frames.
class ProjectionCache {
    using Word=std::uint32_t;
    using View=std::span<const std::byte>;
    static constexpr unsigned rows=10,components=4,channels=3;
    static constexpr unsigned dots=rows*(1+components)*channels;
    static constexpr unsigned vector_bytes=9*4;
    static constexpr unsigned output_bytes=rows*(4+channels*components)*4;
    struct Entry {
        std::array<std::byte,dots*vector_bytes> source;
        std::array<std::array<std::byte,vector_bytes>,channels> lighting;
        std::array<Word,dots> sums;
        Dot9 last;
    };
    std::array<Entry,32> entries_;
    // Several instances can project the same source section in succession
    // with different transforms. Keep their candidate keys together.
    struct Key {
        Word source{},selector{};
        unsigned before{},after{};
    };
    std::array<Key,32> keys_{};
    unsigned cursor_{};
    static bool overlap(View a,View b) {
        const std::less<const std::byte*> before;
        return before(a.data(),b.data()+b.size()) && before(b.data(),a.data()+a.size());
    }
public:
    std::uint64_t hits{},builds{},source_misses{},light_misses{},flag_misses{},coefficient_misses{},flag_replays{};
    // The caller must own a callback-free write window over BOTH destinations.
    // On any failed preflight no source work has run and the ordinary helper
    // retains its full read, alias, store and fault order.
    template<class Window>
    bool try_project(const SourcePhysicsContactMemory& memory,const Caller& caller,
        Window& window,Projection& result) {
        const auto control=_mm_getcsr();
        if((control&0x1f80u)!=0x1f80u || std::endian::native!=std::endian::little ||
            caller.stack<0x54u || caller.stack>0xffffffecu)return false;
        const auto frame=caller.stack-0x54u;
        const auto descriptor=memory.try_read_view(caller.descriptor,6);
        constexpr std::array<std::uint16_t,3> shape{3,rows,components};
        if(!descriptor || std::memcmp(descriptor->data(),shape.data(),6))return false;
        const auto scratch=memory.try_write_extent(frame,0x54u);
        const auto args=memory.try_read_view(caller.stack,20);
        if(!scratch || !args || !window.covers(frame,0x54u))return false;
        std::array<Word,0x68u/4> words;
        std::memcpy(words.data()+0x58u/4,args->data()+4,16);
        const auto output=words[0x64u/4];
        const auto target=memory.try_write_extent(output,output_bytes);
        if(!target || !window.covers(output,output_bytes) || overlap(*scratch,*target))return false;
        const auto overwritten=[&](View bytes){return overlap(bytes,*scratch)||overlap(bytes,*target);};
        const auto source=memory.try_read_view(caller.source,dots*vector_bytes);
        if(!source || overwritten(*source) || overwritten(*descriptor) || overwritten(*args))return false;
        std::array<View,channels> vectors;
        for(unsigned i=0;i<channels;++i) {
            const auto v=memory.try_read_view(words[0x58u/4+i],vector_bytes);
            if(!v || overwritten(*v))return false;
            vectors[i]=*v;
        }
        // Validate every coefficient even when the resource address survives.
        Word selector;
        std::memcpy(&selector,vectors[0].data()+4,4);
        unsigned selected=cursor_;
        bool reuse=false,same_source=false,same_light=false,same_flags=false;
        for(unsigned n=0;n<keys_.size();++n) {
            const auto i=(cursor_-1u-n)&31u;
            const auto& key=keys_[i];
            if(!key.before || key.source!=caller.source)continue;
            same_source=true;
            if(key.selector!=selector)continue;
            const auto& candidate=entries_[i];
            unsigned channel=0;
            while(channel<channels && !std::memcmp(candidate.lighting[channel].data(),
                  vectors[channel].data(),vector_bytes))++channel;
            if(channel!=channels)continue;
            same_light=true;
            // With all exceptions masked, these SSE instructions only add
            // sticky flags. Never restore a bit inherited on the original
            // call unless it is present in this caller too.
            if((key.before&~63u)!=(control&~63u) || (key.before&~control))continue;
            same_flags=true;
            if(std::memcmp(candidate.source.data(),source->data(),candidate.source.size()))continue;
            selected=i;reuse=true;break;
        }
        auto& slot=entries_[selected];
        auto& key=keys_[selected];
        if(!reuse) {
            if(!same_source)++source_misses;
            else if(!same_light)++light_misses;
            else if(!same_flags)++flag_misses;
            else ++coefficient_misses;
            key={};
            std::memcpy(slot.source.data(),source->data(),slot.source.size());
            for(unsigned i=0;i<channels;++i)
                std::memcpy(slot.lighting[i].data(),vectors[i].data(),vector_bytes);
        }
        unsigned next{};
        result=project_with(caller,
            [&](unsigned offset){return Word(shape[offset/2]);},
            [&](unsigned offset){return words[offset/4];},
            [&](Word at,Word value,Word) {
                if(at-frame<0x54u)words[(at-frame)/4]=value;
                window.put(at,value);
            },
            [&](Word left,Word right) {
                const auto index=next++;
                if(reuse) {
                    // Only the final dot exports its full SIMD lanes.
                    if(index+1==dots)return slot.last;
                    return Dot9{scalar(slot.sums[index])};
                }
                const auto dot=dot9(memory,left,right);
                slot.sums[index]=bits(dot.sum);
                return dot;
            });
        if(reuse) {
            if(key.after&~control) {
                _mm_setcsr(control|(key.after&63u));
                ++flag_replays;
            }
            ++hits;
        }
        else {
            slot.last=result.last_dot;
            key={caller.source,selector,control,_mm_getcsr()};
            cursor_=(cursor_+1u)&31u;
            ++builds;
        }
        return true;
    }
};
}
