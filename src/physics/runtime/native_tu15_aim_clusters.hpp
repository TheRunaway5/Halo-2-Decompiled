#pragma once
// Boundary adapter for the aim cluster flood, entered at 14D200
// (native_tu15_aim_clusters_systems.hpp). Its caller (the weapon targeting
// search 1AE090, combat action unit) is still translated, so the adapter
// owns that ABI and nothing else:
//   - DX = the start cluster, XMM5 = the cone spread; [ESP+4] the point,
//     [ESP+8] the direction, [ESP+C] the max distance, [ESP+10] the width,
//     [ESP+14] the capacity, [ESP+18] the output, [ESP+1C] the count output;
//     RET 1C;
//   - the 0x410-byte frame: SUB ESP,410, then EBX, EBP and ESI saved, EDI
//     saved just before the stamp store; the locals and the stack follow
//     the entry stack pointer;
//   - the exit: EAX = the reached count with AX clamped to the capacity
//     (CMP AX,CX / JLE / MOV AX,CX), ECX = the capacity (32 bits), EDX as
//     the walk leaves it (the BSP, then the portal table with the last far
//     side in DX), EDI/ESI/EBP restored before the active byte is cleared
//     and EBX after it, ADD ESP,410 decides the flags; XMM0-XMM4 and XMM6
//     as the last portal test leaves them (lane 0; the upper lanes zero);
//   - the cursor: each access publishes its original instruction.
// HALO2_REFERENCE_AIM_CLUSTERS=1 restores the translated body.
// HALO2_VERIFY_AIM_CLUSTERS=1 records the native run and replays the
// unmodified translated body against it, as in native_tu15_object_tick.hpp:
// same ordered accesses, stores and final registers, flags, XMM, x87 and
// MXCSR.
#include "physics/runtime/native_tu15_object_tick.hpp"
#include "physics/runtime/native_tu15_aim_clusters_systems.hpp"
#include <emmintrin.h>

