#pragma once
// Boundary adapter for the cluster object query, entered at BD460
// (native_tu15_cluster_objects_systems.hpp). Its caller (the weapon
// targeting search 1AE090, combat action unit) is still translated, so the
// adapter owns that ABI and nothing else:
//   - [ESP+4] the partition flags, [ESP+8] the cluster count, [ESP+C] the
//     cluster list, [ESP+10] the capacity, [ESP+14] the output; RET 14;
//   - the frame: the flags are read first; SUB ESP,C, then EBX, EBP, ESI
//     saved, EBP zeroed (the found count lives in it), EDI saved; the locals
//     are [ESP+10..+18];
//   - the registers the walk leaves for the caller: EAX = the last pool or
//     flags load with AX = the count found (MOV AX,BP), ECX and EDX as the
//     original leaves them (the list position, cluster, entry handles, the
//     next entry's address, the mark index, the output); EDI and ESI are
//     restored before the active byte is cleared, EBX after it; ADD ESP,C
//     decides the flags;
//   - the cursor: each access publishes its original instruction.
// HALO2_REFERENCE_CLUSTER_OBJECTS=1 restores the translated body.
// HALO2_VERIFY_CLUSTER_OBJECTS=1 records the native run and replays the
// unmodified translated body against it, as in native_tu15_object_tick.hpp.
#include "physics/runtime/native_tu15_object_tick.hpp"
#include "physics/runtime/native_tu15_cluster_objects_systems.hpp"

