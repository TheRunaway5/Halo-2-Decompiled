#pragma once
// Boundary adapter for the action candidates, 1AE7F0
// (native_tu15_action_candidates_systems.hpp). Its callers and the children
// keep the original ABI, which the adapter owns: seven arguments on the
// stack, EAX the count (RET 1C); 0xF0 bytes of frame with EBX, EBP, ESI and
// EDI saved below them, read from the ESP each child left; 1AEA30 (EAX, ECX,
// EDX and ESI; five pushed, RET 14) and 1AECE0 (EDI the scorer; one pushed,
// RET 4) direct, BAD60 (EBX the lookup record, CL 0; three pushed, RET C)
// through the unit's dispatch, every register each returns coming back.
// XMM0 holds what the original's scalar moves and product leave in it. Each
// access publishes its original instruction.
// HALO2_REFERENCE_ACTION_CANDIDATES=1 restores the translated body.
// HALO2_VERIFY_ACTION_CANDIDATES=1 records the native run and replays the
// unmodified translated body against it, as in native_tu15_object_tick.hpp.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/units/native_tu15_action_candidates_systems.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"

namespace halo2::native_action_candidates_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic=halo2::native_action_candidates;
using Access=logic::action_candidates::Access;
using Kept=logic::action_candidates::Kept;
inline bool reference_mode(){static const bool v=flag("HALO2_REFERENCE_ACTION_CANDIDATES");return v;}
inline bool verify_mode(){static const bool v=flag("HALO2_VERIFY_ACTION_CANDIDATES");return v;}
enum Branch : unsigned {scaled, unit_kept, entries, found_entry, entry_kept, branch_count};
inline std::atomic<std::uint64_t> &coverage(){static std::atomic<std::uint64_t> v{0};return v;}
inline VerifySummary &summary(){static VerifySummary v{"Action candidates"};return v;}
inline std::uint32_t sx16(std::uint32_t v){return std::uint32_t(std::int32_t(std::int16_t(v)));}
inline __m128 lane0(std::uint32_t bits){return _mm_castsi128_ps(_mm_cvtsi32_si128(int(bits)));}
inline constexpr std::uint32_t sites[]{0x1ae7f6u,0x1ae7fcu,0x1ae7ffu,0x1ae809u,0x1ae81au,0x1ae81eu,0x1ae827u,0x1ae830u,0x1ae834u,0x1ae83au,
    0x1ae846u,0x1ae851u,0x1ae85bu,0x1ae85fu,0x1ae86du,0x1ae872u,0x1ae878u,0x1ae87du,0x1ae883u,0x1ae88fu,0x1ae896u,0x1ae89du,0x1ae8adu,
    0x1ae8c9u,0x1ae8cdu,0x1ae8dfu,0x1ae8e6u,0x1ae8eau,0x1ae8f6u,0x1ae904u,0x1ae908u,0x1ae90fu,0x1ae913u,0x1ae920u,0x1ae924u,0x1ae932u,
    0x1ae936u,0x1ae939u,0x1ae93du,0x1ae95cu,0x1ae985u,0x1ae98cu,0x1ae995u,0x1ae99eu,0x1ae9b4u,0x1ae9b9u,0x1ae9bfu,0x1ae9c7u,0x1ae9d5u,
    0x1ae9d5u,0x1ae9dfu,0x1ae9e3u,0x1ae9eau,0x1ae9eeu,0x1ae9f2u,0x1ae9f8u,0x1aea02u};