namespace halo2::native_aim_clusters_detail {
using native_object_tick_detail::Trace;
using native_object_tick_detail::sx16;
using namespace native_object_tick_detail::boundary;
namespace logic=halo2::native_aim_clusters;
inline bool reference_mode() {
    static const bool value=[]{const auto *p=std::getenv("HALO2_REFERENCE_AIM_CLUSTERS");return p && *p;}();
    return value;
}
inline bool verify_mode() {
    static const bool value=[]{const auto *p=std::getenv("HALO2_VERIFY_AIM_CLUSTERS");return p && *p;}();
    return value;
}
// Branch outcomes (verification coverage), read from the order of the
// original instructions.
enum Branch : unsigned {
    start_unvisited, start_visited, output_room, output_full, portals_here, no_portals, front_side, back_side,
    far_unvisited, far_visited, behind, beyond, outside_cone, inside, more_portals, last_portal,
    more_stacked, stack_empty, count_reported, count_not_reported, clamped, within_capacity, branch_count
};
static_assert(branch_count<=64u);
inline std::atomic<std::uint64_t> &coverage(){static std::atomic<std::uint64_t> value{0};return value;}
struct VerifySummary : native_object_tick_detail::Tally {
    std::atomic<std::uint64_t> calls{};
    ~VerifySummary() {
        if(calls)std::fprintf(stderr,"Aim clusters verify: %llu calls; %llu ordered accesses (%llu stores) identical, "
            "coverage %llx\n",(unsigned long long)calls.load(),(unsigned long long)accesses.load(),
            (unsigned long long)stores.load(),(unsigned long long)coverage().load());
    }
};
inline VerifySummary &summary(){static VerifySummary value;return value;}

// MOVSS xmm,m32 and the scalar ops leave the upper lanes zero here.
inline __m128 lane0_only(std::uint32_t bits){return _mm_castsi128_ps(_mm_cvtsi32_si128(int(bits)));}
inline constexpr bool backend=logic::sse::available;

// Coverage edges: an access at `to` right after the access at `from`.
inline constexpr Edge flood_edges[]{
    {0x14d227u,0x14d230u,start_unvisited},{0x14d227u,0x14d237u,start_visited},
    {0x14d260u,0x14d26au,output_room},{0x14d260u,0x14d279u,output_full},
    {0x14d28eu,0x14d298u,portals_here},{0x14d28eu,0x14d240u,no_portals},{0x14d28eu,0x14d3dau,no_portals},
    {0x14d2bcu,0x14d2ccu,front_side},{0x14d2bcu,0x14d2c8u,back_side},
    {0x14d2d4u,0x14d2e1u,far_unvisited},{0x14d2d4u,0x14d3b7u,far_visited},
    {0x14d327u,0x14d3b7u,behind},{0x14d342u,0x14d3b7u,beyond},
    {0x14d35cu,0x14d3b7u,outside_cone},{0x14d35cu,0x14d3a1u,inside},
    {0x14d3c3u,0x14d2b0u,more_portals},{0x14d3c3u,0x14d3cdu,last_portal},
    {0x14d3cdu,0x14d240u,more_stacked},{0x14d3cdu,0x14d3dau,stack_empty},
    {0x14d28eu,0x14d240u,more_stacked},{0x14d28eu,0x14d3dau,stack_empty},
    {0x14d3edu,0x14d3f0u,count_reported},{0x14d3edu,0x14d3f3u,count_not_reported},
};
template<class State> struct Flood : Port<State> {
    using Access=logic::aim_clusters::Access;
    using Local=logic::aim_clusters::Local;
    std::uint32_t entry_sp{};bool ebx_restored{};
    Flood(State &s,std::uint32_t *c,Trace<State> *t):Port<State>(s,c,t,flood_edges){}
    void restore_ebx(){if(!ebx_restored){ebx_restored=true;this->gp[ebx]=this->pop(0x14d3edu);}}
    std::uint32_t instruction(Access a,std::uint32_t) {
        auto &gp=this->gp;
        using enum Access;
        switch(a) {
        case stamp_read:return 0x14d209u;
        case stamp_store:this->push(0x14d21au,gp[edi]);return 0x14d21bu;
        case active_set:return 0x14d221u;
        case start_stamp:return 0x14d227u;
        case start_mark:return 0x14d230u;
        case stack_start:return 0x14d237u;
        case bsp:return 0x14d240u;
        case clusters:return 0x14d246u;
        case stack_pop:return 0x14d250u;
        case capacity_check:return 0x14d260u;
        case output_argument:return 0x14d26au;
        case output_store:return 0x14d274u;
        case portal_count:return 0x14d279u;
        case reached_store:return 0x14d282u;
        case portal_clear:return 0x14d286u;
        case portal_count_store:return 0x14d28eu;
        case portals:return 0x14d298u;
        case portal_indices:return 0x14d29bu;
        case portals_store:return 0x14d2a3u;
        case portal_index:return 0x14d2b0u;
        case portals_reload:return 0x14d2b8u;
        case front:return 0x14d2bcu;
        case back:return 0x14d2c8u;
        case stamp_check:return 0x14d2ccu;
        case other_stamp:return 0x14d2d4u;
        case point_argument:return 0x14d2e1u;
        case center_x:return 0x14d2e8u;
        case point_x:return 0x14d2edu;
        case center_y:return 0x14d2f1u;
        case point_y:return 0x14d2f6u;
        case center_z:return 0x14d2fbu;
        case point_z:return 0x14d300u;
        case direction_argument:return 0x14d305u;
        case direction_y:return 0x14d30cu;
        case direction_z:return 0x14d311u;
        case radius:return 0x14d316u;
        case direction_x:return 0x14d327u;
        case max_distance:return 0x14d342u;
        case width:return 0x14d353u;
        case cone_slope:return 0x14d35cu;
        case stamp_mark:return 0x14d3a1u;
        case other_mark:return 0x14d3aau;
        case stack_push:return 0x14d3b1u;
        case portal_read:return 0x14d3b7u;
        case portal_store:return 0x14d3bfu;
        case portal_bound:return 0x14d3c3u;
        case reached_reload:return 0x14d3cdu;
        case count_output_argument:return 0x14d3dau;
        // POP EDI, POP ESI, POP EBP, then the active byte is cleared; POP
        // EBX before the count is reported (or not).
        case active_clear:
            gp[edi]=this->pop(0x14d3e3u);gp[esi]=this->pop(0x14d3e4u);gp[ebp]=this->pop(0x14d3e5u);
            return 0x14d3e6u;
        case count_store:restore_ebx();return 0x14d3f0u;
        case capacity_result:restore_ebx();return 0x14d3f3u;
        }
        return 0;
    }
    // EDX is the only scratch register the walk leaves for the caller: the
    // BSP, then the portal table, then (DX) the far side of the last portal.
    void loaded(Access a,std::uint32_t,std::uint32_t v) {
        auto &gp=this->gp;
        using enum Access;
        switch(a) {
        case bsp:case portals:gp[edx]=v;break;
        case front:case back:gp[edx]=(gp[edx]&0xffff0000u)|(v&0xffffu);break;
        default:break;
        }
    }
    void stored(Access,std::uint32_t,std::uint32_t){}
    // Frame. E is the stack pointer at entry (the return address); after
    // SUB ESP,410 and the four saves the locals are [ESP+10..+1F], the stack
    // [ESP+20] (to E), the arguments [E+4..+1C].
    std::uint32_t local(Local l)const {
        switch(l) {
        case Local::portal:return entry_sp-0x410u;
        case Local::portal_count:return entry_sp-0x40cu;
        case Local::reached:return entry_sp-0x408u;
        case Local::portals:return entry_sp-0x404u;
        case Local::stack:return entry_sp-0x400u;
        case Local::point:return entry_sp+0x4u;
        case Local::direction:return entry_sp+0x8u;
        case Local::max_distance:return entry_sp+0xcu;
        case Local::width:return entry_sp+0x10u;
        case Local::capacity:return entry_sp+0x14u;
        case Local::output:return entry_sp+0x18u;
        case Local::count_output:return entry_sp+0x1cu;
        }
        return 0;
    }
    // The registers each portal test leaves: XMM2-XMM4 the offset, XMM1 the
    // radius (or dz^2), XMM0 the dot product (or the spread bound), XMM6 the
    // bound of the comparison that decided.
    void tested(const logic::aim_clusters::PortalTest &t) {
        auto &x=this->s.xmm;
        using logic::aim_clusters::Test;
        x[2]=lane0_only(t.dx);x[3]=lane0_only(t.dy);x[4]=lane0_only(t.dz);
        switch(t.result) {
        case Test::behind:x[0]=lane0_only(t.along);x[1]=lane0_only(t.radius);x[6]=lane0_only(t.negative_radius);break;
        case Test::beyond:x[0]=lane0_only(t.along);x[1]=lane0_only(t.radius);x[6]=lane0_only(t.reach);break;
        case Test::outside_cone:case Test::inside:
            x[0]=lane0_only(t.spread_bound);x[1]=lane0_only(t.dz_squared);x[6]=lane0_only(t.cone_bound);break;
        }
    }
    void run() {
        auto &gp=this->gp;
        entry_sp=gp[esp];
        gp[esp]=this->flags.minus(gp[esp],0x410u,4);                               // SUB ESP,410
        this->push(0x14d206u,gp[ebx]);this->push(0x14d207u,gp[ebp]);this->push(0x14d208u,gp[esi]);
        Memory<Flood> memory{*this};
        const auto spread=std::uint32_t(_mm_cvtsi128_si32(_mm_castps_si128(this->s.xmm[5])));
        const auto result=logic::aim_clusters::flood(memory,*this,gp[edx]&0xffffu,spread);
        // CMP AX,CX; JLE; MOV AX,CX: the count, clamped to the capacity.
        gp[ecx]=result.capacity;gp[eax]=result.reached;
        if(std::int16_t(result.reached)>std::int16_t(result.capacity)) {
            this->reached(clamped);gp[eax]=(gp[eax]&0xffff0000u)|(result.capacity&0xffffu);
        } else this->reached(within_capacity);
        gp[esp]=this->flags.plus(gp[esp],0x410u,4);                                // ADD ESP,410
        this->ret(0x14d408u,0x1cu);this->publish(0x14d408u);
    }
};

// Admission also requires masked SSE exceptions (COMISS) and no active MMX.
template<class State,class Reference> bool bridge(State &s,Reference reference) {
    if(!backend)return false;
    if constexpr(requires{s.active_mmx;})if(s.active_mmx)return false;
    if((_mm_getcsr()&0x1f80u)!=0x1f80u)return false;
    std::uint32_t *cursor;
    if(!native_object_tick_detail::admitted(s,0x14d200u,0x14d408u,cursor,reference_mode()))return false;
    native_object_tick_detail::execute(s,cursor,verify_mode(),coverage(),summary().calls,summary(),reference,
        [&](State &v,std::uint32_t *c,Trace<State> *t){return Flood<State>(v,c,t);});
    return true;
}

// CombatAction's observed flood keeps the intermediate register file live
// across callbacks, including the scalar cone test and clipped output count.
template<class State, bool LiteralCallbacks>
class ObservedFlood : Port<State, true, LiteralCallbacks> {
    using Base = Port<State, true, LiteralCallbacks>;

