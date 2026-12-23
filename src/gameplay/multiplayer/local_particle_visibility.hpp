#pragma once

#include "halo2/cache.hpp"
#include "halo2/source_runtime_memory.hpp"
#include <array>
#include <bit>
#include <cstdint>
#include <optional>
#include <span>
#include <algorithm>
#include <vector>

namespace halo2 {

// 1770C0 uses the transparent queue for command visibility too. A native
// store of the same value is significant after the display has used that
// slot for a different particle. Preserve the union of the written prefixes
// across split views and skipped commands, including later inactive slots.
class LocalParticleCommands {
    using Word=std::uint32_t;
    Word base_{},high_{};
    bool reset_{};
    static Word word(const SourceRuntimeMemory& m,Word at) {
        return Bytes(m.view(at,4)).u32(0);
    }
public:
    static constexpr Word pool=0x4c2aa8u,capacity=0x400u,stride=0x70u;
    void completed(const SourceRuntimeMemory& command) {
        const auto base=word(command,pool),count=word(command,0x4c2aa0u);
        if(count>capacity || (count && !base) || (reset_ && base!=base_) ||
           base>UINT32_MAX-(capacity*stride-1u))
            throw FormatError("Command visibility lost its transparent queue");
        base_=base;
        high_=std::max(high_,count);
        reset_=true;
    }
    template<class Stage>
    Word publish(const SourceRuntimeMemory& command,Stage stage) {
        if(!reset_)return 0;
        if(word(command,pool)!=base_ || word(command,0x4c2aa0u)>high_)
            throw FormatError("Transparent queue changed before local publication");
        // 1E4C0 writes the record header, 176B30 callback, two-word
        // 17775E payload, and position. Other payload and padding stay
        // with the pass that last used them. Never enqueue a second draw.
        for(Word n=0;n<high_;++n) {
            const auto p=base_+n*stride;
            if(word(command,p)!=3u || word(command,p+0x20u)!=0x176b30u)
                throw FormatError("Local command queue lost a native particle record");
        }
        stage(0x4c2aa0u,command.view(0x4c2aa0u,8));
        for(Word n=0;n<high_;++n) {
            const auto p=base_+n*stride;
            stage(p,command.view(p,13));
            stage(p+0x20u,command.view(p+0x20u,12));
            stage(p+0x64u,command.view(p+0x64u,12));
        }
        const auto count=high_;
        *this={};
        return count;
    }
};

// 1776D7 and 1777B4 stamp rendered particle locations. The simulation's
// 251B83 tests drawn_frame + 1 against [4C6854]. Preserve the completed
// command's history by full datum identity before any display can mark it.
// Replay the native visibility producer once if displays skipped or sampled
// different phases. Never advance the physical render or geometry cache clock.
class LocalParticleVisibility {
    using Word = std::uint32_t;
    struct Record {Word salt{},drawn{},lod{};};
    std::vector<Record> records_;
    std::optional<Word> previous_;
    Word pool_{},data_{};
    static Word load(const SourceRuntimeMemory& memory,Word address) {
        std::array<std::byte,4> bytes;
        memory.read(address,bytes);
        return Bytes(bytes).u32(0);
    }