static_assert(sizeof(sites)/sizeof(sites[0])==unsigned(Access::total_load)+1u);
inline constexpr std::uint32_t entry_passes[]{0x1ae993u,0x1ae994u,0x1ae9a5u,0x1ae9a6u};
template<class State,class Fill,class Score,class Dispatch> struct Adapter : Port<State> {
    Fill &fill;Score &score;Dispatch &dispatch;
    std::uint32_t depth{};      // bytes pushed below the saved registers (negative before them)
    unsigned passes{};
    std::uint32_t exit{};
    Adapter(State &s,std::uint32_t *c,Trace<State> *t,Fill &f,Score &sc,Dispatch &d):Port<State>(s,c,t,{}),fill(f),score(sc),dispatch(d){}
    std::uint32_t local(std::uint32_t offset)const{return this->gp[esp]+depth+offset;}
    std::uint32_t top()const{return this->gp[esp];}
    void put(std::uint32_t pc,std::uint32_t v){this->push(pc,v);depth+=4u;}
    void refresh(Kept &kept){kept={this->gp[ebx],this->gp[ebp],this->gp[esi],this->gp[edi]};}
    std::uint32_t instruction(Access a,std::uint32_t){return sites[unsigned(a)];}
    void loaded(Access a,std::uint32_t,std::uint32_t v) {
        auto &gp=this->gp;auto &x=this->s.xmm;
        using enum Access;
        switch(a) {
        case headers_load:case tag_load:case definition_again:case context_load:case instances_again:case candidates_again:case count_loop:
        case second_loop:case context_loop:case count_next:case scales_load:gp[ecx]=v;break;
        case datums_load:case definition_load:case flags_load:case second_load:case scale_load:case entry_count:case offset_load:
        case first_loop:case index_loop:case offset_next:case definition_next:gp[edx]=v;break;
        case one_load:case scale_override:case weight_load:x[0]=lane0(v);break;                          // MOVSS XMM0
        case unit_argument:gp[ebp]=v;break;
        case object_load:case tag_again:case game_load:case candidates_load:case first_load:case definition_reload:case actions_load:
        case actions_definition:case definition_loop:case kind_load:case index_next:case total_load:gp[eax]=v;break;
        case instances_load:gp[esi]=v;break;
        case type_load:set_low_byte(gp[ecx],v);break;
        case count_load:gp[ebx]=v;break;
        case scorer_load:case entries_load:case scorer_loop:gp[edi]=v;break;
        default:break;
        }
    }
    void stored(Access,std::uint32_t,std::uint32_t){}
    void framing(){this->gp[esp]=this->flags.minus(this->gp[esp],logic::local::size,4);depth=0u-16u;}   // SUB ESP,F0
    void saving(unsigned n) {
        auto &gp=this->gp;
        if(n==0u){this->push(0x1ae807u,gp[ebx]);this->push(0x1ae808u,gp[ebp]);depth=0u-8u;}               // PUSH EBX; PUSH EBP
        else if(n==1u){this->push(0x1ae826u,gp[esi]);depth=0u-4u;}                                         // PUSH ESI
        else{this->push(0x1ae845u,gp[edi]);depth=0u;}                                                       // PUSH EDI
    }
    std::uint32_t indexed(std::uint32_t handle) {                                                       // MOV EAX,EBP; AND EAX,FFFF; LEA EAX,[EAX+EAX*2]
        const auto index=this->flags.logic(handle&logic::handle_mask,4);
        this->gp[eax]=3u*index;
        return index;
    }
    std::uint32_t masked(std::uint32_t tag){return this->gp[ecx]=this->flags.logic(tag&logic::handle_mask,4);}   // AND ECX,FFFF
    std::uint32_t shifted(std::uint32_t index){static_assert((1u<<4)==logic::tag_size);return this->gp[ecx]=this->flags.shift(index,4u,4);}   // SHL ECX,4
    std::uint32_t type_bit(std::uint32_t type){return this->gp[edx]=this->flags.shift(1u,type&0xffu,4);}   // MOV EDX,1; SHL EDX,CL
    bool typed_tested(std::uint32_t bit){this->flags.logic(bit&logic::typed_mask&0xffu,1);return bit&logic::typed_mask;}   // TEST DL,3
    std::uint32_t tag_offset(std::uint32_t tag) {                                                       // AND EAX,FFFF; SHL EAX,4
        auto &fl=this->flags;
        return this->gp[eax]=fl.shift(fl.logic(tag&logic::handle_mask,4),4u,4);
    }
    bool scaled_tested(std::uint32_t flags_value) {                                                      // SHR EDX,13; TEST DL,1
        auto &gp=this->gp;
        gp[edx]=this->flags.right(flags_value,logic::definition::scaled_bit,4,false);
        this->flags.logic(gp[edx]&1u,1);
        if(gp[edx]&1u)this->reached(Branch::scaled);
        return gp[edx]&1u;
    }
    bool room(std::uint32_t count){this->compare32(count,logic::most);return std::int32_t(count)<std::int32_t(logic::most);}   // CMP EBX,40
    std::uint32_t candidate(std::uint32_t count,std::uint32_t candidates,std::uint32_t second) {        // LEA ESI,[EBX+EBX*2]; PUSH EDX; SHL ESI,5; ADD ESI,EAX
        auto &gp=this->gp;auto &fl=this->flags;
        put(0x1ae8a7u,second);
        static_assert((3u<<5)==logic::candidate_size);
        return gp[esi]=fl.plus(fl.shift(3u*count,5u,4),candidates,4);
    }
    void unit_arguments(std::uint32_t first,std::uint32_t context) {                                    // PUSH EAX; PUSH 0; PUSH -1; PUSH ECX; XOR EAX,EAX; XOR ECX,ECX; MOV EDX,EBP
        auto &gp=this->gp;
        put(0x1ae8b4u,first);put(0x1ae8b5u,0u);put(0x1ae8b7u,logic::none);put(0x1ae8b9u,context);
        gp[eax]=this->flags.logic(0u,4);gp[ecx]=this->flags.logic(0u,4);gp[edx]=gp[ebp];
    }
    bool filled_unit(Kept &kept) {                                                                       // CALL 1AEA30; TEST AL,AL
        auto &gp=this->gp;
        this->call(0x1ae8c0u,0x1ae8c5u,0x1aea30u,fill);depth-=0x14u;
        refresh(kept);
        this->test8(gp[eax]);
        return gp[eax]&0xffu;
    }
    bool kept_scored(std::uint32_t scale,Kept &kept) {                                                   // PUSH EDX; CALL 1AECE0; TEST AL,AL
        auto &gp=this->gp;
        put(0x1ae8d4u,scale);
        this->call(0x1ae8d5u,0x1ae8dau,0x1aece0u,score);depth-=4u;
        refresh(kept);
        this->test8(gp[eax]);
        if(gp[eax]&0xffu)this->reached(Branch::unit_kept);
        return gp[eax]&0xffu;
    }
    std::uint32_t counted(std::uint32_t count){return this->gp[ebx]=this->flags.increment(count,4,false);}   // INC EBX
    void compared(std::uint32_t a,std::uint32_t b){this->compare32(a,b);}
    void entries_compared(std::uint32_t count) {                                                         // XOR ECX,ECX; CMP EDX,ECX
        this->gp[ecx]=this->flags.logic(0u,4);this->compare32(count,0u);
        if(std::int32_t(count)>0)this->reached(Branch::entries);
    }
    void candidate_index(std::uint32_t count){this->gp[esi]=3u*count;}                                  // LEA ESI,[EBX+EBX*2]
    std::uint32_t candidate_address(std::uint32_t candidates) {                                          // SHL ESI,5; ADD ESI,ECX
        auto &gp=this->gp;auto &fl=this->flags;
        return gp[esi]=fl.plus(fl.shift(gp[esi],5u,4),candidates,4);
    }
    std::uint32_t entry(std::uint32_t entries,std::uint32_t offset){return this->gp[edi]=this->flags.plus(entries,offset,4);}   // ADD EDI,EDX
    std::uint32_t looked_up(std::uint32_t kind,Kept &kept) {                                             // PUSH 2, EAX, EBP; XOR CL,CL; LEA EBX,[ESP+2C]; CALL BAD60; MOVSX EAX,AX; TEST EAX,EAX
        auto &gp=this->gp;
        put(0x1ae942u,logic::lookup_kind);put(0x1ae944u,kind);put(0x1ae945u,kept.unit);
        set_low_byte(gp[ecx],this->flags.logic(0u,1));gp[ebx]=local(logic::local::lookup);
        auto child=[&](State &v){dispatch(v,0xbad60u,0x1ae94cu);};
        this->call(0x1ae94cu,0x1ae951u,0xbad60u,child);depth-=12u;
        refresh(kept);
        gp[eax]=sx16(gp[eax]);this->test32(gp[eax]);
        return gp[eax];
    }
    std::uint32_t found(std::uint32_t result) {                                                          // XOR EDX,EDX; CMP EAX,2; SETNZ DL; LEA EAX,[ESP+90]; DEC EDX; AND EAX,EDX
        auto &gp=this->gp;auto &fl=this->flags;
        gp[edx]=fl.logic(0u,4);this->compare32(result,logic::found_kind);
        set_low_byte(gp[edx],fl.zf?0u:1u);
        gp[eax]=local(logic::local::found);gp[edx]=fl.increment(gp[edx],4,true);
        return gp[eax]=fl.logic(gp[eax]&gp[edx],4);
    }
    bool room_compared(std::uint32_t count) {                                                            // CMP ECX,40
        this->compare32(count,logic::most);
        if(std::int32_t(count)<std::int32_t(logic::most))this->reached(Branch::found_entry);
        return std::int32_t(count)<std::int32_t(logic::most);
    }
    void found_part(std::uint32_t found_address) {                                                       // TEST EAX,EAX; ADD EAX,38 / XOR EAX,EAX
        auto &gp=this->gp;
        this->test32(found_address);
        gp[eax]=found_address?this->flags.plus(found_address,logic::local::found_part,4):this->flags.logic(0u,4);
    }
    void pass(std::uint32_t v){put(entry_passes[passes++],v);}                                          // PUSH ECX/EDX (as loaded)
    void work_passed(){this->gp[ecx]=local(logic::local::work);put(0x1ae99du,this->gp[ecx]);}           // LEA ECX,[ESP+60]; PUSH ECX
    bool filled_entry(Kept &kept) {                                                                      // MOV ECX,EDI; MOV EDX,EBP; CALL 1AEA30; TEST AL,AL
        auto &gp=this->gp;
        passes=0u;
        gp[ecx]=kept.held;gp[edx]=kept.unit;
        this->call(0x1ae9abu,0x1ae9b0u,0x1aea30u,fill);depth-=0x14u;
        refresh(kept);
        this->test8(gp[eax]);
        return gp[eax]&0xffu;
    }
    void weight_room(){put(0x1ae9c6u,this->gp[ecx]);}                                                   // PUSH ECX
    std::uint32_t weighted(std::uint32_t product){this->s.xmm[0]=_mm_move_ss(this->s.xmm[0],lane0(product));return product;}   // MULSS XMM0,[ESP+1C]
    bool entry_scored(Kept &kept) {                                                                      // CALL 1AECE0; TEST AL,AL
        auto &gp=this->gp;
        this->call(0x1ae9ccu,0x1ae9d1u,0x1aece0u,score);depth-=4u;
        refresh(kept);
        this->test8(gp[eax]);
        if(gp[eax]&0xffu)this->reached(Branch::entry_kept);
        return gp[eax]&0xffu;
    }
    std::uint32_t incremented(std::uint32_t v){return this->flags.increment(v,4,false);}                // INC [ESP+118]
    std::uint32_t advanced(std::uint32_t candidate_address){return this->gp[esi]=this->flags.plus(candidate_address,logic::candidate_size,4);}   // ADD ESI,60
    std::uint32_t offset_advanced(std::uint32_t offset){return this->gp[edx]=this->flags.plus(offset,logic::entry::size,4);}   // ADD EDX,1C
    std::uint32_t index_advanced(std::uint32_t index,std::uint32_t count) {                              // INC EAX; CMP EAX,ECX
        auto &gp=this->gp;
        gp[eax]=this->flags.increment(index,4,false);this->compare32(gp[eax],count);
        return gp[eax];
    }
    void restoring(bool counted_in_memory) {
        auto &gp=this->gp;
        if(counted_in_memory) {                                                                          // POP EDI; POP ESI; POP EBP; POP EBX
            gp[edi]=this->pop(0x1aea09u);gp[esi]=this->pop(0x1aea0au);gp[ebp]=this->pop(0x1aea0bu);gp[ebx]=this->pop(0x1aea0cu);
            exit=0x1aea13u;
        } else {                                                                                         // POP EDI; POP ESI; POP EBP; MOV EAX,EBX; POP EBX
            gp[edi]=this->pop(0x1aea16u);gp[esi]=this->pop(0x1aea17u);gp[ebp]=this->pop(0x1aea18u);gp[eax]=gp[ebx];
            gp[ebx]=this->pop(0x1aea1bu);exit=0x1aea22u;
        }
        gp[esp]=this->flags.plus(gp[esp],logic::local::size,4);                                         // ADD ESP,F0
    }
    void run() {
        auto &gp=this->gp;
        Memory<Adapter> memory{*this};
        logic::action_candidates::gather(memory,*this,Kept{gp[ebx],gp[ebp],gp[esi],gp[edi]});
        this->ret(exit,0x1cu);this->publish(exit);
    }
};
template<class State,class Reference,class Fill,class Score,class Dispatch> bool bridge(State &s,Reference reference,Fill fill,Score score,Dispatch dispatch) {
    return run_owner(s,0x1ae7f0u,0x1aea22u,reference_mode(),verify_mode(),coverage(),summary(),reference,
        [&](State &v,std::uint32_t *c,Trace<State> *t){return Adapter<State,Fill,Score,Dispatch>(v,c,t,fill,score,dispatch);});
}