    static constexpr std::uint32_t frame_size = 0x410u;

    std::uint32_t stack(std::uint32_t offset) const { return this->gp[esp] + offset; }
    std::uint32_t word(std::uint32_t pc, std::uint32_t address) { return this->read(pc, address, 4u); }
    std::uint32_t half(std::uint32_t pc, std::uint32_t address) { return this->read(pc, address, 2u); }
    void put(std::uint32_t pc, std::uint32_t address, std::uint32_t value) { this->store(pc, address, 4u, value); }
    __m128 scalar(std::uint32_t pc, std::uint32_t address) { return lane0_only(word(pc, address)); }
    void reg_word(std::uint32_t pc, unsigned reg, std::uint32_t value) {
        this->at(pc);
        this->gp[reg] = value;
    }

    void begin() {
        auto &g = this->gp;
        auto &f = this->flags;
        this->at(0x14d200u);
        g[esp] = f.minus(g[esp], frame_size, 4u);
        this->push(0x14d206u, g[ebx]);
        this->push(0x14d207u, g[ebp]);
        this->push(0x14d208u, g[esi]);
        g[esi] = word(0x14d209u, logic::globals::visit_stamp);
        this->at(0x14d20fu);
        g[eax] = f.logic(0u, 4u);
        this->at(0x14d211u);
        g[esi] = f.increment(g[esi], 4u, false);
        reg_word(0x14d212u, ecx, sx16(g[edx]));
        reg_word(0x14d215u, ebx, 1u);
        this->push(0x14d21au, g[edi]);
        put(0x14d21bu, logic::globals::visit_stamp, g[esi]);
        this->store(0x14d221u, logic::globals::flood_active, 1u, g[ebx] & 0xffu);
        const auto stamp = logic::globals::cluster_stamps + g[ecx] * 4u;
        this->compare32(word(0x14d227u, stamp), g[esi]);
        this->at(0x14d22eu);
        if (!f.zf) put(0x14d230u, stamp, g[esi]);
        this->store(0x14d237u, stack(0x20u), 2u, g[edx] & 0xffffu);
        this->at(0x14d23cu);
    }