namespace halo2::native_cluster_objects_detail {
using native_object_tick_detail::Trace;
using native_object_tick_detail::sx16;
using namespace native_object_tick_detail::boundary;
namespace logic=halo2::native_cluster_objects;
inline bool reference_mode() {
    static const bool value=[]{const auto *p=std::getenv("HALO2_REFERENCE_CLUSTER_OBJECTS");return p && *p;}();
    return value;
}
inline bool verify_mode() {
    static const bool value=[]{const auto *p=std::getenv("HALO2_VERIFY_CLUSTER_OBJECTS");return p && *p;}();
    return value;
}
// Branch outcomes (verification coverage), read from the order of the
// original instructions.
enum Branch : unsigned {
    flags_zero, flags_given, no_clusters, clusters, collideable_wanted, collideable_skipped, collideable_empty,
    collideable_first, owner_none, owner_some, unmarked, marked, full, appended, next_none, next_some,
    noncollideable_wanted, noncollideable_skipped, noncollideable_empty, noncollideable_first, other_owner_none,
    other_owner_some, other_unmarked, other_marked, other_full, other_appended, other_next_none, other_next_some,
    more_clusters, last_cluster, branch_count
};
static_assert(branch_count<=64u);
inline std::atomic<std::uint64_t> &coverage(){static std::atomic<std::uint64_t> value{0};return value;}
struct VerifySummary : native_object_tick_detail::Tally {
    std::atomic<std::uint64_t> calls{};
    ~VerifySummary() {
        if(calls)std::fprintf(stderr,"Cluster objects verify: %llu calls; %llu ordered accesses (%llu stores) identical, "
            "coverage %llx\n",(unsigned long long)calls.load(),(unsigned long long)accesses.load(),
            (unsigned long long)stores.load(),(unsigned long long)coverage().load());
    }
};
inline VerifySummary &summary(){static VerifySummary value;return value;}

// Coverage edges: an access at `to` right after the access at `from`.
inline constexpr Edge query_edges[]{
    {0xbd46eu,0xbd471u,flags_zero},{0xbd46eu,0xbd479u,flags_given},
    {0xbd48du,0xbd67du,no_clusters},{0xbd48du,0xbd497u,clusters},
    {0xbd4bdu,0xbd4cau,collideable_wanted},{0xbd4bdu,0xbd588u,collideable_skipped},
    {0xbd4d0u,0xbd588u,collideable_empty},{0xbd4d0u,0xbd4d8u,collideable_first},
    {0xbd504u,0xbd588u,owner_none},{0xbd504u,0xbd511u,owner_some},{0xbd57bu,0xbd588u,owner_none},{0xbd57bu,0xbd511u,owner_some},
    {0xbd51fu,0xbd528u,unmarked},{0xbd51fu,0xbd54fu,marked},{0xbd51fu,0xbd588u,marked},
    {0xbd52du,0xbd67du,full},{0xbd52du,0xbd53au,appended},
    {0xbd544u,0xbd588u,next_none},{0xbd51fu,0xbd588u,next_none},{0xbd544u,0xbd54fu,next_some},{0xbd51fu,0xbd54fu,next_some},
    {0xbd588u,0xbd593u,noncollideable_wanted},{0xbd588u,0xbd669u,noncollideable_skipped},
    {0xbd59eu,0xbd669u,noncollideable_empty},{0xbd59eu,0xbd5a6u,noncollideable_first},
    {0xbd5d8u,0xbd669u,other_owner_none},{0xbd5d8u,0xbd5f0u,other_owner_some},
    {0xbd65cu,0xbd669u,other_owner_none},{0xbd65cu,0xbd5f0u,other_owner_some},
    {0xbd5feu,0xbd607u,other_unmarked},{0xbd5feu,0xbd62au,other_marked},{0xbd5feu,0xbd669u,other_marked},
    {0xbd60cu,0xbd67du,other_full},{0xbd60cu,0xbd615u,other_appended},
    {0xbd61fu,0xbd669u,other_next_none},{0xbd5feu,0xbd669u,other_next_none},
    {0xbd61fu,0xbd62au,other_next_some},{0xbd5feu,0xbd62au,other_next_some},
    {0xbd673u,0xbd4a9u,more_clusters},{0xbd673u,0xbd67du,last_cluster},
};
template<class State> struct Query : Port<State> {
    using Access=logic::cluster_objects::Access;
    using Local=logic::cluster_objects::Local;
    std::uint32_t entry_sp{};bool saved{};
    Query(State &s,std::uint32_t *c,Trace<State> *t):Port<State>(s,c,t,query_edges){}
    // SUB ESP,C; PUSH EBX, EBP, ESI; XOR EBP,EBP; PUSH EDI.
    void save_registers() {
        if(saved)return;
        saved=true;auto &gp=this->gp;
        gp[esp]=this->flags.minus(gp[esp],0xcu,4);
        this->push(0xbd467u,gp[ebx]);this->push(0xbd468u,gp[ebp]);this->push(0xbd469u,gp[esi]);
        gp[ebp]=0;this->push(0xbd46eu,gp[edi]);
    }
    std::uint32_t instruction(Access a,std::uint32_t) {
        auto &gp=this->gp;
        using enum Access;
        switch(a) {
        case flags_argument:return 0xbd460u;
        case flags_all:save_registers();return 0xbd471u;
        case stamp_read:save_registers();return 0xbd479u;
        case stamp_store:return 0xbd479u;
        case count_check:gp[ecx]=0;return 0xbd481u;                       // XOR ECX,ECX
        case active_set:return 0xbd486u;
        case position_clear:return 0xbd48du;
        case flags_read:return 0xbd497u;
        case collideable_pool:return 0xbd49bu;
        case collideable_flag_store:return 0xbd4a3u;
        case collideable_flag_read:return 0xbd4a9u;
        case cluster_list:return 0xbd4b2u;
        case cluster_index:return 0xbd4b9u;
        case cluster_store:return 0xbd4bdu;
        case collideable_heads:gp[edx]=gp[ecx];return 0xbd4cau;             // MOVSX EDX,CX
        case collideable_head:return 0xbd4d0u;
        case first_size:return 0xbd4d8u;
        case first_data:return 0xbd4dbu;
        case first_next:return 0xbd4ebu;
        case first_owner:return 0xbd504u;
        case stamp_now:return 0xbd511u;
        case mark:gp[edx]=gp[esi]&0xffffu;return 0xbd51fu;
        case capacity:return 0xbd528u;
        case mark_store:return 0xbd52du;
        case output_argument:return 0xbd53au;
        case output_store:gp[edx]=sx16(gp[ebp]);return 0xbd541u;
        case pool_after_append:return 0xbd544u;
        case next_size:return 0xbd54fu;
        case next_data:return 0xbd552u;
        case next_next:return 0xbd562u;
        case next_owner:return 0xbd57bu;
        case noncollideable_wanted:return 0xbd588u;
        case cluster_reload:return 0xbd593u;
        case noncollideable_heads:return 0xbd598u;
        case noncollideable_head:return 0xbd59eu;
        case other_first_pool:return 0xbd5a6u;
        case other_first_size:return 0xbd5acu;
        case other_first_data:return 0xbd5afu;
        case other_first_next:return 0xbd5bfu;
        case other_first_owner:return 0xbd5d8u;
        case other_stamp_now:return 0xbd5f0u;
        case other_mark:gp[edx]=gp[esi]&0xffffu;return 0xbd5feu;
        case other_capacity:return 0xbd607u;
        case other_mark_store:return 0xbd60cu;
        case other_output_argument:return 0xbd615u;
        case other_output_store:gp[eax]=sx16(gp[ebp]);return 0xbd61cu;
        case other_pool_after_append:return 0xbd61fu;
        case other_next_pool:return 0xbd62au;
        case other_next_size:return 0xbd630u;
        case other_next_data:return 0xbd633u;
        case other_next_next:return 0xbd643u;
        case other_next_owner:return 0xbd65cu;
        case position_read:return 0xbd669u;
        case count_bound:return 0xbd66eu;
        case position_store:return 0xbd673u;
        // POP EDI, POP ESI, MOV AX,BP, POP EBP, then the active byte.
        case active_clear:
            gp[edi]=this->pop(0xbd67du);gp[esi]=this->pop(0xbd67eu);
            gp[eax]=(gp[eax]&0xffff0000u)|(gp[ebp]&0xffffu);
            gp[ebp]=this->pop(0xbd682u);
            return 0xbd683u;
        }
        return 0;
    }
    void loaded(Access a,std::uint32_t,std::uint32_t v) {
        auto &gp=this->gp;
        using enum Access;
        switch(a) {
        case flags_argument:case collideable_pool:case output_argument:gp[eax]=v;break;
        case pool_after_append:case other_pool_after_append:gp[eax]=v;++gp[ebp];break;
        case flags_read:case collideable_flag_read:case noncollideable_heads:case other_first_pool:case other_next_pool:
        case other_output_argument:gp[edx]=v;break;
        case cluster_index:case cluster_reload:gp[ecx]=sx16(v);break;
        case collideable_heads:case collideable_head:case noncollideable_head:case position_read:gp[ecx]=v;break;
        case first_size:case next_size:case other_first_size:case other_next_size:gp[esi]=v;break;
        case first_data:case next_data:case other_first_data:case other_next_data:gp[edi]=v;break;
        // The next entry's handle; its address goes to EDX (the prefetch).
        case first_next:case next_next:case other_first_next:case other_next_next:
            gp[ecx]=v;if(v!=logic::none)gp[edx]=(v&0xffffu)*gp[esi]+gp[edi];break;
        case first_owner:case next_owner:case other_first_owner:case other_next_owner:gp[esi]=v;break;
        case stamp_now:case other_stamp_now:gp[edi]=v;break;
        default:break;
        }
    }
    void stored(Access a,std::uint32_t,std::uint32_t v) {
        auto &gp=this->gp;
        using enum Access;
        if(a==collideable_flag_store)gp[edx]=v;
        else if(a==position_store)gp[ecx]=v;
    }
    // Frame. E is the stack pointer at entry; after SUB ESP,C and the four
    // saves the locals are [ESP+10..+18] (E-C..E-4), the arguments [E+4..+14].
    std::uint32_t local(Local l)const {
        switch(l) {
        case Local::position:return entry_sp-0xcu;
        case Local::collideable_wanted:return entry_sp-0x8u;
        case Local::cluster:return entry_sp-0x4u;
        case Local::flags:return entry_sp+0x4u;
        case Local::cluster_count:return entry_sp+0x8u;
        case Local::clusters:return entry_sp+0xcu;
        case Local::capacity:return entry_sp+0x10u;
        case Local::output:return entry_sp+0x14u;
        }
        return 0;
    }
    void run() {
        auto &gp=this->gp;
        entry_sp=gp[esp];
        Memory<Query> memory{*this};
        (void)logic::cluster_objects::query(memory,*this);
        gp[ebx]=this->pop(0xbd68au);
        gp[esp]=this->flags.plus(gp[esp],0xcu,4);                                   // ADD ESP,C
        this->ret(0xbd68eu,0x14u);this->publish(0xbd68eu);
    }
};

template<class State,class Reference> bool bridge(State &s,Reference reference) {
    if constexpr(requires{s.active_mmx;})if(s.active_mmx)return false;
    std::uint32_t *cursor;
    if(!native_object_tick_detail::admitted(s,0xbd460u,0xbd68eu,cursor,reference_mode()))return false;
    native_object_tick_detail::execute(s,cursor,verify_mode(),coverage(),summary().calls,summary(),reference,
        [&](State &v,std::uint32_t *c,Trace<State> *t){return Query<State>(v,c,t);});
    return true;
}

template<class State, bool LiteralCallbacks>
class ObservedQuery : Port<State, true, LiteralCallbacks> {
    using Base = Port<State, true, LiteralCallbacks>;
    using Array = logic::DataArray;
    using Entry = logic::ClusterEntry;

