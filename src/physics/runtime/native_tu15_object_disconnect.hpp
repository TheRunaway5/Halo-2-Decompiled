#pragma once
// Boundary adapter for the object disconnect, entered at BA7E0
// (native_tu15_object_disconnect_systems.hpp). Its callers and the children
// keep the original ABI, which the adapter owns: the handle on the stack
// (RET 4); EBX, EBP, ESI and EDI saved; C0F60 gets the handle, 1, 0, 0, 0
// pushed (and pops them); 1D30F0 gets EDI the partition and the handle and
// the references pushed (and pops them); every register each returns comes
// back; EAX (the header flags byte cleared), ECX and EDX as the original
// leaves them; the flags of the last instruction that sets them. Each
// access publishes its original instruction.
// The quiet bridge remains available to the independent comparison harness.
// The configured public entry always uses the observed boundary below.
#include "physics/runtime/native_tu15_object_tick.hpp"
#include "physics/runtime/native_tu15_object_disconnect_systems.hpp"
#include "physics/runtime/native_crt_stack_store.hpp"

namespace halo2::native_object_disconnect_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
namespace logic=halo2::native_object_disconnect;

// BA870 disconnects the object's physics component before clearing its
// connected bit. The component lookup uses the original 160-byte pool row.
template<bool Literal, class State, class RemoveComponent>
void disconnect_physics(State &state, RemoveComponent remove_component) {
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    const auto push = [&](std::uint32_t pc, std::uint32_t value) {
        p.at(pc);
        native_crt_stack::push(state, pc, value);
    };
    g[ecx] = p.read(0xba870u, 0x4ecbd0u, 4u);
    g[edx] = p.read(0xba876u, g[ecx] + 0x44u, 4u);
    p.at(0xba879u); g[eax] = p.flags.logic(g[eax] & 0xffffu, 4u);
    p.at(0xba87eu); g[eax] *= 3u;
    push(0xba881u, g[esi]);
    g[esi] = p.read(0xba882u, g[edx] + g[eax] * 4u + 8u, 4u);
    g[eax] = p.read(0xba886u, g[esi] + 0xb4u, 4u);
    p.at(0xba88cu); p.flags.minus(g[eax], 0xffffffffu, 4u);
    p.at(0xba88fu);
    if (!p.flags.zf) {
        p.at(0xba891u); g[eax] = p.flags.logic(g[eax] & 0xffffu, 4u);
        p.at(0xba896u); g[ecx] = g[eax] * 5u;
        g[eax] = p.read(0xba899u, 0x52be5cu, 4u);
        g[edx] = p.read(0xba89eu, g[eax] + 0x44u, 4u);
        p.at(0xba8a1u); g[ecx] = p.flags.shift(g[ecx], 5u, 4u);
        p.at(0xba8a4u); g[ecx] = p.flags.plus(g[ecx], g[edx], 4u);
        push(0xba8a6u, 0xba8abu);
        p.enter(0x1d9510u, remove_component);
    }

    constexpr auto clear_site = 0xba8abu;
    auto result_flags = p.flags;
    const auto address = g[esi] + 0xc0u;
    const auto value = result_flags.logic(p.read(clear_site, address, 1u) & 0xbfu, 1u);
    if (state.observe) {
        const SourcePhysicsContactRecordObserver commit = [&](const auto &record) {
            p.flags = result_flags;
            state.observe(record);
        };
        physics_step_detail::w(state.memory, commit, clear_site, address, 1u, value);
    } else {
        physics_step_detail::w(state.memory, state.observe, clear_site, address, 1u, value);
        p.flags = result_flags;
    }
    g[esi] = p.pop(0xba8b2u);
    p.ret(0xba8b3u, 0u);
}