    struct Slots {
        Word pool{},data{},active{},limit{};
        static constexpr Word stride=0x34;
        explicit Slots(const SourceRuntimeMemory& memory) {
            pool=load(memory,0x52d71cu);
            if(!pool)return;
            const Word capacity=load(memory,pool+0x20);
            limit=load(memory,pool+0x38);
            if(capacity>65536 || limit>capacity || load(memory,pool+0x24)!=stride)
                throw FormatError("Local particle visibility lost the TU1.5 location pool");
            if(!limit)return;
            data=load(memory,pool+0x44);
            active=load(memory,pool+0x48);
            if(!data || !active || std::uint64_t(data)+stride*limit>0x100000000ull ||
               std::uint64_t(active)+4*((limit+31)/32)>0x100000000ull)
                throw FormatError("Local particle visibility lost its location storage");
        }
        template<class Visit> void each(const SourceRuntimeMemory& memory,Visit visit) const {
            for(Word base=0;base<limit;base+=32) {
                Word mask=load(memory,active+base/8);
                while(mask) {
                    const Word slot=base+std::countr_zero(mask);
                    if(slot>=limit)break;
                    mask&=mask-1;
                    const Word address=data+slot*stride;
                    const Word salt=load(memory,address)&0xffffu;
                    if(!salt)throw FormatError("Active TU1.5 particle location lost its datum identity");
                    visit(slot,address,salt);
                }
            }
        }
    };
public:
    // One display frame can contain several local views. Keep the union and
    // the last per-location results together. The packet has no borrowed
    // spans and cannot grant authority to another generation of a slot.
    class CompletedView {
        Word frame_{},count_{};
        Slots locations_;
        std::array<std::byte,64> clusters_;
        std::vector<Record> records_;
    public:
        explicit CompletedView(const SourceRuntimeMemory& display)
            :frame_(load(display,0x4c6854u)),locations_(display),records_(locations_.limit) {
            display.read(0x4d1ee0u,clusters_);
            locations_.each(display,[&](Word slot,Word address,Word salt) {
                records_[slot]={salt,load(display,address+0x30),load(display,address+0x1c)};
                ++count_;
            });
        }
        Word frame() const {return frame_;}
        // A real view calls 2B630 once even in split screen. Preflight all
        // identities and destinations before publishing any part of the view.
        template<class Stage>
        void collect(const SourceRuntimeMemory& simulation,Stage stage) const {
            if(load(simulation,0x4c6854u)+1u!=frame_)
                throw FormatError("Local particle feedback missed its display frame");
            const Slots live(simulation);
            if(live.pool!=locations_.pool || live.data!=locations_.data ||
               live.active!=locations_.active || live.limit!=locations_.limit)
                throw FormatError("Local particle feedback lost its location pool");
            Word count{};
            live.each(simulation,[&](Word slot,Word address,Word salt) {
                if(records_[slot].salt!=salt)
                    throw FormatError("Local particle feedback has a stale location datum");
                ++count;
                simulation.validate_mutable_view(address+0x30,4);
                simulation.validate_mutable_view(address+0x1c,4);
            });
            if(count!=count_)throw FormatError("Local particle feedback lost an active location");
            simulation.validate_mutable_view(0x4d1ee0u,clusters_.size());
            simulation.validate_mutable_view(0x4c6854u,4);
            const auto publish=[&](Word address,Word value) {
                if(load(simulation,address)!=value)
                    stage(address,std::as_bytes(std::span(&value,1)));
            };
            for(Word i=0;i<records_.size();++i)if(const auto& record=records_[i];record.salt) {
                const auto row=live.data+i*Slots::stride;
                publish(row+0x30,record.drawn);
                publish(row+0x1c,record.lod);
            }
            stage(0x4d1ee0u,std::span<const std::byte>(clusters_));
            publish(0x4c6854u,frame_);
        }
        void deliver(SourceRuntimeMemory& simulation) const {
            collect(simulation,[&](Word at,std::span<const std::byte> bytes){simulation.write(at,bytes);});
        }
    };

    // Unsigned subtraction is intentional across rollover, including when
    // a blocked display leaves two commands on the same physical frame.
    static constexpr Word command_stamp(Word previous,Word frame,Word drawn) {
        return frame-1u-(previous-drawn);
    }

    void capture(const SourceRuntimeMemory& memory) {
        const Slots slots(memory);
        previous_=load(memory,0x4c6854u);
        pool_=slots.pool;data_=slots.data;
        records_.assign(slots.limit,{});
        slots.each(memory,[&](Word slot,Word address,Word salt) {
            records_[slot]={salt,load(memory,address+0x30),load(memory,address+0x1c)};
        });
    }
    // True requests the real command camera and cluster traversal. A single
    // view of exactly that phase already did that work, including FP routing.
    bool prepare(SourceRuntimeMemory& memory,bool same_sample,std::uint64_t& retimed) const {
        if(!previous_)return false;
        const Word frame=load(memory,0x4c6854u);
        const Slots slots(memory);
        if(same_sample && frame-*previous_==1 && pool_==slots.pool && data_==slots.data)return false;
        if(pool_==slots.pool && data_==slots.data)slots.each(memory,[&](Word slot,Word address,Word salt) {
            if(slot>=records_.size() || records_[slot].salt!=salt)return;
            const auto& record=records_[slot];
            const auto stamp=command_stamp(*previous_,frame,record.drawn);
            if(load(memory,address+0x30)!=stamp) {
                memory.write(address+0x30,std::as_bytes(std::span(&stamp,1)));
                ++retimed;
            }
            if(load(memory,address+0x1c)!=record.lod)
                memory.write(address+0x1c,std::as_bytes(std::span(&record.lod,1)));
        });
        // 2B630..2B63A resets the union once for all local cameras.
        std::ranges::fill(memory.mutable_view(0x4d1ee0u,64),std::byte{});
        return true;
    }
};
} // namespace halo2