    struct EntrySites {
        std::uint32_t size, data, index, multiply, address, record, next;
        std::uint32_t compare_next, branch, copy, next_index, next_multiply, prefetch, next_address, owner, jump;
    };
    static constexpr EntrySites collideable_first{0xbd4d8u, 0xbd4dbu, 0xbd4deu, 0xbd4e4u, 0xbd4e7u, 0xbd4e9u,
        0xbd4ebu, 0xbd4eeu, 0xbd4f1u, 0xbd4f3u, 0xbd4f5u, 0xbd4fbu, 0xbd4feu, 0xbd502u, 0xbd504u, 0xbd507u};
    static constexpr EntrySites collideable_next{0xbd54fu, 0xbd552u, 0xbd555u, 0xbd55bu, 0xbd55eu, 0xbd560u,
        0xbd562u, 0xbd565u, 0xbd568u, 0xbd56au, 0xbd56cu, 0xbd572u, 0xbd575u, 0xbd579u, 0xbd57bu, 0xbd57eu};
    static constexpr EntrySites other_first{0xbd5acu, 0xbd5afu, 0xbd5b2u, 0xbd5b8u, 0xbd5bbu, 0xbd5bdu,
        0xbd5bfu, 0xbd5c2u, 0xbd5c5u, 0xbd5c7u, 0xbd5c9u, 0xbd5cfu, 0xbd5d2u, 0xbd5d6u, 0xbd5d8u, 0xbd5dbu};
    static constexpr EntrySites other_next{0xbd630u, 0xbd633u, 0xbd636u, 0xbd63cu, 0xbd63fu, 0xbd641u,
        0xbd643u, 0xbd646u, 0xbd649u, 0xbd64bu, 0xbd64du, 0xbd653u, 0xbd656u, 0xbd65au, 0xbd65cu, 0xbd65fu};

