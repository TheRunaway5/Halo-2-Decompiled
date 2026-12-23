#pragma once

// The World unit identifies owners by their map-pack names, while its TU1.5
// observer can report either the original sites or the relocated sites. Return
// slots and data addresses always belong to the selected TU1.5 image.
#include "physics/runtime/native_tu15_world_command_frame.hpp"
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace halo2::native_world_command {
using native_command_detail::Word;
using native_command_detail::enabled;
using physics_step_detail::r;
inline constexpr Word none=0xffffffffu;

// Actual 2001 properties and the exclusion list are contiguous, immutable
// between instruction callbacks. Only borrow a complete ordinary page for
// the scan. A guarded, fragmented or traced list retains its scalar access
// order, including a fault at the first missing word after a matching key.
struct Property { Word key,value; };
static_assert(sizeof(Property)==8);
template<class Record> struct Records {
    Word address;
    const std::byte* data{};
    template<class Frame>
    Records(Frame& frame,Word base,Word count):address(base) {
        if constexpr(std::endian::native==std::endian::little) {
            if(count && count<=4096u/sizeof(Record) && frame.ordinary())
                if(const auto* page=frame.s.memory.direct_page(base,count*sizeof(Record)))
                    data=page->bytes+(base&4095u);
        }
    }
    template<class State> Word get(State& s,Word index,Word offset=0) const {
        const Word delta=index*Word(sizeof(Record))+offset;
        if(!data)return r(s.memory,address+delta);
        Word value;
        std::memcpy(&value,data+delta,sizeof(value));
        return value;
    }
};

// 283380. The original uses zero for a missing property and -1 for an
// explicit empty datum. The two cases take different paths through the
// body and object tables. Only the low return byte is a boolean.
template<class State> void may_sweep(State& state) {
    native_command_detail::Frame<State,0x283380u,0x283446u,0x3a60u> frame{state};
    auto& [result,owner,count,matched,stack,unused,records,saved]=state.gp;
    auto& flags=state.flags;
    constexpr Word property_key=0x2001u;
    owner=frame.read(0x283380,stack+4);
    count=frame.read(0x283384,owner+0x34);
    frame.push(0x283387,matched);
    frame.at(0x283388);result=flags.logic(0,4);
    frame.at(0x28338a);flags.logic(count,4);
    frame.push(0x28338c,records);
    frame.at(0x28338d);
    bool found=false;
    if(!flags.zf && flags.sf==flags.of) {
        records=frame.read(0x28338f,owner+0x30);
        frame.at(0x283392);owner=records;
        const Records<Property> properties(frame,records,count);
        do {
            frame.at(0x283394);flags.minus(properties.get(state,result),property_key,4);
            frame.at(0x28339a);
            if(flags.zf) {
                frame.at(0x283434);owner=properties.get(state,result,offsetof(Property,value));
                frame.at(0x283438);found=true;
                break;
            }
            frame.at(0x2833a0);result=flags.increment(result,4,false);
            frame.at(0x2833a1);owner=flags.plus(owner,8,4);
            frame.at(0x2833a4);flags.minus(result,count,4);
            frame.at(0x2833a6);
        } while(flags.sf!=flags.of);
    }
    if(!found){frame.at(0x2833a8);owner=flags.logic(0,4);}
    frame.at(0x2833aa);flags.minus(owner,none,4);
    frame.at(0x2833ad);state.set(0,1,1,0);
    frame.at(0x2833af);
    if(!flags.zf) {
        // 160-byte physics bodies point at 12-byte object datum headers.
        count=frame.read(0x2833b5,0x52be5cu);
        count=frame.read(0x2833bb,count+0x44);
        frame.at(0x2833be);owner=flags.logic(owner&0xffffu,4);
        frame.at(0x2833c4);owner*=5;
        frame.at(0x2833c7);owner=flags.shift(owner,5,4);
        owner=frame.read(0x2833ca,count+owner+8);
        count=frame.read(0x2833ce,0x4ecbd0u);
        count=frame.read(0x2833d4,count+0x44);
        frame.at(0x2833d7);owner=flags.logic(owner&0xffffu,4);
        frame.at(0x2833dd);owner*=3;
        count=frame.read(0x2833e0,count+owner*4+8);
        state.set(1,frame.read(0x2833e4,count+0xc0,2),2,0);
        frame.at(0x2833eb);state.set(3,owner,1,0);
        frame.at(0x2833ed);state.set(3,flags.right(matched&255,1,1,false),1,0);
        frame.at(0x2833ef);flags.logic(result&matched&255,1);
        frame.at(0x2833f1);
        if(flags.zf) {
            frame.at(0x2833f3);state.set(1,flags.right(owner&255,2,1,false),1,0);
            frame.at(0x2833f6);flags.logic(result&owner&255,1);
            frame.at(0x2833f8);
        }
        if(!flags.zf) {
            count=frame.read(0x2833fa,count+0xb8);
            frame.at(0x283400);state.set(3,flags.logic(0,1),1,0);
            frame.at(0x283402);flags.minus(count,none,4);
            frame.at(0x283405);
            if(!flags.zf) {
                owner=frame.read(0x283407,0x51daf0u);
                records=frame.read(0x28340d,owner+0x1d80);
                frame.at(0x283413);result=flags.logic(0,4);
                frame.at(0x283415);flags.logic(records,4);
                frame.at(0x283417);
                if(!flags.zf && flags.sf==flags.of) {
                    frame.at(0x283419);owner=flags.plus(owner,0x1d00,4);
                    frame.at(0x28341f);
                    const Records<Word> excluded(frame,owner,records);
                    do {
                        frame.at(0x283420);flags.minus(excluded.get(state,result),count,4);
                        frame.at(0x283422);
                        if(flags.zf) {
                            frame.at(0x28343d);state.set(3,1,1,0);
                            break;
                        }
                        frame.at(0x283424);result=flags.increment(result,4,false);
                        frame.at(0x283425);owner=flags.plus(owner,4,4);
                        frame.at(0x283428);flags.minus(result,records,4);
                        frame.at(0x28342a);
                    } while(flags.sf!=flags.of);
                    // Exhaustion restores the saved register before SETZ.
                    if(!(matched&255u)) {
                        frame.at(0x28342c);flags.logic(matched&255,1);
                        frame.pop(0x28342e,6);
                        frame.at(0x28342f);state.set(0,flags.zf,1,0);
                        frame.pop(0x283432,3);
                        return frame.finish(0x283433,0);
                    }
                }
            }
            frame.at(0x28343f);flags.logic(matched&255,1);
            frame.at(0x283441);state.set(0,flags.zf,1,0);
        }
    }
    frame.pop(0x283444,6);
    frame.pop(0x283445,3);
    frame.finish(0x283446,0);
}

// 1496F0. A recursive drain stops at the guard. For an ordinary frame the
// pressure query normally ends the call immediately. Elevated pressure can
// escalate through three reclamation classes and three passes per class.
template<class State> struct Pressure {
    using Frame=native_command_detail::Frame<State,0x1496f0u,0x149897u,0x1390u>;
    using Child=void (*)(State&);
    using Dispatch=void (*)(State&,Word,Word,bool);
    Frame frame;
    Child level,release,rebuild;
    Dispatch dispatch;
    static constexpr Word draining=0x48b873u, releasing=0x48b872u;
    static constexpr Word previous_tick=0x486058u, active_cache=0x486070u, clock=0x51df54u;

    void invoke(Word at,Word next,Child child) {
        frame.push(at,next);
        child(frame.s);
    }
    void batch() {
        auto& [result,table,scratch,recent,stack,attempt,last,pressure]=frame.gp;
        auto& flags=frame.flags;
        table=frame.read(0x1497dd,active_cache);
        frame.at(0x1497e3);flags.logic(table,4);
        frame.at(0x1497e5);frame.s.set(3,!flags.zf,1,0);
        frame.call(0x1497e8,0x1497ed,0x1cb330u,dispatch);
        frame.store(0x1497ed,releasing,1,1);
        invoke(0x1497f4,0x1497f9,release);
        frame.at(0x1497f9);flags.logic(recent&255,1);
        frame.store(0x1497fb,releasing,1,0);
        frame.at(0x149802);
        if(!flags.zf) {
            result=frame.read(0x149804,active_cache);
            frame.at(0x149809);flags.logic(result,4);
            frame.at(0x14980b);
            if(flags.zf)invoke(0x14980d,0x149812,rebuild);
        }
        invoke(0x149812,0x149817,level);
        scratch=frame.read(0x149817,clock);
        last=frame.read(0x14981d,scratch+8);
        frame.at(0x149820);pressure=result;
        frame.store(0x149822,previous_tick,4,last);
        frame.at(0x149828);
    }
    // The three arguments include two byte flags in existing stack slots.
    // Preserve their untouched high bytes and reload after each child.
    void reclaim() {
        auto& [result,table,scratch,recent,stack,attempt,last,pressure]=frame.gp;
        auto& flags=frame.flags;
        frame.at(0x14975f);flags.minus(result,2,4);
        frame.store(0x149762,stack+0x13,1,flags.zf);
        frame.at(0x149767);flags.minus(result,1,4);
        frame.at(0x14976a);frame.s.set(0,!flags.zf && flags.sf==flags.of,1,0);
        frame.store(0x14976d,stack+0x24,1,result&255);
        frame.at(0x149771);attempt=flags.logic(0,4);
        for(;;) {
            frame.at(0x149773);flags.minus(last,none,4);
            frame.at(0x149776);
            bool current=false;
            if(!flags.zf) {
                table=frame.read(0x149778,clock);
                scratch=frame.read(0x14977e,table+8);
                frame.at(0x149781);scratch=flags.minus(scratch,last,4);
                frame.at(0x149783);flags.minus(scratch,10,4);
                frame.at(0x149786);
                current=flags.sf!=flags.of;
            }
            if(current) {
                frame.at(0x149788);frame.s.set(3,1,1,0);
                frame.at(0x14978a);
            } else {
                frame.at(0x14978c);frame.s.set(3,flags.logic(0,1),1,0);
            }
            table=frame.read(0x14978e,stack+0x24);
            last=frame.read(0x149792,stack+0x18);
            frame.store(0x149796,stack+0x1c,1,recent&255);
            result=frame.read(0x14979a,stack+0x1c);
            frame.push(0x14979e,none);
            frame.push(0x1497a0,result);
            frame.s.set(0,frame.read(0x1497a1,stack+0x1b,1),1,0);
            frame.push(0x1497a5,table);
            frame.at(0x1497a6);table=last;
            frame.call(0x1497a8,0x1497ad,0x1ccbe0u,dispatch);
            frame.at(0x1497ad);flags.logic(result&255,1);
            frame.at(0x1497af);
            if(flags.zf) {
                frame.at(0x14983b);flags.logic(last,4);
                frame.at(0x14983d);
                if(flags.zf) {
                    frame.at(0x14983f);flags.logic(recent&255,1);
                    frame.at(0x149841);
                    if(flags.zf) {
                        frame.call(0x149843,0x149848,0x1498a0u,dispatch);
                        invoke(0x149848,0x14984d,level);
                        frame.at(0x14984d);pressure=result;
                        result=frame.read(0x14984f,clock);
                        last=frame.read(0x149854,result+8);
                        frame.store(0x149857,previous_tick,4,last);
                        frame.at(0x14985d);
                        return;
                    }
                }
                break;
            }
            invoke(0x1497b5,0x1497ba,level);
            frame.at(0x1497ba);pressure=result;
            frame.at(0x1497bc);flags.minus(pressure,2,4);
            frame.at(0x1497bf);
            if(flags.sf!=flags.of)break;
            result=frame.read(0x1497c5,stack+0x20);
            frame.at(0x1497c9);attempt=flags.increment(attempt,4,false);
            frame.at(0x1497ca);result=flags.increment(result,4,false);
            frame.store(0x1497cb,stack+0x20,4,result);
            frame.at(0x1497cf);result=flags.logic(result&0x80000007u,4);
            frame.at(0x1497d4);
            if(flags.sf) {
                frame.at(0x1497d6);result=flags.increment(result,4,true);
                frame.at(0x1497d7);result=flags.logic(result|0xfffffff8u,4);
                frame.at(0x1497da);result=flags.increment(result,4,false);
            }
            frame.at(0x1497db);
            if(flags.zf)batch();
            else last=frame.read(0x14982a,previous_tick);
            frame.at(0x149830);flags.minus(attempt,50,4);
            frame.at(0x149833);
            if(!flags.zf && flags.sf==flags.of) {
                frame.at(0x149839);
                return;
            }
        }
        last=frame.read(0x14985f,previous_tick);
    }
    void run() {
        auto& [result,table,scratch,recent,stack,attempt,last,pressure]=frame.gp;
        auto& flags=frame.flags;
        frame.s.set(0,frame.read(0x1496f0,draining,1),1,0);
        frame.at(0x1496f5);stack=flags.minus(stack,0x18,4);
        frame.at(0x1496f8);flags.logic(result&255,1);
        frame.at(0x1496fa);
        if(flags.zf) {
            frame.push(0x149700,recent);
            frame.push(0x149701,attempt);
            frame.push(0x149702,last);
            frame.push(0x149703,pressure);
            invoke(0x149704,0x149709,level);
            last=frame.read(0x149709,previous_tick);
            frame.at(0x14970f);pressure=result;
            frame.store(0x149711,draining,1,1);
            frame.store(0x149718,stack+0x18,4,0);
            for(;;) {
                frame.at(0x149720);flags.minus(pressure,2,4);
                frame.at(0x149723);
                if(flags.sf!=flags.of)break;
                frame.at(0x149729);flags.minus(pressure,3,4);
                frame.store(0x14972c,stack+0x20,4,0);
                frame.at(0x149734);
                if(flags.sf==flags.of) {
                    frame.push(0x149736,1);
                    frame.call(0x149738,0x14973d,0x1cd130u,dispatch);
                    last=frame.read(0x14973d,previous_tick);
                }
                invoke(0x149743,0x149748,level);
                frame.at(0x149748);pressure=result;
                frame.at(0x14974a);result=flags.logic(0,4);
                frame.store(0x14974c,stack+0x14,4,result);
                frame.at(0x149750);
                for(;;) {
                    frame.at(0x149756);flags.minus(pressure,2,4);
                    frame.at(0x149759);
                    if(flags.sf!=flags.of)break;
                    reclaim();
                    result=frame.read(0x149865,stack+0x14);
                    frame.at(0x149869);result=flags.increment(result,4,false);
                    frame.at(0x14986a);flags.minus(result,3,4);
                    frame.store(0x14986d,stack+0x14,4,result);
                    frame.at(0x149871);
                    if(flags.sf==flags.of)break;
                    result=frame.read(0x149752,stack+0x14);
                }
                result=frame.read(0x149877,stack+0x18);
                frame.at(0x14987b);result=flags.increment(result,4,false);
                frame.at(0x14987c);flags.minus(result,3,4);
                frame.store(0x14987f,stack+0x18,4,result);
                frame.at(0x149883);
                if(flags.sf==flags.of)break;
            }
            frame.pop(0x149889,7);
            frame.pop(0x14988a,6);
            frame.pop(0x14988b,5);
            frame.store(0x14988c,draining,1,0);
            frame.pop(0x149893,3);
        }
        frame.at(0x149894);stack=flags.plus(stack,0x18,4);
        frame.finish(0x149897,0);
    }
};
}
