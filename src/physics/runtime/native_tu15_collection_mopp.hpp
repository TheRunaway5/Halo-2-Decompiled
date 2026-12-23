#pragma once
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
#include "halo2/detail/native_frame_accounting.hpp"
#endif
#include "halo2/native_tu15_mopp_aabb_traversal_kernel.hpp"
#include "physics/runtime/native_tu15_collection_exchange.hpp"

namespace halo2::native_collection_mopp {
using Word=std::uint32_t;
using Scope=native_collection_exchange::Scope;
using Progress=native_mopp_aabb_detail::Progress;
using native_collection_exchange::overlap;

inline bool reference() {
    static const bool enabled=[] {
        const auto *p=std::getenv("HALO2_REFERENCE_COLLECTION_MOPP");
        return p && *p;
    }();
    return enabled;
}

inline const std::byte *page(const SourcePhysicsContactMemory &bank,Word at,Word bytes,bool write=false) {
    const auto *p=bank.direct_page(at,bytes);
    return p && (!write || p->writable) ? p->bytes+(at&4095u) : nullptr;
}

struct Transform {
    std::array<Word,3> translation;
    Word key,quantization,property;
};
struct Bounds {
    std::array<Word,3> upper;
    Word unused;
    std::array<Word,3> lower;
};
static_assert(sizeof(Transform)==24 && sizeof(Bounds)==28);
struct Scale {
    std::array<std::uint8_t,3> delta;
    Transform transform;
    Bounds bounds;
};

// Opcodes 1..4 transform the parent AABB into the local quantized frame.
// After the first scale the input transform can be the local transform itself.
// Each component is read before its own update and never read again. Reject
// partial aliases, as well as programs or query bounds that a store could edit.
inline bool bind_scale(const SourcePhysicsContactMemory &bank,const Progress &d,
                       Word sp,const Word *cursor,Scale &q) {
    if(d.program>0xfffffffcu || d.variables>0xffffffc8u ||
       d.cache>0xffffffd4u || sp>0xffffffb8u)return false;
    const auto *local=page(bank,sp+0x10u,56,true);
    const auto *program=page(bank,d.program+1u,3);
    // MOPP streams may straddle a page at the three delta bytes. A single
    // committed owner is sufficient for the copy, even on that edge.
    const auto edge=program ? std::nullopt : bank.try_read_view(d.program+1u,3u);
    if(edge)program=edge->data();
    const auto *transform=page(bank,d.variables+0x20u,sizeof(Transform));
    const auto *bounds=page(bank,d.cache+0x10u,sizeof(Bounds));
    if(!local || !program || !transform || !bounds ||
       overlap(local,56,program,3) || overlap(local,56,bounds,sizeof(Bounds)) ||
       (transform!=local+0x20u && overlap(local,56,transform,sizeof(Transform))) ||
       overlap(cursor,4,local,56) || overlap(cursor,4,program,3) ||
       overlap(cursor,4,transform,sizeof(Transform)) || overlap(cursor,4,bounds,sizeof(Bounds)))return false;
    std::memcpy(q.delta.data(),program,3);
    std::memcpy(&q.transform,transform,sizeof(Transform));
    std::memcpy(&q.bounds,bounds,sizeof(Bounds));
    return true;
}

template<class State> bool scale(State &s,const Scope &scope,Progress &d) {
    using native_mopp_aabb_detail::arithmetic_right;
    auto &g=s.gp;
    auto *cursor=s.instruction_cursor->position;
    Scale q;
    if(!bind_scale(s.memory,d,g[4],cursor,q))return false;
    const Word local=g[4]+0x10u;
    const std::array ranges{SourceRuntimeNativeWriteRange{local,56u}};
    return scope.run(ranges,[&](auto &window) {
        const auto &tr=q.transform;
        d.quantization=tr.quantization+d.opcode;
        d.shift=16u-d.quantization;
        std::array<Word,3> lower,upper;
        for(unsigned axis=0;axis<3;++axis) {
            const auto t=(tr.translation[axis]+q.delta[axis])<<d.opcode;
            d.translation[axis]=t;
            lower[axis]=arithmetic_right(q.bounds.lower[axis],d.shift)-t;
            upper[axis]=arithmetic_right(q.bounds.upper[axis],d.shift)+1u-t;
        }
        // Keep the four groups, the two individual fields and both padding
        // words exactly as in the source. The window counts 12 retired stores.
        if(!window.store_words(local+0x20u,d.translation) ||
           !window.store_words(local+0x30u,std::span(&d.quantization,1)) ||
           !window.store_words(local+0x10u,lower) || !window.store_words(local,upper) ||
           !window.store_words(local+0x34u,std::span(&tr.property,1)) ||
           !window.store_words(local+0x2cu,std::span(&tr.key,1)))
            throw std::logic_error("MOPP scale escaped its local frame");
        // The common program advance immediately defines all arithmetic flags.
        g[7]=upper[0];g[2]=d.translation[1];g[0]=d.property=tr.property;
        g[1]=d.base=tr.key;g[6]=d.variables=local;
        *cursor=0x309d49u;
    });
}

// The first opcode is interleaved with the saves. Install them together
// only after establishing that neither the program byte nor the incoming
// arguments can fault or observe any of those writes.
template<class State> bool enter(State &s,const Scope &scope) {
    auto &g=s.gp;
    if(g[4]<0x48u || g[4]>0xfffffff4u)return false;
    const auto sp=g[4]-0x48u;
    const auto *frame=page(s.memory,sp,0x54u,true);
    auto *cursor=s.instruction_cursor->position;
    if(!frame || overlap(cursor,4,frame,0x54u))return false;
    struct Arguments {Word variables,program;} args;
    std::memcpy(&args,frame+0x4cu,sizeof(args));
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
    execution_accounting::RequiredCall::copied(s.memory,sp+0x4cu,sizeof(args));
#endif
    const auto *p=page(s.memory,args.program,1);
    if(!p || overlap(p,1,frame,0x10u) || overlap(p,1,cursor,4))return false;
    const auto op=std::to_integer<Word>(*p);
    if(op>0x6bu)return false;
    const std::array ranges{SourceRuntimeNativeWriteRange{sp,16u}};
    return scope.run(ranges,[&](SourceRuntimeNativeWriteWindow &window) {
        native_collection_exchange::Port<SourceRuntimeNativeWriteWindow> out{s.memory,window};
        out.store(0x309943u,sp+12u,4,g[3]);out.store(0x309948u,sp+8u,4,g[5]);
        out.store(0x309951u,sp+4u,4,g[6]);out.store(0x309952u,sp,4,g[7]);
        g[3]=args.program;g[4]=sp;g[5]=g[1];g[1]=op;g[6]=args.variables;
        s.flags.minus(op,0x6bu,4);
        *cursor=0x309959u;
    });
}

// A split invokes the same immutable World traversal. Its child receives
// the query and bytecode position as native arguments. The seven visible
// stack words remain exact, including the original return PC. No permission
// lease or mapping survives the transition into the child.
struct Child {
    Word stack,cache,variables,program,opcode;
    std::array<Word,4> saved;
};
struct ChildCounts {
    std::uint64_t calls{},direct{},returned{},appended{};
    ~ChildCounts() {
        if(calls)std::fprintf(stderr,
            "Native MOPP children: calls=%llu direct=%llu returns=%llu appended=%llu\n",
            (unsigned long long)calls,(unsigned long long)direct,
            (unsigned long long)returned,(unsigned long long)appended);
    }
};
inline ChildCounts *child_counts() {
    static const bool enabled=[] {
        const auto *p=std::getenv("HALO2_NATIVE_COLLECTION_STATS");return p && *p;
    }();
    if(!enabled)return nullptr;
    thread_local ChildCounts counts;
    return &counts;
}
inline bool reference_children() {
    static const bool enabled=[] {
        const auto *p=std::getenv("HALO2_REFERENCE_MOPP_CHILDREN");return p && *p;
    }();
    return enabled;
}
// A recursive 309940 frame can straddle two pages. Prove both writable
// fragments independently, including host aliases from remapped pages.
// No pointer here survives the bounded stack operation.
inline bool child_frame(const SourcePhysicsContactMemory &bank,Word stack,
                        const void *first,unsigned first_bytes,const void *second,unsigned second_bytes) {
    constexpr Word bytes=84u;
    if(stack>~0u-(bytes-1u))return false;
    const auto valid=[&](const std::byte *part,unsigned n) {
        return part && !overlap(part,n,first,first_bytes) && !overlap(part,n,second,second_bytes);
    };
    const Word available=4096u-(stack&4095u);
    if(available>=bytes)return valid(page(bank,stack,bytes,true),bytes);
    const auto *low=page(bank,stack,available,true);
    const auto *high=page(bank,stack+available,bytes-available,true);
    return valid(low,available) && valid(high,bytes-available) && !overlap(low,available,high,bytes-available);
}

template<class State> bool prepare_child(State &s,const Scope &scope,Word program,Word continuation,Child &child) {
    const auto &g=s.gp;
    if(g[4]<84u)return false;
    const Word sp=g[4]-84u;
    const auto *code=page(s.memory,program,1);
    auto *cursor=s.instruction_cursor->position;
    if(!code || overlap(cursor,4,code,1) || !child_frame(s.memory,sp,cursor,4,code,1))return false;
    const Word op=std::to_integer<Word>(*code);
    if(op>0x6bu)return false;
    const std::array ranges{SourceRuntimeNativeWriteRange{sp+72u,12u},SourceRuntimeNativeWriteRange{sp,16u}};
    return scope.run(ranges,[&](SourceRuntimeNativeWriteWindow &window) {
        child={sp,g[5],g[6],program,op,{g[7],g[6],g[5],g[3]}};
        const std::array arguments{continuation,child.variables,program};
        if(!window.store_words(sp+72u,arguments) || !window.store_words(sp,child.saved))
            throw std::logic_error("MOPP child exceeded its private stack");
    });
}

// An ordinary leaf appends one key and increments the count. Between those
// stores the source reads the count and restores EDI and ESI. Only collapse
// that interval for independent operands and an intact saved-register bank.
template<class State> bool append_child(State &s,const Scope &scope,const Child &child,const Progress &d) {
    const Word address=d.data+d.count*4u,size=d.array+4u;
    const auto *key=page(s.memory,address,4u,true);
    const auto *count=page(s.memory,size,4u,true);
    auto *cursor=s.instruction_cursor->position;
    if(!key || !count || overlap(key,4,count,4) ||
       !child_frame(s.memory,child.stack,key,4,count,4) ||
       overlap(key,4,cursor,4) || overlap(count,4,cursor,4))return false;
    const std::array ranges{SourceRuntimeNativeWriteRange{address,4u},SourceRuntimeNativeWriteRange{size,4u}};
    return scope.run(ranges,[&](SourceRuntimeNativeWriteWindow &window) {
        native_collection_exchange::Port<SourceRuntimeNativeWriteWindow> out{s.memory,window};
        out.store(0x309f1bu,address,4,d.key);
        s.gp[0]=s.flags.increment(d.count,4,false);
        out.store(0x309f24u,size,4,s.gp[0]);
    });
}

// Do not borrow a window through recursion. Preserve the physical argument
// words, return address, flags and live ABI before calling the usual owner.
template<class State> bool push_call(State &s,const Scope &scope,Word pc,Word program,Word continuation) {
    auto &g=s.gp;
    if(g[4]<12u)return false;
    const auto sp=g[4]-12u;
    const auto *frame=page(s.memory,sp,12u,true);
    auto *cursor=s.instruction_cursor->position;
    if(!frame || overlap(cursor,4,frame,12u))return false;
    const std::array ranges{SourceRuntimeNativeWriteRange{sp,12u}};
    return scope.run(ranges,[&](SourceRuntimeNativeWriteWindow &window) {
        native_collection_exchange::Port<SourceRuntimeNativeWriteWindow> out{s.memory,window};
        out.store(pc-4u,sp+8u,4,program);out.store(pc-3u,sp+4u,4,g[6]);
        out.store(pc,sp,4,continuation);
        g[4]=sp;g[1]=g[5];*cursor=pc;
    });
}
} // namespace halo2::native_collection_mopp