    std::uint32_t stack(std::uint32_t offset) const { return this->gp[esp] + offset; }
    std::uint32_t word(std::uint32_t pc, std::uint32_t address) { return this->read(pc, address, 4u); }
    std::uint32_t half(std::uint32_t pc, std::uint32_t address) { return this->read(pc, address, 2u); }
    void put(std::uint32_t pc, std::uint32_t address, std::uint32_t value) { this->store(pc, address, 4u, value); }

    void load_entry(const EntrySites &p, std::uint32_t pool) {
        auto &g = this->gp;
        auto &f = this->flags;
        g[esi] = word(p.size, pool + offsetof(Array, datum_size));
        g[edi] = word(p.data, pool + offsetof(Array, data));
        this->at(p.index);
        g[ecx] = f.logic(g[ecx] & 0xffffu, 4u);
        this->at(p.multiply);
        g[ecx] = f.product(g[ecx], g[esi]);
        this->at(p.address);
        g[ecx] = f.plus(g[ecx], g[edi], 4u);
        this->at(p.record);
        g[ebx] = g[ecx];
        g[ecx] = word(p.next, g[ebx] + offsetof(Entry, next));
        this->at(p.compare_next);
        this->compare32(g[ecx], logic::none);
        this->at(p.branch);
        if (!f.zf) {
            this->at(p.copy);
            g[edx] = g[ecx];
            this->at(p.next_index);
            g[edx] = f.logic(g[edx] & 0xffffu, 4u);
            this->at(p.next_multiply);
            g[edx] = f.product(g[edx], g[esi]);
            this->at(p.prefetch);
            this->at(p.next_address);
            g[edx] = f.plus(g[edx], g[edi], 4u);
        }
        g[esi] = word(p.owner, g[ebx] + offsetof(Entry, owner));
        this->at(p.jump);
    }

