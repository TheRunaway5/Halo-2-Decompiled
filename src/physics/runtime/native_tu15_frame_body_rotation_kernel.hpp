#pragma once

#include "physics/runtime/native_tu15_frame_body_rotation.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/native_tu15_rotation_quaternion.hpp"
#include <array>
#include <bit>
#include <cstdio>
#include <cstring>
#include <functional>

namespace halo2::native_frame_body_rotation {
using Owner=native_frame_tick::Owner;
using Services=SourcePhysicsWorldRuntimeServices;
using Range=SourceRuntimeNativeWriteRange;
using Window=SourceRuntimeNativeWriteWindow;
using Bytes=std::span<const std::byte>;
namespace rotation=native_rotation_quaternion_detail;
namespace logic=native_rotation_quaternion;
using logic::Access;

inline bool reference() {
    static const bool enabled=[] {
        for(const auto *name:{"HALO2_REFERENCE_FRAME_BODY_ROTATION","HALO2_REFERENCE_BODY_PLACE",
                "HALO2_VERIFY_BODY_PLACE","HALO2_REFERENCE_ROTATION_QUATERNION","HALO2_VERIFY_ROTATION_QUATERNION"})
            if(const auto *p=std::getenv(name);p && *p)return true;
        return native_motion_transfer::reference();
    }();
    return enabled;
}
struct Counts {
    unsigned long long calls{},positive{},diagonal{},stores{},policy{},inputs{},outputs{};
    ~Counts() {
        std::fprintf(stderr,"Native body rotation: calls=%llu positive=%llu diagonal=%llu stores=%llu "
                   "policy=%llu inputs=%llu outputs=%llu\n",calls,positive,diagonal,stores,policy,inputs,outputs);
    }
};
inline Counts *metrics() {
    static const bool enabled=std::getenv("HALO2_NATIVE_FRAME_TICK_STATS")!=nullptr;
    if(!enabled)return nullptr;
    thread_local Counts counts;
    return &counts;
}

// Share the checked rotation owner's x87 sequence. The matrix and the
// three source constants are direct typed inputs. Neither RET 4, the
// saved output pointer, the three axis indices nor the saved registers
// need to be reloaded. The caller can still observe all those bytes.
struct Conversion : rotation::Adapter<State> {
    struct Component { Word pc,offset,value; };
    std::array<Component,4> components;
    std::array<Word,11> matrix;
    Word zero,one,half;
    unsigned emitted{};
    bool positive{};

    Conversion(State &s,Bytes source,const std::array<Word,3> &constants,Word top)
        :rotation::Adapter<State>(s,nullptr,nullptr),zero(constants[2]),one(constants[1]),half(constants[0]) {
        std::memcpy(matrix.data(),source.data(),sizeof(matrix));
        gp[0]=gp[2]=top+0x20u;
        gp[1]=top+0x10u;
        logic::convert(*this,*this,0u);
    }
    Word matrix_argument()const{return 0;}
    Word output_slot()const{return 0;}
    Word cycle_table()const{return 0;}
    Word load32(Access role,Word address)const {
        using enum Access;
        switch(role) {
        case matrix_arg:case restore_output:return 0;
        case axis_next:case axis_last:return (address/4u+1u)%3u;
        case trace_zero:return zero;
        case positive_one:case diagonal_one:return one;
        case positive_reciprocal_half:case positive_w_half:
        case diagonal_reciprocal_half:case diagonal_result_half:return half;
        default:return matrix[address/4u];
        }
    }
    void store32(Access role,Word offset,Word value) {
        using enum Access;
        switch(role) {
        case save_output:case cycle_first:case cycle_second:case cycle_third:return;
        default:components[emitted++]={rotation::sites[unsigned(role)],offset,value};
        }
    }
    void begin_diagonal(){pop();}
    void save_diagonal_frame(){}
    void save_diagonal_axes(){}
    void finish_positive(){positive=true;}
    void finish_diagonal(){pop();}