    void visit_cluster() {
        auto &g = this->gp;
        auto &f = this->flags;
        g[edx] = word(0x14d240u, logic::globals::structure_bsp);
        g[ebp] = word(0x14d246u, g[edx] + offsetof(logic::StructureBsp, clusters.elements));
        this->at(0x14d24cu);
        g[ebx] = f.increment(g[ebx], 4u, true);
        reg_word(0x14d24du, ecx, sx16(g[ebx]));
        const auto cluster = half(0x14d250u, stack(0x20u) + g[ecx] * 2u);
        g[edi] = (g[edi] & 0xffff0000u) | cluster;
        reg_word(0x14d255u, ecx, sx16(g[edi]));
        this->at(0x14d258u);
        g[ecx] = f.product(g[ecx], sizeof(logic::Cluster));
        this->at(0x14d25eu);
        g[ecx] = f.plus(g[ecx], g[ebp], 4u);
        f.minus(g[eax] & 0xffffu, half(0x14d260u, stack(0x434u)), 2u);
        this->at(0x14d268u);
        if (f.sf != f.of) {
            g[ebp] = word(0x14d26au, stack(0x438u));
            reg_word(0x14d271u, esi, sx16(g[eax]));
            this->store(0x14d274u, g[ebp] + g[esi] * 2u, 2u, g[edi] & 0xffffu);
        }
        g[esi] = word(0x14d279u, g[ecx] + offsetof(logic::Cluster, portals.count));
        this->at(0x14d27fu);
        g[eax] = f.increment(g[eax], 4u, false);
        this->at(0x14d280u);
        this->test32(g[esi]);
        put(0x14d282u, stack(0x18u), g[eax]);
        put(0x14d286u, stack(0x10u), 0u);
        put(0x14d28eu, stack(0x14u), g[esi]);
    }