    // Both partitions share the mark-and-append rule. Their addresses,
    // register assignments and optional pool reload are different.
    template<bool Other> bool walk_partition() {
        auto &g = this->gp;
        auto &f = this->flags;
        constexpr auto other_pool = logic::globals::noncollideable + offsetof(logic::ClusterPartition, entries);
        constexpr auto collideable_pool = logic::globals::collideable + offsetof(logic::ClusterPartition, entries);
        if constexpr (Other) {
            g[ecx] = sx16(half(0xbd593u, stack(0x18u)));
            g[edx] = word(0xbd598u, logic::globals::noncollideable);
            g[ecx] = word(0xbd59eu, g[edx] + g[ecx] * 4u);
        } else {
            this->at(0xbd4c7u);
            g[edx] = sx16(g[ecx]);
            g[ecx] = word(0xbd4cau, logic::globals::collideable);
            g[ecx] = word(0xbd4d0u, g[ecx] + g[edx] * 4u);
        }
        this->at(Other ? 0xbd5a1u : 0xbd4d3u);
        this->compare32(g[ecx], logic::none);
        this->at(Other ? 0xbd5a4u : 0xbd4d6u);
        if (f.zf) {
            this->at(Other ? 0xbd5ddu : 0xbd509u);
            g[esi] = f.logic(logic::none, 4u);
        } else if constexpr (Other) {
            g[edx] = word(0xbd5a6u, other_pool);
            load_entry(other_first, g[edx]);
        } else load_entry(collideable_first, g[eax]);

        this->at(Other ? 0xbd5e0u : 0xbd50cu);
        this->compare32(g[esi], logic::none);
        this->at(Other ? 0xbd5e3u : 0xbd50fu);
        if (f.zf) return true;
        if constexpr (Other) this->at(0xbd5e9u);

        do {
            g[edi] = word(Other ? 0xbd5f0u : 0xbd511u, logic::globals::query_stamp);
            this->at(Other ? 0xbd5f6u : 0xbd517u);
            g[edx] = g[esi];
            this->at(Other ? 0xbd5f8u : 0xbd519u);
            g[edx] = f.logic(g[edx] & 0xffffu, 4u);
            const auto mark = logic::globals::query_marks + g[edx] * 4u;
            this->compare32(word(Other ? 0xbd5feu : 0xbd51fu, mark), g[edi]);
            this->at(Other ? 0xbd605u : 0xbd526u);
            if (!f.zf) {
                f.minus(g[ebp] & 0xffffu, half(Other ? 0xbd607u : 0xbd528u, stack(0x2cu)), 2u);
                put(Other ? 0xbd60cu : 0xbd52du, mark, g[edi]);
                this->at(Other ? 0xbd613u : 0xbd534u);
                if (f.sf == f.of) return false;
                if constexpr (Other) {
                    g[edx] = word(0xbd615u, stack(0x30u));
                    this->at(0xbd619u);
                    g[eax] = sx16(g[ebp]);
                } else {
                    g[eax] = word(0xbd53au, stack(0x30u));
                    this->at(0xbd53eu);
                    g[edx] = sx16(g[ebp]);
                }
                put(Other ? 0xbd61cu : 0xbd541u, Other ? g[edx] + g[eax] * 4u : g[eax] + g[edx] * 4u, g[esi]);
                g[eax] = word(Other ? 0xbd61fu : 0xbd544u, collideable_pool);
                this->at(Other ? 0xbd624u : 0xbd549u);
                g[ebp] = f.increment(g[ebp], 4u, false);
            }
            this->at(Other ? 0xbd625u : 0xbd54au);
            this->compare32(g[ecx], logic::none);
            this->at(Other ? 0xbd628u : 0xbd54du);
            if (f.zf) {
                this->at(Other ? 0xbd661u : 0xbd580u);
                g[esi] = f.logic(logic::none, 4u);
            } else if constexpr (Other) {
                g[edx] = word(0xbd62au, other_pool);
                load_entry(other_next, g[edx]);
            } else load_entry(collideable_next, g[eax]);
            this->at(Other ? 0xbd664u : 0xbd583u);
            this->compare32(g[esi], logic::none);
            this->at(Other ? 0xbd667u : 0xbd586u);
        } while (!f.zf);
        return true;
    }