inline bool reference_mode() {
    static const bool value=[]{const auto *p=std::getenv("HALO2_REFERENCE_OBJECT_DISCONNECT");return p && *p;}();
    return value;
}
inline bool verify_mode() {
    static const bool value=[]{const auto *p=std::getenv("HALO2_VERIFY_OBJECT_DISCONNECT");return p && *p;}();
    return value;
}
enum Branch : unsigned {unmarked, marked, branch_count};
inline std::atomic<std::uint64_t> &coverage(){static std::atomic<std::uint64_t> value{0};return value;}
struct VerifySummary : native_object_tick_detail::Tally {
    std::atomic<std::uint64_t> calls{};
    ~VerifySummary() {
        if(calls)std::fprintf(stderr,"Object disconnect verify: %llu calls; %llu ordered accesses (%llu stores) identical, "
            "coverage %llx\n",(unsigned long long)calls.load(),(unsigned long long)accesses.load(),
            (unsigned long long)stores.load(),(unsigned long long)coverage().load());
    }
};
inline VerifySummary &summary(){static VerifySummary value;return value;}
template<class State,class Prepare,class Remove,bool Observed=false,bool Literal=false>
struct ObjectDisconnect : Port<State,Observed,Literal> {
    using Access=logic::object_disconnect::Access;
    using Kept=logic::object_disconnect::Kept;
    Prepare &prepare_child;
    Remove &remove_child;
    ObjectDisconnect(State &s,std::uint32_t *c,Trace<State> *t,Prepare &p,Remove &r)
        :Port<State,Observed,Literal>(s,c,t,{}),prepare_child(p),remove_child(r){}