    bool unvisited_portal() {
        auto &g = this->gp;
        g[ecx] = sx16(half(0x14d2b0u, g[ebp] + g[ecx] * 2u));
        reg_word(0x14d2b5u, eax, g[ecx] * (sizeof(logic::ClusterPortal) / 4u));
        g[ecx] = word(0x14d2b8u, stack(0x1cu));
        const auto portal = g[ecx] + g[eax] * 4u;
        g[edx] = (g[edx] & 0xffff0000u) | half(0x14d2bcu, portal);
        this->at(0x14d2c0u);
        this->flags.minus(g[edx] & 0xffffu, g[edi] & 0xffffu, 2u);
        reg_word(0x14d2c3u, ecx, portal);
        this->at(0x14d2c6u);
        if (this->flags.zf) g[edx] = (g[edx] & 0xffff0000u) | half(0x14d2c8u, portal + 2u);
        g[eax] = word(0x14d2ccu, logic::globals::visit_stamp);
        reg_word(0x14d2d1u, esi, sx16(g[edx]));
        this->compare32(word(0x14d2d4u, logic::globals::cluster_stamps + g[esi] * 4u), g[eax]);
        this->at(0x14d2dbu);
        return !this->flags.zf;
    }

    bool inside_cone() {
        auto &g = this->gp;
        auto &x = this->s.xmm;
        g[eax] = word(0x14d2e1u, stack(0x424u));
        x[2] = scalar(0x14d2e8u, g[ecx] + 8u);
        x[2] = _mm_sub_ss(x[2], scalar(0x14d2edu, g[eax]));
        x[3] = scalar(0x14d2f1u, g[ecx] + 0xcu);
        x[3] = _mm_sub_ss(x[3], scalar(0x14d2f6u, g[eax] + 4u));
        x[4] = scalar(0x14d2fbu, g[ecx] + 0x10u);
        x[4] = _mm_sub_ss(x[4], scalar(0x14d300u, g[eax] + 8u));
        g[eax] = word(0x14d305u, stack(0x428u));
        x[0] = scalar(0x14d30cu, g[eax] + 4u);
        x[6] = scalar(0x14d311u, g[eax] + 8u);
        x[1] = scalar(0x14d316u, g[ecx] + 0x14u);
        this->at(0x14d31bu);
        x[6] = _mm_mul_ss(x[6], x[4]);
        this->at(0x14d31fu);
        x[0] = _mm_mul_ss(x[0], x[3]);
        this->at(0x14d323u);
        x[0] = _mm_add_ss(x[0], x[6]);
        x[6] = scalar(0x14d327u, g[eax]);
        this->at(0x14d32bu);
        x[6] = _mm_mul_ss(x[6], x[2]);
        this->at(0x14d32fu);
        x[0] = _mm_add_ss(x[0], x[6]);
        this->at(0x14d333u);
        x[6] = _mm_setzero_ps();
        this->at(0x14d336u);
        x[6] = _mm_sub_ss(x[6], x[1]);
        this->at(0x14d33au);
        this->flags.scalar_compare(x[0], x[6], false);
        this->at(0x14d33du);
        if (this->flags.cf) return false;
        this->at(0x14d33fu);
        x[6] = x[1];
        x[6] = _mm_add_ss(x[6], scalar(0x14d342u, stack(0x42cu)));
        this->at(0x14d34bu);
        this->flags.scalar_compare(x[6], x[0], false);
        this->at(0x14d34eu);
        if (this->flags.cf) return false;

        this->at(0x14d350u);
        x[6] = x[1];
        x[6] = _mm_mul_ss(x[6], scalar(0x14d353u, stack(0x430u)));
        x[6] = _mm_mul_ss(x[6], scalar(0x14d35cu, logic::globals::cone_slope));
        this->at(0x14d364u);
        x[6] = _mm_add_ss(x[6], x[0]);
        this->at(0x14d368u);
        x[6] = _mm_mul_ss(x[6], x[0]);
        this->at(0x14d36cu);
        x[0] = x[1];
        this->at(0x14d36fu);
        x[0] = _mm_mul_ss(x[0], x[1]);
        this->at(0x14d373u);
        x[6] = _mm_add_ss(x[6], x[0]);

        this->at(0x14d377u);
        x[0] = x[2];
        this->at(0x14d37au);
        x[0] = _mm_mul_ss(x[0], x[2]);
        this->at(0x14d37eu);
        x[1] = x[3];
        this->at(0x14d381u);
        x[1] = _mm_mul_ss(x[1], x[3]);
        this->at(0x14d385u);
        x[0] = _mm_add_ss(x[0], x[1]);
        this->at(0x14d389u);
        x[1] = x[4];
        this->at(0x14d38cu);
        x[1] = _mm_mul_ss(x[1], x[4]);
        this->at(0x14d390u);
        x[0] = _mm_add_ss(x[0], x[1]);
        this->at(0x14d394u);
        x[0] = _mm_mul_ss(x[0], x[5]);
        this->at(0x14d398u);
        x[0] = _mm_mul_ss(x[0], x[5]);
        this->at(0x14d39cu);
        this->flags.scalar_compare(x[6], x[0], false);
        this->at(0x14d39fu);
        return !this->flags.cf;
    }