    void query_clusters() {
        auto &g = this->gp;
        auto &f = this->flags;
        g[edx] = word(0xbd497u, stack(0x20u));
        g[eax] = word(0xbd49bu, logic::globals::collideable + offsetof(logic::ClusterPartition, entries));
        this->at(0xbd4a0u);
        g[edx] = f.logic(g[edx] & native_cluster_objects::partition_flags::collideable, 4u);
        put(0xbd4a3u, stack(0x14u), g[edx]);
        this->at(0xbd4a7u);
        for (;;) {
            this->at(0xbd4b0u);
            this->test32(g[edx]);
            g[esi] = word(0xbd4b2u, stack(0x28u));
            this->at(0xbd4b6u);
            g[ecx] = sx16(g[ecx]);
            g[ecx] = sx16(half(0xbd4b9u, g[esi] + g[ecx] * 2u));
            put(0xbd4bdu, stack(0x18u), g[ecx]);
            this->at(0xbd4c1u);
            if (!f.zf && !walk_partition<false>()) return;
            f.logic(this->read(0xbd588u, stack(0x20u), 1u) & native_cluster_objects::partition_flags::noncollideable, 1u);
            this->at(0xbd58du);
            if (!f.zf && !walk_partition<true>()) return;
            g[ecx] = word(0xbd669u, stack(0x10u));
            this->at(0xbd66du);
            g[ecx] = f.increment(g[ecx], 4u, false);
            f.minus(g[ecx] & 0xffffu, half(0xbd66eu, stack(0x24u)), 2u);
            put(0xbd673u, stack(0x10u), g[ecx]);
            this->at(0xbd677u);
            if (f.sf == f.of) return;
            g[edx] = word(0xbd4a9u, stack(0x14u));
            this->at(0xbd4adu);
        }
    }

public:
    explicit ObservedQuery(State &s) : Base(s, nullptr, nullptr, {}) {}

    void run() {
        auto &g = this->gp;
        auto &f = this->flags;
        g[eax] = word(0xbd460u, stack(4u));
        this->at(0xbd464u);
        g[esp] = f.minus(g[esp], 0xcu, 4u);
        this->push(0xbd467u, g[ebx]);
        this->push(0xbd468u, g[ebp]);
        this->push(0xbd469u, g[esi]);
        this->at(0xbd46au);
        g[ebp] = f.logic(0u, 4u);
        this->at(0xbd46cu);
        this->test32(g[eax]);
        this->push(0xbd46eu, g[edi]);
        this->at(0xbd46fu);
        if (f.zf) put(0xbd471u, stack(0x20u), native_cluster_objects::partition_flags::all);
        this->at(0xbd479u);
        const auto stamp = physics_step_detail::r(this->s.memory, logic::globals::query_stamp, 4u);
        const auto next_stamp = f.increment(stamp, 4u, false);
        physics_step_detail::w(this->s.memory, this->s.observe, 0xbd479u, logic::globals::query_stamp, 4u, next_stamp);
        this->at(0xbd47fu);
        g[ecx] = f.logic(0u, 4u);
        f.minus(half(0xbd481u, stack(0x24u)), g[ecx] & 0xffffu, 2u);
        this->store(0xbd486u, logic::globals::query_active, 1u, 1u);
        put(0xbd48du, stack(0x10u), g[ecx]);
        this->at(0xbd491u);
        if (!f.zf && f.sf == f.of) query_clusters();

        g[edi] = this->pop(0xbd67du);
        g[esi] = this->pop(0xbd67eu);
        this->at(0xbd67fu);
        g[eax] = (g[eax] & 0xffff0000u) | (g[ebp] & 0xffffu);
        g[ebp] = this->pop(0xbd682u);
        this->store(0xbd683u, logic::globals::query_active, 1u, 0u);
        g[ebx] = this->pop(0xbd68au);
        this->at(0xbd68bu);
        g[esp] = f.plus(g[esp], 0xcu, 4u);
        this->ret(0xbd68eu, 0x14u);
    }
};

template<bool LiteralCallbacks, class State> void run_native(State &s) {
    ObservedQuery<State, LiteralCallbacks>(s).run();
}
} // namespace halo2::native_cluster_objects_detail