    void push(std::uint32_t site,std::uint32_t value) {
        if constexpr(Observed) {
            this->at(site);
            native_crt_stack::push(this->s,site,value);
        } else {
            Port<State,Observed,Literal>::push(site,value);
        }
    }
    std::uint32_t load32(Access access,std::uint32_t address) {
        const auto value=this->read(instruction(access,address),address,4u);
        loaded(access,address,value);
        return value;
    }
    std::uint32_t load8(Access access,std::uint32_t address) {
        const auto value=this->read(instruction(access,address),address,1u);
        loaded(access,address,value);
        return value;
    }
    void clear32(Access access,std::uint32_t address,std::uint32_t mask) {
        const auto site=instruction(access,address);
        if constexpr(Observed) {
            this->at(site);
            const auto value=physics_step_detail::r(this->s.memory,address)&~mask;
            auto previous=this->flags;
            this->flags.logic(value,4u);
            bool committed=false;
            const auto commit=[&](const auto& record) {
                committed=true;
                this->s.observe(record);
            };
            try {
                if(this->s.observe)
                    physics_step_detail::w(this->s.memory,commit,site,address,4u,value);
                else
                    physics_step_detail::w(this->s.memory,this->s.observe,site,address,4u,value);
            } catch(...) {
                if(!committed)this->flags=previous;
                throw;
            }
        } else {
            const auto value=this->read(site,address,4u)&~mask;
            this->store(site,address,4u,value);
            this->flags.logic(value,4u);
        }
    }
    void store8(Access access,std::uint32_t address,std::uint32_t value) {
        this->store(instruction(access,address),address,1u,value);
    }
    // [ESP+C] after PUSH EBX; PUSH EBP.
    std::uint32_t argument()const{return this->gp[esp]+0xcu;}
    std::uint32_t instruction(Access a,std::uint32_t) {
        using enum Access;
        switch(a) {
        case headers:return 0xba7e0u;
        case header_datums:return 0xba7e6u;
        case handle:return 0xba7ebu;
        case object_address:return 0xba801u;
        case attachment:return 0xba810u;
        case attachment_clear:return 0xba82eu;
        case header_flags:return 0xba835u;
        case header_store:return 0xba83du;
        }
        return 0;
    }
    void loaded(Access a,std::uint32_t,std::uint32_t v) {
        auto &gp=this->gp;auto &fl=this->flags;
        using enum Access;
        switch(a) {
        case headers:gp[ecx]=v;break;
        case header_datums:gp[edx]=v;this->push(0xba7e9u,gp[ebx]);this->push(0xba7eau,gp[ebp]);break;   // PUSH EBX; PUSH EBP
        // MOV EBP,[ESP+C]; PUSH ESI; PUSH EDI; PUSH 0; PUSH 0; MOV EAX,EBP; AND EAX,FFFF; PUSH 0; LEA EAX,[EAX+EAX*2].
        case handle:gp[ebp]=v;this->push(0xba7efu,gp[esi]);this->push(0xba7f0u,gp[edi]);this->push(0xba7f1u,0u);
            this->push(0xba7f3u,0u);this->at(0xba7f5u);gp[eax]=gp[ebp];
            this->at(0xba7f7u);gp[eax]=fl.logic(gp[eax]&0xffffu,4);
            this->push(0xba7fcu,0u);this->at(0xba7feu);gp[eax]*=3u;break;
        // MOV ESI,[EDX+EAX*4+8]; PUSH 1; LEA EBX,[EDX+EAX*4]; PUSH EBP.
        case object_address:gp[esi]=v;this->push(0xba805u,1u);this->at(0xba807u);gp[ebx]=gp[edx]+4u*gp[eax];this->push(0xba80au,gp[ebp]);break;
        // MOV EAX,[ESI+4]; SHR EAX,9; TEST AL,1.
        case attachment:gp[eax]=v;this->at(0xba813u);gp[eax]=fl.right(gp[eax],logic::partition_bit,4,false);
            this->at(0xba816u);this->test8(gp[eax]&1u);break;
        // MOV AL,[EBX+2]; POP EDI; POP ESI; AND AL,BF; POP EBP.
        case header_flags:set_low_byte(gp[eax],v);gp[edi]=this->pop(0xba838u);gp[esi]=this->pop(0xba839u);
            this->at(0xba83au);set_low_byte(gp[eax],fl.logic(gp[eax]&~logic::header_connected&0xffu,1));
            gp[ebp]=this->pop(0xba83cu);break;
        default:break;
        }
    }
    // CALL C0F60.
    void prepare(Kept &kept) {
        auto &gp=this->gp;
        if constexpr(Observed) {
            push(0xba80bu,0xba810u);
            this->enter(0xc0f60u,prepare_child);
        } else {
            this->call(0xba80bu,0xba810u,0xc0f60u,prepare_child);
        }
        kept={gp[esi],gp[ebx],gp[ebp]};
    }
    // MOV EDI,partition; LEA ECX,[ESI+60]; PUSH ECX; PUSH EBP; CALL 1D30F0.
    void remove(Kept &kept,std::uint32_t partition,std::uint32_t references) {
        auto &gp=this->gp;
        if constexpr(Observed) {
            this->at(0xba818u);gp[edi]=logic::globals::marked_partition;
            this->at(0xba81du);
            if(partition==logic::globals::partition) {
                this->at(0xba81fu);gp[edi]=partition;
            }
            this->at(0xba824u);gp[ecx]=references;
            this->push(0xba827u,gp[ecx]);this->push(0xba828u,kept.handle);
            push(0xba829u,0xba82eu);
            this->enter(0x1d30f0u,remove_child);
        } else {
            gp[edi]=partition;gp[ecx]=references;this->push(0xba827u,references);this->push(0xba828u,kept.handle);
            this->call(0xba829u,0xba82eu,0x1d30f0u,remove_child);
        }
        kept={gp[esi],gp[ebx],gp[ebp]};
    }
    void run() {
        auto &gp=this->gp;
        this->reached(logic::object_disconnect::disconnect(*this,*this)?Branch::marked:Branch::unmarked);
        gp[ebx]=this->pop(0xba840u);this->ret(0xba841u,4u);this->publish(0xba841u);
    }
};
template<bool Literal,class State,class Prepare,class Remove>
void run_observed(State &s,Prepare prepare,Remove remove) {
    ObjectDisconnect<State,Prepare,Remove,true,Literal>{s,nullptr,nullptr,prepare,remove}.run();
}
template<class State,class Reference,class Prepare,class Remove> bool bridge(State &s,Reference reference,Prepare prepare,Remove remove) {
    if constexpr(requires{s.active_mmx;})if(s.active_mmx)return false;
    std::uint32_t *cursor;
    if(!native_object_tick_detail::admitted(s,0xba7e0u,0xba841u,cursor,reference_mode()))return false;
    native_object_tick_detail::execute(s,cursor,verify_mode(),coverage(),summary().calls,summary(),reference,
        [&](State &v,std::uint32_t *c,Trace<State> *t){return ObjectDisconnect<State,Prepare,Remove>(v,c,t,prepare,remove);});
    return true;
}
} // namespace halo2::native_object_disconnect_detail