template<bool LiteralCallbacks, class State, class Fill, class Score, class Dispatch>
void run_native(State &state, Fill fill, Score score, Dispatch dispatch) {
    using namespace logic;
    Port<State, true, LiteralCallbacks> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &flags = p.flags;
    auto &radius = state.xmm[0];
    const auto radius_bits = [&] { return std::uint32_t(_mm_cvtsi128_si32(_mm_castps_si128(radius))); };

    // The saved-register pushes are interleaved with the initial lookups.
    p.at(0x1ae7f0u); g[esp] = flags.minus(g[esp], local::size, 4);
    g[ecx] = p.read(0x1ae7f6u, globals::object_headers, 4);
    g[edx] = p.read(0x1ae7fcu, g[ecx] + datum_data, 4);
    radius = lane0(p.read(0x1ae7ffu, globals::one, 4));
    p.push(0x1ae807u, g[ebx]);
    p.push(0x1ae808u, g[ebp]);
    g[ebp] = p.read(0x1ae809u, g[esp] + argument::unit - 8u, 4);
    p.at(0x1ae810u); g[eax] = g[ebp];
    p.at(0x1ae812u); g[eax] = flags.logic(g[eax] & handle_mask, 4);
    p.at(0x1ae817u); g[eax] *= 3u;
    g[eax] = p.read(0x1ae81au, g[edx] + 4u * g[eax] + header_address, 4);
    g[ecx] = p.read(0x1ae81eu, g[eax] + object::tag, 4);
    p.at(0x1ae820u); g[ecx] = flags.logic(g[ecx] & handle_mask, 4);
    p.push(0x1ae826u, g[esi]);
    g[esi] = p.read(0x1ae827u, globals::tag_instances, 4);
    p.at(0x1ae82du); g[ecx] = flags.shift(g[ecx], 4u, 4);
    g[edx] = p.read(0x1ae830u, g[esi] + g[ecx] + tag_data, 4);
    set_low_byte(g[ecx], p.read(0x1ae834u, g[eax] + object::type, 1));
    p.store(0x1ae83au, g[esp] + local::definition - 4u, 4, g[edx]);
    p.at(0x1ae83eu); g[edx] = 1u;
    p.at(0x1ae843u); g[edx] = flags.shift(g[edx], g[ecx] & 0xffu, 4);
    p.push(0x1ae845u, g[edi]);
    p.store(0x1ae846u, g[esp] + local::scale, 4, radius_bits());
    p.at(0x1ae84cu); p.test8(g[edx] & typed_mask);
    p.at(0x1ae84fu);
    if (!flags.zf) {
        g[eax] = p.read(0x1ae851u, g[eax] + object::tag, 4);
        p.at(0x1ae853u); g[eax] = flags.logic(g[eax] & handle_mask, 4);
        p.at(0x1ae858u); g[eax] = flags.shift(g[eax], 4u, 4);
        g[ecx] = p.read(0x1ae85bu, g[esi] + g[eax] + tag_data, 4);
        g[edx] = p.read(0x1ae85fu, g[ecx] + definition::flags, 4);
        p.at(0x1ae865u); g[edx] = flags.right(g[edx], definition::scaled_bit, 4, false);
        p.at(0x1ae868u); p.test8(g[edx] & 1u);
        p.at(0x1ae86bu);
        if (!flags.zf) {
            g[eax] = p.read(0x1ae86du, globals::game, 4);
            g[ecx] = p.read(0x1ae872u, g[eax] + game::scales, 4);
            radius = lane0(p.read(0x1ae878u, g[ecx] + game::scale, 4));
            p.store(0x1ae87du, g[esp] + local::scale, 4, radius_bits());
        }
    }

    // Fill and score the candidate for the unit itself.
    g[ebx] = p.read(0x1ae883u, g[esp] + argument::count, 4);
    p.at(0x1ae88au); p.compare32(g[ebx], most);
    p.at(0x1ae88du);
    if (flags.sf != flags.of) {
        g[eax] = p.read(0x1ae88fu, g[esp] + argument::candidates, 4);
        g[edx] = p.read(0x1ae896u, g[esp] + argument::second, 4);
        g[ecx] = p.read(0x1ae89du, g[esp] + argument::context, 4);
        p.at(0x1ae8a4u); g[esi] = g[ebx] * 3u;
        p.push(0x1ae8a7u, g[edx]);
        p.at(0x1ae8a8u); g[esi] = flags.shift(g[esi], 5u, 4);
        p.at(0x1ae8abu); g[esi] = flags.plus(g[esi], g[eax], 4);
        g[eax] = p.read(0x1ae8adu, g[esp] + argument::first + 4u, 4);
        p.push(0x1ae8b4u, g[eax]);
        p.push(0x1ae8b5u, 0u);
        p.push(0x1ae8b7u, none);
        p.push(0x1ae8b9u, g[ecx]);
        p.at(0x1ae8bau); g[eax] = flags.logic(0u, 4);
        p.at(0x1ae8bcu); g[ecx] = flags.logic(0u, 4);
        p.at(0x1ae8beu); g[edx] = g[ebp];
        p.call(0x1ae8c0u, 0x1ae8c5u, 0x1aea30u, fill);
        p.at(0x1ae8c5u); p.test8(g[eax]);
        p.at(0x1ae8c7u);
        if (!flags.zf) {
            g[edx] = p.read(0x1ae8c9u, g[esp] + local::scale, 4);
            g[edi] = p.read(0x1ae8cdu, g[esp] + argument::scorer, 4);
            p.push(0x1ae8d4u, g[edx]);
            p.call(0x1ae8d5u, 0x1ae8dau, 0x1aece0u, score);
            p.at(0x1ae8dau); p.test8(g[eax]);
            p.at(0x1ae8dcu);
            if (!flags.zf) {
                p.at(0x1ae8deu); g[ebx] = flags.increment(g[ebx], 4, false);
                p.store(0x1ae8dfu, g[esp] + argument::count, 4, g[ebx]);
            }
        }
    }

    const auto finish_without_entries = [&] {
        g[edi] = p.pop(0x1aea16u);
        g[esi] = p.pop(0x1aea17u);
        g[ebp] = p.pop(0x1aea18u);
        p.at(0x1aea19u); g[eax] = g[ebx];
        g[ebx] = p.pop(0x1aea1bu);
        p.at(0x1aea1cu); g[esp] = flags.plus(g[esp], local::size, 4);
        p.ret(0x1aea22u, 28u);
    };
    g[eax] = p.read(0x1ae8e6u, g[esp] + local::definition, 4);
    g[eax] = p.read(0x1ae8eau, g[eax] + definition::actions, 4);
    p.at(0x1ae8edu); p.compare32(g[eax], none);
    p.at(0x1ae8f0u);
    if (flags.zf) {
        finish_without_entries();
        return;
    }
    g[ecx] = p.read(0x1ae8f6u, globals::tag_instances, 4);
    p.at(0x1ae8fcu); g[eax] = flags.logic(g[eax] & handle_mask, 4);
    p.at(0x1ae901u); g[eax] = flags.shift(g[eax], 4u, 4);
    g[eax] = p.read(0x1ae904u, g[ecx] + g[eax] + tag_data, 4);
    g[edx] = p.read(0x1ae908u, g[eax] + definition::count, 4);
    p.at(0x1ae90bu); g[ecx] = flags.logic(0u, 4);
    p.at(0x1ae90du); p.compare32(g[edx], g[ecx]);
    p.store(0x1ae90fu, g[esp] + local::definition, 4, g[eax]);
    p.store(0x1ae913u, g[esp] + local::index, 4, g[ecx]);
    p.at(0x1ae917u);
    if (flags.zf || flags.sf != flags.of) {
        finish_without_entries();
        return;
    }
    p.at(0x1ae91du); g[esi] = g[ebx] * 3u;
    p.store(0x1ae920u, g[esp] + local::offset, 4, g[ecx]);
    g[ecx] = p.read(0x1ae924u, g[esp] + argument::candidates, 4);
    p.at(0x1ae92bu); g[esi] = flags.shift(g[esi], 5u, 4);
    p.at(0x1ae92eu); g[esi] = flags.plus(g[esi], g[ecx], 4);
    p.at(0x1ae930u);

    const auto append_entry = [&] {
        g[ecx] = p.read(0x1ae95cu, g[esp] + argument::count, 4);
        p.at(0x1ae963u); g[edx] = flags.logic(0u, 4);
        p.at(0x1ae965u); p.compare32(g[eax], found_kind);
        p.at(0x1ae968u); set_low_byte(g[edx], !flags.zf);
        p.at(0x1ae96bu); g[eax] = g[esp] + local::found;
        p.at(0x1ae972u); g[edx] = flags.increment(g[edx], 4, true);
        p.at(0x1ae973u); g[eax] = flags.logic(g[eax] & g[edx], 4);
        p.at(0x1ae975u); p.compare32(g[ecx], most);
        p.at(0x1ae978u);
        if (flags.sf == flags.of) return;
        p.at(0x1ae97au); p.test32(g[eax]);
        p.at(0x1ae97cu);
        if (flags.zf) {
            p.at(0x1ae983u); g[eax] = flags.logic(0u, 4);
        } else {
            p.at(0x1ae97eu); g[eax] = flags.plus(g[eax], local::found_part, 4);
            p.at(0x1ae981u);
        }
        g[ecx] = p.read(0x1ae985u, g[esp] + argument::second, 4);
        g[edx] = p.read(0x1ae98cu, g[esp] + argument::first, 4);
        p.push(0x1ae993u, g[ecx]);
        p.push(0x1ae994u, g[edx]);
        g[edx] = p.read(0x1ae995u, g[esp] + local::index + 8u, 4);
        p.at(0x1ae999u); g[ecx] = g[esp] + local::work + 8u;
        p.push(0x1ae99du, g[ecx]);
        g[ecx] = p.read(0x1ae99eu, g[esp] + argument::context + 12u, 4);
        p.push(0x1ae9a5u, g[edx]);
        p.push(0x1ae9a6u, g[ecx]);
        p.at(0x1ae9a7u); g[ecx] = g[edi];
        p.at(0x1ae9a9u); g[edx] = g[ebp];
        p.call(0x1ae9abu, 0x1ae9b0u, 0x1aea30u, fill);
        p.at(0x1ae9b0u); p.test8(g[eax]);
        p.at(0x1ae9b2u);
        if (flags.zf) return;
        radius = lane0(p.read(0x1ae9b4u, g[edi] + entry::weight, 4));
        const auto scale = p.read(0x1ae9b9u, g[esp] + local::scale, 4);
        radius = native_tu15_leaves::ordered_mul_ss(radius, lane0(scale));
        g[edi] = p.read(0x1ae9bfu, g[esp] + argument::scorer, 4);
        p.push(0x1ae9c6u, g[ecx]);
        p.store(0x1ae9c7u, g[esp], 4, radius_bits());
        p.call(0x1ae9ccu, 0x1ae9d1u, 0x1aece0u, score);
        p.at(0x1ae9d1u); p.test8(g[eax]);
        p.at(0x1ae9d3u);
        if (flags.zf) return;

        p.at(0x1ae9d5u);
        const auto count_address = g[esp] + argument::count;
        const auto count = physics_step_detail::r(state.memory, count_address, 4);
        physics_step_detail::w(state.memory, state.observe, 0x1ae9d5u, count_address, 4,
            flags.increment(count, 4, false));
        p.at(0x1ae9dcu); g[esi] = flags.plus(g[esi], candidate_size, 4);
    };

    // The first iteration receives the definition in EAX. The back edge
    // reloads it from the frame, since a child may have changed the register.
    for (;;) {
        g[edi] = p.read(0x1ae936u, g[eax] + definition::entries, 4);
        g[edx] = p.read(0x1ae939u, g[esp] + local::offset, 4);
        g[eax] = p.read(0x1ae93du, g[edi] + g[edx] + entry::kind, 4);
        p.at(0x1ae940u); g[edi] = flags.plus(g[edi], g[edx], 4);
        p.push(0x1ae942u, lookup_kind);
        p.push(0x1ae944u, g[eax]);
        p.push(0x1ae945u, g[ebp]);
        p.at(0x1ae946u); set_low_byte(g[ecx], flags.logic(0u, 1));
        p.at(0x1ae948u); g[ebx] = g[esp] + local::lookup + 12u;
        p.call_routed(dispatch, 0x1ae94cu, 0x1ae951u, 0xbad60u);
        p.at(0x1ae951u); g[eax] = sx16(g[eax]);
        p.at(0x1ae954u); p.test32(g[eax]);
        p.at(0x1ae956u);
        if (!flags.zf) append_entry();

        g[edx] = p.read(0x1ae9dfu, g[esp] + local::offset, 4);
        g[eax] = p.read(0x1ae9e3u, g[esp] + local::index, 4);
        p.at(0x1ae9e7u); g[edx] = flags.plus(g[edx], entry::size, 4);
        p.store(0x1ae9eau, g[esp] + local::offset, 4, g[edx]);
        g[edx] = p.read(0x1ae9eeu, g[esp] + local::definition, 4);
        g[ecx] = p.read(0x1ae9f2u, g[edx] + definition::count, 4);
        p.at(0x1ae9f5u); g[eax] = flags.increment(g[eax], 4, false);
        p.at(0x1ae9f6u); p.compare32(g[eax], g[ecx]);
        p.store(0x1ae9f8u, g[esp] + local::index, 4, g[eax]);
        p.at(0x1ae9fcu);
        if (flags.sf == flags.of) break;
        g[eax] = p.read(0x1ae932u, g[esp] + local::definition, 4);
    }
    g[eax] = p.read(0x1aea02u, g[esp] + argument::count, 4);
    g[edi] = p.pop(0x1aea09u);
    g[esi] = p.pop(0x1aea0au);
    g[ebp] = p.pop(0x1aea0bu);
    g[ebx] = p.pop(0x1aea0cu);
    p.at(0x1aea0du); g[esp] = flags.plus(g[esp], local::size, 4);
    p.ret(0x1aea13u, 28u);
}
} // namespace halo2::native_action_candidates_detail