    void visit_portals() {
        auto &g = this->gp;
        auto &f = this->flags;
        g[edx] = word(0x14d298u, g[edx] + offsetof(logic::StructureBsp, cluster_portals.elements));
        g[ebp] = word(0x14d29bu, g[ecx] + offsetof(logic::Cluster, portals.elements));
        this->at(0x14d2a1u);
        g[ecx] = f.logic(0u, 4u);
        put(0x14d2a3u, stack(0x1cu), g[edx]);
        this->at(0x14d2a7u);
        do {
            if (unvisited_portal() && inside_cone()) {
                g[ecx] = word(0x14d3a1u, logic::globals::visit_stamp);
                reg_word(0x14d3a7u, eax, sx16(g[ebx]));
                put(0x14d3aau, logic::globals::cluster_stamps + g[esi] * 4u, g[ecx]);
                this->store(0x14d3b1u, stack(0x20u) + g[eax] * 2u, 2u, g[edx] & 0xffffu);
                this->at(0x14d3b6u);
                g[ebx] = f.increment(g[ebx], 4u, false);
            }
            g[eax] = word(0x14d3b7u, stack(0x10u));
            this->at(0x14d3bbu);
            g[eax] = f.increment(g[eax], 4u, false);
            reg_word(0x14d3bcu, ecx, sx16(g[eax]));
            put(0x14d3bfu, stack(0x10u), g[eax]);
            this->compare32(g[ecx], word(0x14d3c3u, stack(0x14u)));
            this->at(0x14d3c7u);
        } while (f.sf != f.of);
        g[eax] = word(0x14d3cdu, stack(0x18u));
    }

public:
    explicit ObservedFlood(State &s) : Base(s, nullptr, nullptr, {}) {}

    void run() {
        auto &g = this->gp;
        auto &f = this->flags;
        begin();
        do {
            visit_cluster();
            this->at(0x14d292u);
            if (!f.zf && f.sf == f.of) visit_portals();
            this->at(0x14d3d1u);
            f.logic(g[ebx] & 0xffffu, 2u);
            this->at(0x14d3d4u);
        } while (!f.zf && f.sf == f.of);

        g[ecx] = word(0x14d3dau, stack(0x43cu));
        this->at(0x14d3e1u);
        this->test32(g[ecx]);
        g[edi] = this->pop(0x14d3e3u);
        g[esi] = this->pop(0x14d3e4u);
        g[ebp] = this->pop(0x14d3e5u);
        this->store(0x14d3e6u, logic::globals::flood_active, 1u, 0u);
        g[ebx] = this->pop(0x14d3edu);
        this->at(0x14d3eeu);
        if (!f.zf) this->store(0x14d3f0u, g[ecx], 2u, g[eax] & 0xffffu);
        g[ecx] = word(0x14d3f3u, stack(0x424u));
        this->at(0x14d3fau);
        f.minus(g[eax] & 0xffffu, g[ecx] & 0xffffu, 2u);
        this->at(0x14d3fdu);
        if (!f.zf && f.sf == f.of) reg_word(0x14d3ffu, eax, (g[eax] & 0xffff0000u) | (g[ecx] & 0xffffu));
        this->at(0x14d402u);
        g[esp] = f.plus(g[esp], frame_size, 4u);
        this->ret(0x14d408u, 0x1cu);
    }
};

template<bool LiteralCallbacks, class State> void run_native(State &s) {
    ObservedFlood<State, LiteralCallbacks>(s).run();
}
} // namespace halo2::native_aim_clusters_detail