    template<class Store>
    void write(const Registers &saved,Store store)const {
        const auto top=saved[4];
        store(0x1d9282u,top-4u,gp[2]);
        store(0x1d9287u,top-8u,0x1d928cu);
        store(0x2e435au,top-24u,gp[1]);
        if(!positive) {
            store(0x2e43b2u,top-28u,saved[3]);
            store(0x2e43b6u,top-32u,saved[5]);
            store(0x2e43b9u,top-36u,saved[6]);
            store(0x2e43bcu,top-40u,saved[7]);
            store(0x2e43bdu,top-20u,1u);
            store(0x2e43c7u,top-16u,2u);
            store(0x2e43cfu,top-12u,0u);
        }
        for(const auto &c:components)store(c.pc,gp[1]+c.offset,c.value);
    }
};

template<class World>
class Scope final {
    Owner owner_;
    const Services &services_;
    World &world_;
    const Provider *previous_=Provider::current;
    const Provider provider_{this,[](const void *self,State &s,Word *pc,Registers &gp,Flags &flags) {
        return static_cast<const Scope *>(self)->run(s,pc,gp,flags);
    }};

    bool run(State &s,Word *pc,Registers &gp,Flags &flags) const {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        auto *stats=metrics();
        if(stats)++stats->calls;
        const auto decline=[&](auto reason) {
            if(stats)++(stats->*reason);
            return false;
        };
        if(!native_motion_transfer::admit(world_,owner_,services_,s,pc) ||
           std::endian::native!=std::endian::little)return decline(&Counts::policy);
        auto &bank=owner_.bank;
        const auto top=gp[4];
        if(top<40u || (top&15u) || top-40u<owner_.low || std::uint64_t(top)+76u>owner_.high ||
           !owner_.unwatched(owner_.receipts,top-40u,40u) || !owner_.unwatched(owner_.receipts,top+16u,16u))
            return decline(&Counts::outputs);
        const auto frame=bank.try_write_extent(top-40u,116u);
        if(!frame)return decline(&Counts::outputs);
        const auto constants=native_motion_transfer::constants<
            logic::half,logic::one,logic::zero>(bank,*frame,pc);
        if(!constants)return decline(&Counts::inputs);

        // The sign determines the exact writable ranges. In particular a
        // positive trace leaves the entire cycle table untouched. Roll back
        // the speculative comparison and arithmetic on any lease refusal,
        // including the sticky flags read by the very first FNSTSW.
        const auto fp=s.fp;
        const auto exceptions=physics_contact_runtime_detail::source_x87_exception_flags();
        const Conversion result(s,frame->subspan(72u,44u),*constants,top);
        const auto ranges=result.positive ?
            std::array{Range{top-24u,4u},Range{top-8u,8u},Range{top+16u,16u}} :
            std::array{Range{top-40u,40u},Range{top+16u,16u},Range{}};
        const auto selected=std::span(ranges).first(result.positive?3u:2u);
        Window writes(bank,selected,owner_.serial,std::array{owner_.receipts},Window::PinPhysicalPages{});
        if(!writes) {
            s.fp=fp;
            physics_contact_runtime_detail::source_load_x87_exception_flags(exceptions);
            return decline(&Counts::outputs);
        }
        result.write(gp,[&](Word,Word at,Word value) {
            if(!writes.store(at,std::as_bytes(std::span(&value,1))))
                throw std::logic_error("2E4350 store outside admitted placement");
        });
        gp[0]=result.gp[0];gp[1]=result.gp[1];gp[2]=result.gp[2];
        flags.plus(top-24u,16u,4);
        *pc=result.positive?0x2e43adu:0x2e4467u;
        s.fp.status=s.fp.word();
        if(stats) {
            ++(result.positive?stats->positive:stats->diagonal);
            stats->stores+=writes.writes();
        }
        return true;
#else
        (void)s;(void)pc;(void)gp;(void)flags;
        return false;
#endif
    }
public:
    Scope(Owner owner,const Services &services,World &world):owner_(owner),services_(services),world_(world) {
        Provider::current=previous_ || reference()?nullptr:&provider_;
    }
    ~Scope(){Provider::current=previous_;}
    Scope(const Scope &)=delete;
    Scope &operator=(const Scope &)=delete;
};
} // namespace halo2::native_frame_body_rotation
